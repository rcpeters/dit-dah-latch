#include <Arduino.h>
#include <Preferences.h>
#include <esp_random.h>

#include "default_secret.h"
#include "morse_core/lock_controller.hpp"

namespace {

// Pin mapping matches HARDWARE.md (Table A) verbatim.
constexpr int kPinButton = 0;   // D0 (GPIO0): INPUT_PULLUP, active-LOW
constexpr int kPinLock = 1;     // D1 (GPIO1): LR7843 MOSFET (relay1 IN in Wokwi)
constexpr int kPinBuzzer = 2;   // D2 (GPIO2): 3.3V Passive Piezo Buzzer via 100 Ohm
constexpr int kPinLed = 21;     // D3 (GPIO21): Gebildet Red LED

// Simulator-only visual latch servo on GPIO4 (mirrors D1 lock state).
constexpr int kPinServo = 4;
constexpr uint8_t kBuzzerChannel = 0;
constexpr uint8_t kServoChannel = 1;
constexpr uint32_t kServoLockedDuty = 819;    // 50 Hz, 14-bit: ~1000 us (0 deg)
constexpr uint32_t kServoUnlockedDuty = 1638; // 50 Hz, 14-bit: ~2000 us (180 deg)

constexpr const char* kNvsNamespace = "morse_lock";

const char* event_name(morse_core::LockEventType t) {
  switch (t) {
    case morse_core::LockEventType::kMorseUnlock: return "morse_unlock";
    case morse_core::LockEventType::kRemoteUnlock: return "remote_unlock";
    case morse_core::LockEventType::kRelocked: return "relocked";
    case morse_core::LockEventType::kFailedAttempt: return "failed_attempt";
    case morse_core::LockEventType::kPasswordChanged: return "password_changed";
    case morse_core::LockEventType::kLockoutTriggered: return "lockout_triggered";
    case morse_core::LockEventType::kLockoutCleared: return "lockout_cleared";
  }
  return "unknown";
}

class Esp32SimHal : public morse_core::IPlatformHal {
 public:
  void init_pins() {
    // Fail-secure boot state before anything else.
    pinMode(kPinLock, OUTPUT);
    digitalWrite(kPinLock, LOW);

    pinMode(kPinLed, OUTPUT);
    digitalWrite(kPinLed, LOW);

    pinMode(kPinButton, INPUT_PULLUP);

    pinMode(kPinBuzzer, OUTPUT);
    ledcAttachChannel(kPinBuzzer, 700, 10, kBuzzerChannel);
    ledcWriteTone(kPinBuzzer, 0);

    // Visual latch servo starts in locked position (fail-secure).
    ledcAttachChannel(kPinServo, 50, 14, kServoChannel);
    ledcWrite(kPinServo, kServoLockedDuty);
  }

  uint32_t now_ms() const override { return millis(); }

  bool is_button_pressed() const override {
    return digitalRead(kPinButton) == LOW;
  }

  void set_lock_energized(bool on) override {
    digitalWrite(kPinLock, on ? HIGH : LOW);
    ledcWrite(kPinServo, on ? kServoUnlockedDuty : kServoLockedDuty);
    if (on != lock_on_) {
      lock_on_ = on;
      Serial.println(on ? "[LOCK] UNLOCKED (relay ON, latch OPEN)"
                        : "[LOCK] LOCKED (relay OFF, latch CLOSED)");
    }
  }

  void set_led(bool on) override {
    digitalWrite(kPinLed, on ? HIGH : LOW);
  }

  void set_buzzer_hz(uint16_t hz) override {
    if (hz == current_hz_) return;
    current_hz_ = hz;
    ledcWriteTone(kPinBuzzer, hz);
  }

  void fill_random(uint8_t* dst, size_t len) override {
    esp_fill_random(dst, len);
  }

  void set_controller(const morse_core::LockController* ctrl) { ctrl_ = ctrl; }

  void on_event(const morse_core::LockEvent& ev) override {
    Serial.printf("[EVENT] %s (fail_count=%u, last_wpm=%.1f)\n",
                  event_name(ev.type), ev.fail_count, ev.last_wpm);
    if (ev.type == morse_core::LockEventType::kPasswordChanged) {
      Serial.println("[DEBUG] Custom password set — verbose Morse debug disabled.");
    }
  }

  void on_tap_debug(const morse_core::TapDebugInfo& info) override {
    if (!debug_enabled()) return;
    if (info.aborted_stuck) {
      Serial.printf("[TAP] ABORTED (>2000ms stuck guard, held=%ums)\n",
                    info.press_ms);
      return;
    }
    Serial.printf("[TAP #%u] press=%ums  gap=%ums  (T_dot=%.0fms, timeout=%lums)\n",
                  static_cast<unsigned>(info.index),
                  info.press_ms,
                  info.gap_before_ms,
                  info.t_dot_live_ms,
                  static_cast<unsigned long>(info.submit_timeout_ms));
  }

