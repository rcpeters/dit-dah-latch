#include "morse_core/lock_controller.hpp"

#include <algorithm>
#include <cstring>

namespace morse_core {
namespace {

bool join_words(const DecodedSequence& seq,
                size_t start,
                size_t end,
                char out_buf[PasswordManager::kMaxPasswordLen + 1],
                size_t* out_len) {
  size_t pos = 0;
  for (size_t i = start; i < end; ++i) {
    const std::string_view w = seq.word(i);
    if (pos + w.size() > PasswordManager::kMaxPasswordLen) {
      return false;
    }
    std::memcpy(out_buf + pos, w.data(), w.size());
    pos += w.size();
  }
  out_buf[pos] = '\0';
  *out_len = pos;
  return true;
}

void append_joined_note(DecodeDebugInfo& dbg, const char* joined) {
  size_t len = std::strlen(dbg.decoded_text);
  const char* prefix = " -> ";
  const size_t cap = sizeof(dbg.decoded_text);
  if (len + std::strlen(prefix) + std::strlen(joined) + 1 > cap) return;
  std::memcpy(dbg.decoded_text + len, prefix, std::strlen(prefix));
  len += std::strlen(prefix);
  const size_t jlen = std::strlen(joined);
  std::memcpy(dbg.decoded_text + len, joined, jlen);
  dbg.decoded_text[len + jlen] = '\0';
}

}  // namespace

LockController::LockController(IPlatformHal& hal, IPasswordStore& store)
    : hal_(hal), store_(store), passwords_(store, hal) {}

void LockController::begin(const uint8_t default_salt[16],
                           const uint8_t default_hash[32]) {
  // Fail-secure boot state: keep lock un-energized before anything else.
  hal_.set_lock_energized(false);
  hal_.set_led(false);
  hal_.set_buzzer_hz(0);

  passwords_.ensure_initialized(default_salt, default_hash);

  const uint32_t stored_unlock = store_.load_unlock_ms(kDefaultUnlockMs);
  unlock_ms_ = std::clamp(stored_unlock, kMinUnlockMs, kMaxUnlockMs);
  fail_count_ = store_.load_fail_count();

  const uint32_t now = hal_.now_ms();
  reset_button_tracking(now, hal_.is_button_pressed());
  decoder_.reset_buffer();
  feedback_.stop();

  if (fail_count_ >= kMaxFailedAttempts) {
    state_ = LockState::kLockedOut;
    lockout_start_ms_ = now;
    hal_.on_event({LockEventType::kLockoutTriggered, fail_count_, last_wpm_});
  } else {
    state_ = LockState::kIdle;
  }
}

void LockController::reset_button_tracking(uint32_t now_ms, bool raw_pressed) {
  raw_pressed_ = raw_pressed;
  stable_pressed_ = raw_pressed;
  last_raw_change_ms_ = now_ms;
  press_start_ms_ = now_ms;
  last_release_ms_ = now_ms;
  stuck_aborted_ = false;
}

void LockController::set_unlock_duration_ms(uint32_t ms) {
  unlock_ms_ = std::clamp(ms, kMinUnlockMs, kMaxUnlockMs);
  store_.save_unlock_ms(unlock_ms_);
}

void LockController::enter_unlock(bool remote) {
  decoder_.reset_buffer();
  fail_count_ = 0;
  store_.save_fail_count(fail_count_);

  state_ = LockState::kUnlocking;
  state_start_ms_ = hal_.now_ms();
  hal_.set_lock_energized(true);
  hal_.set_led(true);
  feedback_.play_unlock_chime();
  feedback_.tick(state_start_ms_, hal_);

  hal_.on_event({remote ? LockEventType::kRemoteUnlock : LockEventType::kMorseUnlock,
                 fail_count_, last_wpm_});
}

void LockController::enter_relock() {
  feedback_.stop(hal_);
  hal_.set_lock_energized(false);
  state_ = LockState::kIdle;
  reset_button_tracking(hal_.now_ms(), hal_.is_button_pressed());
  hal_.on_event({LockEventType::kRelocked, fail_count_, last_wpm_});
}

void LockController::enter_feedback_no(bool count_failure) {
  decoder_.discard_pending_speed();
  if (count_failure) {
    if (fail_count_ < 255) ++fail_count_;
    store_.save_fail_count(fail_count_);
    hal_.on_event({LockEventType::kFailedAttempt, fail_count_, last_wpm_});
  }
  state_ = LockState::kFeedbackNo;
  feedback_.play_no();
  feedback_.tick(hal_.now_ms(), hal_);
}

void LockController::enter_feedback_ok() {
  fail_count_ = 0;
  store_.save_fail_count(fail_count_);
  state_ = LockState::kFeedbackOk;
  feedback_.play_ok();
  feedback_.tick(hal_.now_ms(), hal_);
  hal_.on_event({LockEventType::kPasswordChanged, fail_count_, last_wpm_});
}

void LockController::remote_unlock() {
  if (state_ == LockState::kLockedOut) {
    hal_.on_event({LockEventType::kLockoutCleared, 0, last_wpm_});
  }
  enter_unlock(true);
}

void LockController::remote_lock() {
  if (state_ == LockState::kUnlocking) {
    enter_relock();
  }
}

void LockController::evaluate_sequence() {
  const DecodedSequence seq = decoder_.finalize_sequence();
  DecodeDebugInfo dbg = decoder_.last_decode_debug();
  last_wpm_ = seq.wpm;

  if (seq.word_count == 0 || seq.has_unknown || seq.overflow) {
    dbg.outcome = seq.overflow ? "REJECT_OVERFLOW" : "REJECT_UNKNOWN_MORSE";
    hal_.on_decode_debug(dbg);
    enter_feedback_no(true);
    return;
  }

  // Scan for standalone "SET" delimiters to support forgiving extra pauses
  // inside <Current>, <New1>, and <New2>.
  size_t set_positions[3] = {};
  size_t set_count = 0;
  for (size_t i = 0; i < seq.word_count; ++i) {
    if (seq.word(i) == "SET") {
      if (set_count < 3) set_positions[set_count] = i;
      ++set_count;
    }
  }

  if (set_count == 2) {
    const size_t s1 = set_positions[0];
    const size_t s2 = set_positions[1];
    if (s1 > 0 && s2 > s1 + 1 && s2 + 1 < seq.word_count) {
      char current[PasswordManager::kMaxPasswordLen + 1] = {};
      char next1[PasswordManager::kMaxPasswordLen + 1] = {};
      char next2[PasswordManager::kMaxPasswordLen + 1] = {};
      size_t cur_len = 0, n1_len = 0, n2_len = 0;
      const bool ok_lens =
          join_words(seq, 0, s1, current, &cur_len) &&
          join_words(seq, s1 + 1, s2, next1, &n1_len) &&
          join_words(seq, s2 + 1, seq.word_count, next2, &n2_len);
      if (ok_lens && passwords_.update(std::string_view(current, cur_len),
                                       std::string_view(next1, n1_len),
                                       std::string_view(next2, n2_len))) {
        dbg.outcome = "SET_PASSWORD_OK";
        hal_.on_decode_debug(dbg);
        decoder_.commit_accepted_speed();
        enter_feedback_ok();
      } else {
        dbg.outcome = "REJECT_SET_INVALID";
        hal_.on_decode_debug(dbg);
        enter_feedback_no(true);
      }
      return;
    }
    dbg.outcome = "REJECT_SET_INVALID";
    hal_.on_decode_debug(dbg);
    enter_feedback_no(true);
    return;
  }

  // Unlock attempt: join all tokens so extra pauses between letters (e.g.
  // "O WL" -> "OWL") still unlock seamlessly.
  char joined[PasswordManager::kMaxPasswordLen + 1] = {};
  size_t joined_len = 0;
  if (!join_words(seq, 0, seq.word_count, joined, &joined_len)) {
    dbg.outcome = "REJECT_TOO_LONG";
    hal_.on_decode_debug(dbg);
    enter_feedback_no(true);
    return;
  }

  if (seq.word_count > 1) {
    append_joined_note(dbg, joined);
  }

  if (passwords_.verify(std::string_view(joined, joined_len))) {
    dbg.outcome = "UNLOCK_MATCH";
    hal_.on_decode_debug(dbg);
    decoder_.commit_accepted_speed();
    enter_unlock(false);
  } else {
    dbg.outcome = "REJECT_WRONG_PASSWORD";
    hal_.on_decode_debug(dbg);
    enter_feedback_no(true);
  }
}

void LockController::tick() {
  const uint32_t now = hal_.now_ms();
  const bool raw_pressed = hal_.is_button_pressed();

  if (raw_pressed != raw_pressed_) {
    raw_pressed_ = raw_pressed;
    last_raw_change_ms_ = now;
  }

  const bool debounced_edge =
      (raw_pressed_ != stable_pressed_) &&
      (static_cast<uint32_t>(now - last_raw_change_ms_) >=
       AdaptiveMorseDecoder::kDebounceMs);

  switch (state_) {
    case LockState::kUnlocking:
      feedback_.tick(now, hal_);
      hal_.set_led(true);  // Keep LED solid for entire unlock pulse.
      if (static_cast<uint32_t>(now - state_start_ms_) >= unlock_ms_) {
        enter_relock();
      }
      return;

    case LockState::kFeedbackOk:
      feedback_.tick(now, hal_);
      if (!feedback_.is_active()) {
        hal_.set_led(false);
        hal_.set_buzzer_hz(0);
        state_ = LockState::kIdle;
        reset_button_tracking(now, raw_pressed_);
      }
      return;

    case LockState::kFeedbackNo:
      feedback_.tick(now, hal_);
      if (!feedback_.is_active()) {
        hal_.set_led(false);
        hal_.set_buzzer_hz(0);
        if (fail_count_ >= kMaxFailedAttempts) {
          state_ = LockState::kLockedOut;
          lockout_start_ms_ = now;
          hal_.on_event({LockEventType::kLockoutTriggered, fail_count_, last_wpm_});
        } else {
          state_ = LockState::kIdle;
        }
        reset_button_tracking(now, raw_pressed_);
      }
      return;

    case LockState::kLockedOut:
      if (static_cast<uint32_t>(now - lockout_start_ms_) >= kLockoutMs) {
        fail_count_ = 0;
        store_.save_fail_count(fail_count_);
        feedback_.stop(hal_);
        state_ = LockState::kIdle;
        reset_button_tracking(now, raw_pressed_);
        hal_.on_event({LockEventType::kLockoutCleared, fail_count_, last_wpm_});
        return;
      }
      feedback_.tick(now, hal_);
      if (!feedback_.is_active()) {
        hal_.set_led(false);
        hal_.set_buzzer_hz(0);
      }
      if (debounced_edge) {
        stable_pressed_ = raw_pressed_;
        if (stable_pressed_ && !feedback_.is_active()) {
          feedback_.play_no();
          feedback_.tick(now, hal_);
        }
      }
      return;

    case LockState::kEvaluating:
      evaluate_sequence();
      return;

    case LockState::kIdle:
    case LockState::kReceiving:
      break;
  }

  // Handle debounced presses/releases in IDLE and RECEIVING.
  if (debounced_edge) {
    stable_pressed_ = raw_pressed_;
    if (stable_pressed_) {
      press_start_ms_ = last_raw_change_ms_;
      stuck_aborted_ = false;
      state_ = LockState::kReceiving;
      hal_.set_led(true);
      hal_.set_buzzer_hz(kSidetoneHz);
    } else {
      hal_.set_led(false);
      hal_.set_buzzer_hz(0);
      if (stuck_aborted_) {
        stuck_aborted_ = false;
        decoder_.reset_buffer();
        state_ = LockState::kIdle;
      } else {
        const uint32_t press_dur = last_raw_change_ms_ - press_start_ms_;
        const uint32_t gap_before =
            (decoder_.symbol_count() > 0) ? (press_start_ms_ - last_release_ms_) : 0;
        const uint16_t clamped_press = static_cast<uint16_t>(
            std::min<uint32_t>(press_dur, UINT16_MAX));
        const uint16_t clamped_gap = static_cast<uint16_t>(
            std::min<uint32_t>(gap_before, UINT16_MAX));
        decoder_.on_press_release(clamped_press, clamped_gap);
        last_release_ms_ = last_raw_change_ms_;
        hal_.on_tap_debug({decoder_.symbol_count(), clamped_press, clamped_gap,
                           decoder_.live_dot_ms(), decoder_.submit_timeout_ms(),
                           false});
      }
    }
  }

  // Stuck-button guard while held down.
  if (state_ == LockState::kReceiving && stable_pressed_ && !stuck_aborted_) {
    const uint32_t held_ms = static_cast<uint32_t>(now - press_start_ms_);
    if (held_ms > AdaptiveMorseDecoder::kStuckPressMs) {
      stuck_aborted_ = true;
      hal_.set_led(false);
      hal_.set_buzzer_hz(0);
      decoder_.reset_buffer();
      hal_.on_tap_debug({0,
                         static_cast<uint16_t>(std::min<uint32_t>(held_ms, UINT16_MAX)),
                         0, decoder_.live_dot_ms(), decoder_.submit_timeout_ms(),
                         true});
    }
  }

  // Sequence submit timeout while released.
  if (state_ == LockState::kReceiving && !stable_pressed_ &&
      decoder_.symbol_count() > 0) {
    if (static_cast<uint32_t>(now - last_release_ms_) >=
        decoder_.submit_timeout_ms()) {
      state_ = LockState::kEvaluating;
      evaluate_sequence();
    }
  }
}

}  // namespace morse_core
