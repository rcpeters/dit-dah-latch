#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

#include "morse_core/crypto.hpp"
#include "morse_core/lock_controller.hpp"
#include "test_harness.hpp"

using namespace morse_core;

namespace {

const char* char_to_morse(char c) {
  switch (c) {
    case 'A': return ".-";
    case 'B': return "-...";
    case 'C': return "-.-.";
    case 'D': return "-..";
    case 'E': return ".";
    case 'F': return "..-.";
    case 'G': return "--.";
    case 'H': return "....";
    case 'I': return "..";
    case 'J': return ".---";
    case 'K': return "-.-";
    case 'L': return ".-..";
    case 'M': return "--";
    case 'N': return "-.";
    case 'O': return "---";
    case 'P': return ".--.";
    case 'Q': return "--.-";
    case 'R': return ".-.";
    case 'S': return "...";
    case 'T': return "-";
    case 'U': return "..-";
    case 'V': return "...-";
    case 'W': return ".--";
    case 'X': return "-..-";
    case 'Y': return "-.--";
    case 'Z': return "--..";
    default: return "";
  }
}

class SimHal : public IPlatformHal {
 public:
  uint32_t clock_ms = 0;
  bool button = false;
  bool lock_on = false;
  bool led_on = false;
  uint16_t buzzer_hz = 0;
  std::vector<LockEvent> events;
  std::vector<uint16_t> buzzer_tones_seen;
  size_t tap_debug_count = 0;
  DecodeDebugInfo last_decode_debug{};

  uint32_t now_ms() const override { return clock_ms; }
  bool is_button_pressed() const override { return button; }
  void set_lock_energized(bool on) override { lock_on = on; }
  void set_led(bool on) override { led_on = on; }
  void set_buzzer_hz(uint16_t hz) override {
    if (hz != buzzer_hz) {
      buzzer_hz = hz;
      if (hz > 0) buzzer_tones_seen.push_back(hz);
    }
  }
  void fill_random(uint8_t* dst, size_t len) override {
    for (size_t i = 0; i < len; ++i) dst[i] = static_cast<uint8_t>(0xA5 + i);
  }
  void on_event(const LockEvent& ev) override { events.push_back(ev); }
  void on_tap_debug(const TapDebugInfo&) override { ++tap_debug_count; }
  void on_decode_debug(const DecodeDebugInfo& dbg) override {
    last_decode_debug = dbg;
  }
};

class SimStore : public IPasswordStore {
 public:
  bool has_creds = false;
  uint8_t salt[16] = {};
  uint8_t hash[32] = {};
  uint32_t unlock_ms = 4000;
  uint8_t fail_cnt = 0;

  bool load_credentials(uint8_t out_salt[16], uint8_t out_hash[32]) override {
    if (!has_creds) return false;
    std::memcpy(out_salt, salt, 16);
    std::memcpy(out_hash, hash, 32);
    return true;
  }
  bool save_credentials(const uint8_t in_salt[16], const uint8_t in_hash[32]) override {
    std::memcpy(salt, in_salt, 16);
    std::memcpy(hash, in_hash, 32);
    has_creds = true;
    return true;
  }
  uint32_t load_unlock_ms(uint32_t fallback_ms) override {
    return has_creds ? unlock_ms : fallback_ms;
  }
  bool save_unlock_ms(uint32_t ms) override {
    unlock_ms = ms;
    return true;
  }
  uint8_t load_fail_count() override { return fail_cnt; }
  bool save_fail_count(uint8_t c) override {
    fail_cnt = c;
    return true;
  }
};

void step_ms(SimHal& hal, LockController& ctrl, uint32_t ms) {
  for (uint32_t i = 0; i < ms; ++i) {
    hal.clock_ms += 1;
    ctrl.tick();
  }
}

void tap_phrase(SimHal& hal, LockController& ctrl, std::string_view phrase, uint32_t unit_ms = 100) {
  for (size_t wi = 0; wi < phrase.size(); ++wi) {
    char ch = phrase[wi];
    if (ch == ' ') {
      step_ms(hal, ctrl, 7 * unit_ms);
      continue;
    }
    const char* code = char_to_morse(ch);
    for (size_t si = 0; code[si] != '\0'; ++si) {
      hal.button = true;
      step_ms(hal, ctrl, (code[si] == '.') ? unit_ms : (3 * unit_ms));
      hal.button = false;
      step_ms(hal, ctrl, unit_ms);
    }
    if (wi + 1 < phrase.size() && phrase[wi + 1] != ' ') {
      step_ms(hal, ctrl, 2 * unit_ms);  // +1 already waited = 3T char gap
    }
  }
  // Wait long enough past submit timeout (max 3200 ms) to trigger evaluation.
  step_ms(hal, ctrl, 3400);
}

void make_default_creds(const char* pw, uint8_t salt[16], uint8_t hash[32]) {
  for (size_t i = 0; i < 16; ++i) salt[i] = static_cast<uint8_t>(i + 1);
  crypto::pbkdf2_hmac_sha256(reinterpret_cast<const uint8_t*>(pw),
                             std::strlen(pw), salt, 16, 100, hash, 32);
}

bool saw_tone(const SimHal& hal, uint16_t hz) {
  for (uint16_t t : hal.buzzer_tones_seen) {
    if (t == hz) return true;
  }
  return false;
}

}  // namespace