  void on_decode_debug(const morse_core::DecodeDebugInfo& info) override {
    if (!debug_enabled()) return;
    Serial.printf(
        "[DECODE] syms=%u min=%ums max=%ums ratio=%.2f clustered=%s T=%.0fms tau=%.0fms (%.1f WPM)\n",
        static_cast<unsigned>(info.symbol_count),
        info.p_min_ms,
        info.p_max_ms,
        info.ratio,
        info.clustered ? "yes" : "no",
        info.t_seq_ms,
        info.tau_seq_ms,
        info.wpm);
    Serial.printf("[MORSE]  %s\n", info.raw_symbols);
    Serial.printf("[TEXT]   \"%s\" (words=%u, unknown=%s) -> %s\n",
                  info.decoded_text,
                  static_cast<unsigned>(info.word_count),
                  info.has_unknown ? "yes" : "no",
                  info.outcome);
  }

 private:
  bool debug_enabled() const {
    return ctrl_ != nullptr && ctrl_->is_default_password();
  }

  const morse_core::LockController* ctrl_ = nullptr;
  uint16_t current_hz_ = 0;
  bool lock_on_ = false;
};

class PreferencesStore : public morse_core::IPasswordStore {
 public:
  bool begin() { return prefs_.begin(kNvsNamespace, false); }

  bool load_credentials(uint8_t salt[16], uint8_t hash[32]) override {
    if (prefs_.getBytesLength("pw_salt") != 16 ||
        prefs_.getBytesLength("pw_hash") != 32) {
      return false;
    }
    return prefs_.getBytes("pw_salt", salt, 16) == 16 &&
           prefs_.getBytes("pw_hash", hash, 32) == 32;
  }

  bool save_credentials(const uint8_t salt[16], const uint8_t hash[32]) override {
    prefs_.putUChar("pw_ver", 1);
    const size_t s = prefs_.putBytes("pw_salt", salt, 16);
    const size_t h = prefs_.putBytes("pw_hash", hash, 32);
    return (s == 16) && (h == 32);
  }

  uint32_t load_unlock_ms(uint32_t fallback_ms) override {
    return prefs_.getULong("unlock_ms", fallback_ms);
  }

  bool save_unlock_ms(uint32_t unlock_ms) override {
    return prefs_.putULong("unlock_ms", unlock_ms) == sizeof(uint32_t);
  }

  uint8_t load_fail_count() override {
    return prefs_.getUChar("fail_cnt", 0);
  }

  bool save_fail_count(uint8_t count) override {
    return prefs_.putUChar("fail_cnt", count) == 1;
  }

  void clear_all() { prefs_.clear(); }

 private:
  Preferences prefs_;
};

Esp32SimHal g_hal;
PreferencesStore g_store;
morse_core::LockController g_lock(g_hal, g_store);
String g_cmd;

void handle_serial_command(String cmd) {
  cmd.trim();
  cmd.toLowerCase();
  if (cmd.isEmpty()) return;

  if (cmd == "unlock") {
    Serial.println("[SERIAL] Simulating remote HA/Matter UNLOCK...");
    g_lock.remote_unlock();
  } else if (cmd == "lock") {
    Serial.println("[SERIAL] Simulating remote HA/Matter LOCK...");
    g_lock.remote_lock();
  } else if (cmd == "status") {
    Serial.printf("[STATUS] unlocked=%s lockout=%s fail_cnt=%u last_wpm=%.1f unlock_ms=%lu\n",
                  g_lock.is_unlocked() ? "true" : "false",
                  g_lock.is_locked_out() ? "true" : "false",
                  g_lock.fail_count(),
                  g_lock.last_wpm(),
                  static_cast<unsigned long>(g_lock.unlock_duration_ms()));
  } else if (cmd == "reset") {
    Serial.println("[SERIAL] Clearing simulated NVS and restoring build-time default password...");
    g_store.clear_all();
    g_lock.begin(DEFAULT_PW_SALT, DEFAULT_PW_HASH);
  } else {
    Serial.println("[SERIAL] Commands: unlock | lock | status | reset");
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  g_hal.init_pins();
  g_hal.set_controller(&g_lock);
  g_store.begin();
  g_lock.set_pbkdf2_iterations(DEFAULT_PW_ITERATIONS);
  g_lock.begin(DEFAULT_PW_SALT, DEFAULT_PW_HASH);

  Serial.println();
  Serial.println("=== DitDah Latch — Wokwi ESP32-C6 Simulator ===");
  Serial.println("Pins: D0(GPIO0)=Button, D1(GPIO1)=Relay/Lock, D2(GPIO2)=Buzzer, D3(GPIO21)=Red LED, GPIO4=Latch Servo");
  Serial.println("Demo password: OWL (--- .-- .-..)");
  if (g_lock.is_default_password()) {
    Serial.println("Verbose Morse debug: ENABLED (active while default password OWL is set)");
  } else {
    Serial.println("Verbose Morse debug: DISABLED (custom password is set)");
  }
  Serial.println("Change password: <Current> SET <New> SET <New>  (SET = ... . -)");
  Serial.println("Serial commands: unlock | lock | status | reset");
}

void loop() {
  g_lock.tick();
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\n' || c == '\r') {
      handle_serial_command(g_cmd);
      g_cmd = "";
    } else if (g_cmd.length() < 32) {
      g_cmd += c;
    }
  }
  delay(2);
}
