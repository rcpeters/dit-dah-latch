#include "morse_core/adaptive_decoder.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "morse_core/morse_table.hpp"

namespace morse_core {

void DecodedSequence::append_char(char c) {
  if (c == '?') has_unknown = true;
  if (word_count == 0) {
    word_count = 1;
  }
  size_t idx = word_count - 1;
  if (idx >= kMaxWords) {
    overflow = true;
    return;
  }
  if (word_lens[idx] >= kMaxWordLen) {
    overflow = true;
    return;
  }
  words[idx][word_lens[idx]++] = c;
  words[idx][word_lens[idx]] = '\0';
}

void DecodedSequence::end_word() {
  if (word_count == 0) return;
  if (word_count >= kMaxWords) {
    overflow = true;
    return;
  }
  ++word_count;
  word_lens[word_count - 1] = 0;
  words[word_count - 1][0] = '\0';
}

std::string_view DecodedSequence::word(size_t index) const {
  if (index >= word_count) return {};
  return std::string_view(words[index], word_lens[index]);
}

float AdaptiveMorseDecoder::clamp_dot(float ms) {
  return std::clamp(ms, static_cast<float>(kMinDotMs),
                    static_cast<float>(kMaxDotMs));
}

float AdaptiveMorseDecoder::clamp_dash(float dot_ms, float dash_ms) {
  return std::clamp(dash_ms, 2.0f * dot_ms, 4.5f * dot_ms);
}

void AdaptiveMorseDecoder::reset_buffer() {
  count_ = 0;
  t_dot_live_ = t_dot_ema_;
  t_dash_live_ = t_dash_ema_;
  has_pending_speed_ = false;
  last_clustered_ = false;
}

void AdaptiveMorseDecoder::on_press_release(uint16_t press_ms,
                                            uint16_t gap_before_ms) {
  if (press_ms < kDebounceMs || press_ms > kStuckPressMs) {
    return;
  }
  if (count_ >= kMaxSymbols) {
    return;
  }

  if (count_ > 0) {
    buf_[count_ - 1].gap_after_ms = gap_before_ms;
  }
  buf_[count_].press_ms = press_ms;
  buf_[count_].gap_after_ms = std::numeric_limits<uint16_t>::max();
  ++count_;

  // Phase 1: Real-time EMA update driving the live submit timeout.
  const float p = static_cast<float>(press_ms);
  const float tau_live = 0.5f * (t_dot_live_ + t_dash_live_);
  if (p < tau_live) {
    t_dot_live_ = clamp_dot((1.0f - kEmaAlpha) * t_dot_live_ + kEmaAlpha * p);
    t_dash_live_ = clamp_dash(t_dot_live_, t_dash_live_);
  } else {
    t_dash_live_ =
        clamp_dash(t_dot_live_, (1.0f - kEmaAlpha) * t_dash_live_ + kEmaAlpha * p);
  }
}

uint32_t AdaptiveMorseDecoder::submit_timeout_ms() const {
  const float raw = 11.0f * t_dot_live_;
  return static_cast<uint32_t>(std::clamp(raw, 2200.0f, 3200.0f));
}

DecodedSequence AdaptiveMorseDecoder::finalize_sequence() {
  DecodedSequence out{};
  last_debug_ = DecodeDebugInfo{};
  if (count_ == 0) {
    return out;
  }

  uint16_t p_min = buf_[0].press_ms;
  uint16_t p_max = buf_[0].press_ms;
  for (size_t i = 1; i < count_; ++i) {
    p_min = std::min(p_min, buf_[i].press_ms);
    p_max = std::max(p_max, buf_[i].press_ms);
  }

  float t_seq = t_dot_ema_;
  float tau_seq = 0.5f * (t_dot_ema_ + t_dash_ema_);
  last_clustered_ = false;
  has_pending_speed_ = false;

  const float ratio =
      (p_min > 0) ? (static_cast<float>(p_max) / static_cast<float>(p_min)) : 0.0f;
  const bool mixed_lengths = (p_min > 0) && (ratio >= 1.8f);

  if (mixed_lengths) {
    // Phase 2: 1D 2-means cluster refinement seeded at min and max presses.
    float c0 = static_cast<float>(p_min);
    float c1 = static_cast<float>(p_max);
    for (int iter = 0; iter < 8; ++iter) {
      float sum0 = 0.0f;
      float sum1 = 0.0f;
      size_t n0 = 0;
      size_t n1 = 0;
      const float mid = 0.5f * (c0 + c1);
      for (size_t i = 0; i < count_; ++i) {
        if (static_cast<float>(buf_[i].press_ms) < mid) {
          sum0 += static_cast<float>(buf_[i].press_ms);
          ++n0;
        } else {
          sum1 += static_cast<float>(buf_[i].press_ms);
          ++n1;
        }
      }
      if (n0 == 0 || n1 == 0) break;
      const float next_c0 = sum0 / static_cast<float>(n0);
      const float next_c1 = sum1 / static_cast<float>(n1);
      const bool converged =
          (std::fabs(next_c0 - c0) < 1.0f) && (std::fabs(next_c1 - c1) < 1.0f);
      c0 = next_c0;
      c1 = next_c1;
      if (converged) break;
    }

    t_seq = clamp_dot(c0);
    tau_seq = 0.5f * (c0 + c1);
    last_mu_dot_ = t_seq;
    last_mu_dash_ = clamp_dash(t_seq, c1);
    last_clustered_ = true;
    has_pending_speed_ = true;
  }

  out.wpm = 1200.0f / t_seq;

  last_debug_.symbol_count = count_;
  last_debug_.p_min_ms = p_min;
  last_debug_.p_max_ms = p_max;
  last_debug_.ratio = ratio;
  last_debug_.clustered = last_clustered_;
  last_debug_.t_seq_ms = t_seq;
  last_debug_.tau_seq_ms = tau_seq;
  last_debug_.wpm = out.wpm;

  size_t raw_pos = 0;
  auto append_raw = [&](char c) {
    if (raw_pos + 1 < sizeof(last_debug_.raw_symbols)) {
      last_debug_.raw_symbols[raw_pos++] = c;
      last_debug_.raw_symbols[raw_pos] = '\0';
    }
  };

  char glyph[8] = {};
  size_t glen = 0;
  for (size_t i = 0; i < count_; ++i) {
    const char sym = (static_cast<float>(buf_[i].press_ms) < tau_seq) ? '.' : '-';
    append_raw(sym);
    if (glen < sizeof(glyph) - 1) {
      glyph[glen++] = sym;
    } else {
      out.has_unknown = true;
    }

    const bool is_last = (i + 1 == count_);
    const uint16_t gap =
        is_last ? std::numeric_limits<uint16_t>::max() : buf_[i].gap_after_ms;
    if (static_cast<float>(gap) >= 2.2f * t_seq) {
      glyph[glen] = '\0';
      out.append_char(morse_table_lookup(std::string_view(glyph, glen)));
      glen = 0;
      if (!is_last) {
        if (static_cast<float>(gap) >= 6.5f * t_seq) {
          out.end_word();
          append_raw(' ');
          append_raw('/');
          append_raw(' ');
        } else {
          append_raw(' ');
        }
      }
    }
  }

  last_debug_.word_count = out.word_count;
  last_debug_.has_unknown = out.has_unknown;
  last_debug_.overflow = out.overflow;
  size_t txt_pos = 0;
  for (size_t w = 0; w < out.word_count; ++w) {
    if (w > 0 && txt_pos + 1 < sizeof(last_debug_.decoded_text)) {
      last_debug_.decoded_text[txt_pos++] = ' ';
    }
    const std::string_view word = out.word(w);
    for (char c : word) {
      if (txt_pos + 1 < sizeof(last_debug_.decoded_text)) {
        last_debug_.decoded_text[txt_pos++] = c;
      }
    }
  }
  last_debug_.decoded_text[txt_pos] = '\0';

  count_ = 0;
  t_dot_live_ = t_dot_ema_;
  t_dash_live_ = t_dash_ema_;
  return out;
}

void AdaptiveMorseDecoder::commit_accepted_speed() {
  if (has_pending_speed_ && last_clustered_) {
    t_dot_ema_ = clamp_dot((1.0f - kEmaAlpha) * t_dot_ema_ + kEmaAlpha * last_mu_dot_);
    t_dash_ema_ = clamp_dash(
        t_dot_ema_, (1.0f - kEmaAlpha) * t_dash_ema_ + kEmaAlpha * last_mu_dash_);
  }
  t_dot_live_ = t_dot_ema_;
  t_dash_live_ = t_dash_ema_;
  has_pending_speed_ = false;
}

void AdaptiveMorseDecoder::discard_pending_speed() {
  t_dot_live_ = t_dot_ema_;
  t_dash_live_ = t_dash_ema_;
  has_pending_speed_ = false;
}

float AdaptiveMorseDecoder::current_wpm() const {
  return 1200.0f / t_dot_ema_;
}

}  // namespace morse_core