TEST_CASE(boot_fail_secure_and_valid_unlock) {
  SimHal hal;
  SimStore store;
  LockController ctrl(hal, store);
  ctrl.set_pbkdf2_iterations(100);

  uint8_t salt[16], hash[32];
  make_default_creds("OWL", salt, hash);
  ctrl.begin(salt, hash);

  CHECK(!hal.lock_on);
  CHECK(!hal.led_on);
  CHECK_EQ(hal.buzzer_hz, static_cast<uint16_t>(0));
  CHECK(ctrl.is_default_password());

  // Tap OWL -> unlocks with 700 Hz sidetone and ascending chime
  tap_phrase(hal, ctrl, "OWL");
  CHECK(ctrl.is_unlocked());
  CHECK(hal.lock_on);
  CHECK(hal.led_on);
  CHECK(saw_tone(hal, 700));
  CHECK(saw_tone(hal, 523));
  CHECK(saw_tone(hal, 784));
  CHECK(!hal.events.empty());
  CHECK(hal.events.back().type == LockEventType::kMorseUnlock);
  CHECK_EQ(hal.tap_debug_count, static_cast<size_t>(10));
  CHECK_EQ(std::string_view(hal.last_decode_debug.raw_symbols),
           std::string_view("--- .-- .-.."));
  CHECK_EQ(std::string_view(hal.last_decode_debug.decoded_text),
           std::string_view("OWL"));
  CHECK_EQ(std::string_view(hal.last_decode_debug.outcome),
           std::string_view("UNLOCK_MATCH"));

  // Auto-relocks after 4000 ms
  step_ms(hal, ctrl, 4100);
  CHECK(!ctrl.is_unlocked());
  CHECK(!hal.lock_on);
  CHECK(!hal.led_on);
  CHECK(hal.events.back().type == LockEventType::kRelocked);
}

TEST_CASE(bad_code_plays_no_and_in_band_password_change_persists) {
  SimHal hal;
  SimStore store;
  LockController ctrl(hal, store);
  ctrl.set_pbkdf2_iterations(100);

  uint8_t salt[16], hash[32];
  make_default_creds("OWL", salt, hash);
  ctrl.begin(salt, hash);

  // Wrong code triggers NO (350 Hz) and increments fail count
  tap_phrase(hal, ctrl, "BAD");
  CHECK(!ctrl.is_unlocked());
  CHECK(saw_tone(hal, 350));
  CHECK_EQ(ctrl.fail_count(), static_cast<uint8_t>(1));
  step_ms(hal, ctrl, 2500);  // wait for NO pattern to finish

  // Change password: OWL SET FOX SET FOX
  hal.buzzer_tones_seen.clear();
  tap_phrase(hal, ctrl, "OWL SET FOX SET FOX");
  CHECK(!ctrl.is_default_password());
  CHECK(saw_tone(hal, 880));  // OK pattern playing
  CHECK_EQ(ctrl.fail_count(), static_cast<uint8_t>(0));
  CHECK(ctrl.state() == LockState::kFeedbackOk);
  step_ms(hal, ctrl, 3000);
  CHECK(saw_tone(hal, 988));  // Confirmation chime finished
  CHECK(ctrl.state() == LockState::kIdle);

  // Simulate reboot: new controller using same SimStore
  LockController rebooted(hal, store);
  rebooted.set_pbkdf2_iterations(100);
  rebooted.begin(salt, hash);
  CHECK(!rebooted.is_default_password());

  // Old password now fails
  hal.buzzer_tones_seen.clear();
  tap_phrase(hal, rebooted, "OWL");
  CHECK(!rebooted.is_unlocked());
  CHECK(saw_tone(hal, 350));
  step_ms(hal, rebooted, 2500);  // wait for NO pattern to finish

  // New password unlocks
  tap_phrase(hal, rebooted, "FOX");
  CHECK(rebooted.is_unlocked());
}

