#pragma once

#include <cstdint>

#include "morse_core/adaptive_decoder.hpp"
#include "morse_core/feedback_player.hpp"
#include "morse_core/hal_interfaces.hpp"
#include "morse_core/password_manager.hpp"

namespace morse_core {

enum class LockState : uint8_t {
  kIdle,
  kReceiving,
  kEvaluating,
  kUnlocking,
  kFeedbackOk,
  kFeedbackNo,
  kLockedOut,
};

class LockController {
 public:
  static constexpr uint8_t kMaxFailedAttempts = 5;
  static constexpr uint32_t kLockoutMs = 30000;
  static constexpr uint32_t kDefaultUnlockMs = 4000;
  static constexpr uint32_t kMinUnlockMs = 2000;
  static constexpr uint32_t kMaxUnlockMs = 10000;
  static constexpr uint16_t kSidetoneHz = 700;

  LockController(IPlatformHal& hal, IPasswordStore& store);

  void begin(const uint8_t default_salt[16], const uint8_t default_hash[32]);
  void tick();
  void remote_unlock();
  void remote_lock();
  void set_unlock_duration_ms(uint32_t ms);
  uint32_t unlock_duration_ms() const { return unlock_ms_; }
  void set_pbkdf2_iterations(uint32_t iterations) {
    passwords_.set_iterations(iterations);
  }

  LockState state() const { return state_; }
  bool is_unlocked() const { return state_ == LockState::kUnlocking; }
  bool is_locked_out() const { return state_ == LockState::kLockedOut; }
  bool is_default_password() const { return passwords_.is_default_password(); }
  uint8_t fail_count() const { return fail_count_; }
  float last_wpm() const { return last_wpm_; }

 private:
  void enter_unlock(bool remote);
  void enter_relock();
  void enter_feedback_no(bool count_failure);
  void enter_feedback_ok();
  void evaluate_sequence();
  void reset_button_tracking(uint32_t now_ms, bool raw_pressed);

  IPlatformHal& hal_;
  IPasswordStore& store_;
  AdaptiveMorseDecoder decoder_;
  PasswordManager passwords_;
  FeedbackPlayer feedback_;

  LockState state_ = LockState::kIdle;
  uint32_t unlock_ms_ = kDefaultUnlockMs;
  uint32_t state_start_ms_ = 0;
  uint32_t lockout_start_ms_ = 0;
  uint8_t fail_count_ = 0;
  float last_wpm_ = 10.0f;

  // Debounced button edge tracking
  bool raw_pressed_ = false;
  bool stable_pressed_ = false;
  uint32_t last_raw_change_ms_ = 0;
  uint32_t press_start_ms_ = 0;
  uint32_t last_release_ms_ = 0;
  bool stuck_aborted_ = false;
};

}  // namespace morse_core
