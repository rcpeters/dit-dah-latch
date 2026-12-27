#pragma once

#include <cstddef>
#include <cstdint>

namespace morse_core {

enum class LockEventType : uint8_t {
  kMorseUnlock,
  kRemoteUnlock,
  kRelocked,
  kFailedAttempt,
  kPasswordChanged,
  kLockoutTriggered,
  kLockoutCleared,
};

struct LockEvent {
  LockEventType type = LockEventType::kFailedAttempt;
  uint8_t fail_count = 0;
  float last_wpm = 0.0f;
};

struct TapDebugInfo {
  size_t index = 0;
  uint16_t press_ms = 0;
  uint16_t gap_before_ms = 0;
  float t_dot_live_ms = 120.0f;
  uint32_t submit_timeout_ms = 1800;
  bool aborted_stuck = false;
};

struct DecodeDebugInfo {
  size_t symbol_count = 0;
  uint16_t p_min_ms = 0;
  uint16_t p_max_ms = 0;
  float ratio = 0.0f;
  bool clustered = false;
  float t_seq_ms = 120.0f;
  float tau_seq_ms = 240.0f;
  float wpm = 10.0f;
  char raw_symbols[320] = {};
  char decoded_text[160] = {};
  size_t word_count = 0;
  bool has_unknown = false;
  bool overflow = false;
  const char* outcome = "";
};

class IPlatformHal {
 public:
  virtual ~IPlatformHal() = default;
  virtual uint32_t now_ms() const = 0;
  virtual bool is_button_pressed() const = 0;      // true when D0 == LOW
  virtual void set_lock_energized(bool on) = 0;    // D1 HIGH = unlocked
  virtual void set_led(bool on) = 0;               // D3 HIGH = ON
  virtual void set_buzzer_hz(uint16_t hz) = 0;     // D2 LEDC PWM (0 = off)
  virtual void fill_random(uint8_t* dst, size_t len) = 0;
  virtual void on_event(const LockEvent& ev) = 0;  // HA / Matter adapter hook
  virtual void on_tap_debug(const TapDebugInfo&) {}
  virtual void on_decode_debug(const DecodeDebugInfo&) {}
};

class IPasswordStore {
 public:
  virtual ~IPasswordStore() = default;
  virtual bool load_credentials(uint8_t salt[16], uint8_t hash[32]) = 0;
  virtual bool save_credentials(const uint8_t salt[16], const uint8_t hash[32]) = 0;
  virtual uint32_t load_unlock_ms(uint32_t fallback_ms) = 0;
  virtual bool save_unlock_ms(uint32_t unlock_ms) = 0;
  virtual uint8_t load_fail_count() = 0;
  virtual bool save_fail_count(uint8_t count) = 0;
};

}  // namespace morse_core
