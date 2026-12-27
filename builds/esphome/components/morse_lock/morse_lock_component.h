#pragma once

#include "esphome/core/component.h"
#include "esphome/core/gpio.h"
#include "morse_core/lock_controller.hpp"

namespace esphome {
namespace morse_lock {

class MorseLockComponent : public Component,
                           public morse_core::IPlatformHal,
                           public morse_core::IPasswordStore {
 public:
  void set_button_pin(InternalGPIOPin* pin) { button_pin_ = pin; }
  void set_lock_pin(InternalGPIOPin* pin) { lock_pin_ = pin; }
  void set_buzzer_pin(InternalGPIOPin* pin) { buzzer_pin_ = pin; }
  void set_led_pin(InternalGPIOPin* pin) { led_pin_ = pin; }
  void set_default_unlock_seconds(uint32_t s) { default_unlock_ms_ = s * 1000u; }

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE; }

  // External Home Assistant / lock-entity hooks
  void remote_unlock();
  void remote_lock();
  void set_unlock_seconds(uint32_t s);
  bool is_unlocked() const;
  bool is_locked_out() const;
  uint8_t fail_count() const;
  float last_wpm() const;

  // IPlatformHal
  uint32_t now_ms() const override;
  bool is_button_pressed() const override;
  void set_lock_energized(bool on) override;
  void set_led(bool on) override;
  void set_buzzer_hz(uint16_t hz) override;
  void fill_random(uint8_t* dst, size_t len) override;
  void on_event(const morse_core::LockEvent& ev) override;

  // IPasswordStore (ESP-IDF NVS)
  bool load_credentials(uint8_t salt[16], uint8_t hash[32]) override;
  bool save_credentials(const uint8_t salt[16], const uint8_t hash[32]) override;
  uint32_t load_unlock_ms(uint32_t fallback_ms) override;
  bool save_unlock_ms(uint32_t unlock_ms) override;
  uint8_t load_fail_count() override;
  bool save_fail_count(uint8_t count) override;

 private:
  InternalGPIOPin* button_pin_{nullptr};
  InternalGPIOPin* lock_pin_{nullptr};
  InternalGPIOPin* buzzer_pin_{nullptr};
  InternalGPIOPin* led_pin_{nullptr};
  uint32_t default_unlock_ms_{4000};
  uint16_t current_hz_{0};

  morse_core::LockController controller_{*this, *this};
};

}  // namespace morse_lock
}  // namespace esphome