TEST_CASE(lockout_after_five_failures_and_remote_override) {
  SimHal hal;
  SimStore store;
  LockController ctrl(hal, store);
  ctrl.set_pbkdf2_iterations(100);

  uint8_t salt[16], hash[32];
  make_default_creds("OWL", salt, hash);
  ctrl.begin(salt, hash);

  for (int i = 0; i < 5; ++i) {
    tap_phrase(hal, ctrl, "BAD");
    step_ms(hal, ctrl, 2500);  // finish NO pattern
  }

  CHECK(ctrl.is_locked_out());
  CHECK_EQ(ctrl.fail_count(), static_cast<uint8_t>(5));
  CHECK(hal.events.back().type == LockEventType::kLockoutTriggered);

  // Pressing during lockout plays NO (350 Hz) and does not unlock
  hal.buzzer_tones_seen.clear();
  hal.button = true;
  step_ms(hal, ctrl, 60);
  hal.button = false;
  step_ms(hal, ctrl, 50);
  CHECK(ctrl.is_locked_out());
  CHECK(saw_tone(hal, 350));

  // Remote unlock clears lockout and energizes lock
  ctrl.remote_unlock();
  CHECK(!ctrl.is_locked_out());
  CHECK(ctrl.is_unlocked());
  CHECK(hal.lock_on);

  // Remote lock immediately relocks
  ctrl.remote_lock();
  CHECK(!ctrl.is_unlocked());
  CHECK(!hal.lock_on);
}

TEST_CASE(stuck_button_aborts_without_false_attempt) {
  SimHal hal;
  SimStore store;
  LockController ctrl(hal, store);
  ctrl.set_pbkdf2_iterations(100);

  uint8_t salt[16], hash[32];
  make_default_creds("OWL", salt, hash);
  ctrl.begin(salt, hash);

  hal.button = true;
  step_ms(hal, ctrl, 2200);  // > 2000 ms stuck guard
  CHECK(!hal.led_on);
  CHECK_EQ(hal.buzzer_hz, static_cast<uint16_t>(0));
  hal.button = false;
  step_ms(hal, ctrl, 500);
  CHECK_EQ(ctrl.fail_count(), static_cast<uint8_t>(0));
  CHECK(ctrl.state() == LockState::kIdle);
}

TEST_CASE(forgiving_long_inter_letter_pauses) {
  SimHal hal;
  SimStore store;
  LockController ctrl(hal, store);
  ctrl.set_pbkdf2_iterations(100);

  uint8_t salt[16], hash[32];
  make_default_creds("OWL", salt, hash);
  ctrl.begin(salt, hash);

  // Exact timing trace from user's Wokwi log ("O" [1196ms] "W" [799ms] "L")
  const struct {
    uint32_t gap_ms;
    uint32_t press_ms;
  } kTrace[] = {
      {0, 398},    {168, 382},  {183, 532},  // O (---)
      {1196, 166}, {119, 448},  {165, 451},  // W (.--)
      {799, 148},  {151, 380},  {168, 184}, {115, 116},  // L (.-..)
  };

  for (const auto& ev : kTrace) {
    if (ev.gap_ms > 0) step_ms(hal, ctrl, ev.gap_ms);
    hal.button = true;
    step_ms(hal, ctrl, ev.press_ms);
    hal.button = false;
  }
  step_ms(hal, ctrl, 3400);

  CHECK(ctrl.is_unlocked());
  CHECK_EQ(std::string_view(hal.last_decode_debug.outcome),
           std::string_view("UNLOCK_MATCH"));
  CHECK_EQ(std::string_view(hal.last_decode_debug.decoded_text),
           std::string_view("O WL -> OWL"));

  // Relock and verify forgiving SET with extra pauses inside current/new words
  ctrl.remote_lock();
  tap_phrase(hal, ctrl, "O WL SET F OX SET FOX");
  CHECK(ctrl.state() == LockState::kFeedbackOk);
  CHECK_EQ(std::string_view(hal.last_decode_debug.outcome),
           std::string_view("SET_PASSWORD_OK"));
  step_ms(hal, ctrl, 3000);

  // Incomplete SET (only 1 delimiter) must fail
  tap_phrase(hal, ctrl, "FOX SET DOG");
  CHECK(!ctrl.is_unlocked());
  CHECK_EQ(ctrl.fail_count(), static_cast<uint8_t>(1));
  CHECK_EQ(std::string_view(hal.last_decode_debug.outcome),
           std::string_view("REJECT_WRONG_PASSWORD"));
}

int main() { return test_harness::run_all(); }
