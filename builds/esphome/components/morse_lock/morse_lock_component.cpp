#include "morse_lock_component.h"

#include "default_secret.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "nvs.h"
#include "nvs_flash.h"

namespace esphome {
namespace morse_lock {

static const char* const TAG = "morse_lock";
static constexpr const char* kNvsNamespace = "morse_lock";
static constexpr ledc_mode_t kLedcMode = LEDC_LOW_SPEED_MODE;
static constexpr ledc_timer_t kLedcTimer = LEDC_TIMER_0;
static constexpr ledc_channel_t kLedcChannel = LEDC_CHANNEL_0;

void MorseLockComponent::setup() {
  // Fail-secure boot state: keep lock MOSFET LOW immediately.
  if (lock_pin_ != nullptr) {
    lock_pin_->setup();
    lock_pin_->digital_write(false);
  }
  if (led_pin_ != nullptr) {
    led_pin_->setup();
    led_pin_->digital_write(false);
  }
  if (button_pin_ != nullptr) {
    button_pin_->pin_mode(gpio::FLAG_INPUT | gpio::FLAG_PULLUP);
  }
  if (buzzer_pin_ != nullptr) {
    ledc_timer_config_t tcfg = {};
    tcfg.speed_mode = kLedcMode;
    tcfg.duty_resolution = LEDC_TIMER_10_BIT;
    tcfg.timer_num = kLedcTimer;
    tcfg.freq_hz = 700;
    tcfg.clk_cfg = LEDC_AUTO_CLK;
    ledc_timer_config(&tcfg);

    ledc_channel_config_t ccfg = {};
    ccfg.gpio_num = buzzer_pin_->get_pin();
    ccfg.speed_mode = kLedcMode;
    ccfg.channel = kLedcChannel;
    ccfg.timer_sel = kLedcTimer;
    ccfg.duty = 0;
    ccfg.hpoint = 0;
    ledc_channel_config(&ccfg);
  }

  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    nvs_flash_erase();
    nvs_flash_init();
  }

  controller_.set_pbkdf2_iterations(DEFAULT_PW_ITERATIONS);
  controller_.set_unlock_duration_ms(default_unlock_ms_);
  controller_.begin(DEFAULT_PW_SALT, DEFAULT_PW_HASH);
}

void MorseLockComponent::loop() { controller_.tick(); }

void MorseLockComponent::dump_config() {
  ESP_LOGCONFIG(TAG, "DitDah Latch (morse_core)");
  LOG_PIN("  Button Pin (D0): ", button_pin_);
  LOG_PIN("  Lock Pin   (D1): ", lock_pin_);
  LOG_PIN("  Buzzer Pin (D2): ", buzzer_pin_);
  LOG_PIN("  LED Pin    (D3): ", led_pin_);
}

void MorseLockComponent::remote_unlock() { controller_.remote_unlock(); }
void MorseLockComponent::remote_lock() { controller_.remote_lock(); }
void MorseLockComponent::set_unlock_seconds(uint32_t s) {
  controller_.set_unlock_duration_ms(s * 1000u);
}
bool MorseLockComponent::is_unlocked() const { return controller_.is_unlocked(); }
bool MorseLockComponent::is_locked_out() const { return controller_.is_locked_out(); }
uint8_t MorseLockComponent::fail_count() const { return controller_.fail_count(); }
float MorseLockComponent::last_wpm() const { return controller_.last_wpm(); }

uint32_t MorseLockComponent::now_ms() const {
  return static_cast<uint32_t>(esp_timer_get_time() / 1000ULL);
}

bool MorseLockComponent::is_button_pressed() const {
  return button_pin_ != nullptr && !button_pin_->digital_read();
}

void MorseLockComponent::set_lock_energized(bool on) {
  if (lock_pin_ != nullptr) lock_pin_->digital_write(on);
}

void MorseLockComponent::set_led(bool on) {
  if (led_pin_ != nullptr) led_pin_->digital_write(on);
}

void MorseLockComponent::set_buzzer_hz(uint16_t hz) {
  if (buzzer_pin_ == nullptr || hz == current_hz_) return;
  current_hz_ = hz;
  if (hz == 0) {
    ledc_set_duty(kLedcMode, kLedcChannel, 0);
    ledc_update_duty(kLedcMode, kLedcChannel);
  } else {
    ledc_set_freq(kLedcMode, kLedcTimer, hz);
    ledc_set_duty(kLedcMode, kLedcChannel, 512);  // 50% duty cycle
    ledc_update_duty(kLedcMode, kLedcChannel);
  }
}

void MorseLockComponent::fill_random(uint8_t* dst, size_t len) {
  esp_fill_random(dst, len);
}

void MorseLockComponent::on_event(const morse_core::LockEvent& ev) {
  ESP_LOGI(TAG, "Event type=%u fail_count=%u last_wpm=%.1f",
           static_cast<unsigned>(ev.type), ev.fail_count, ev.last_wpm);
}

bool MorseLockComponent::load_credentials(uint8_t salt[16], uint8_t hash[32]) {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) return false;
  size_t s_len = 16;
  size_t h_len = 32;
  const esp_err_t e1 = nvs_get_blob(h, "pw_salt", salt, &s_len);
  const esp_err_t e2 = nvs_get_blob(h, "pw_hash", hash, &h_len);
  nvs_close(h);
  return (e1 == ESP_OK && e2 == ESP_OK && s_len == 16 && h_len == 32);
}

bool MorseLockComponent::save_credentials(const uint8_t salt[16],
                                          const uint8_t hash[32]) {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
  esp_err_t err = nvs_set_u8(h, "pw_ver", 1);
  if (err == ESP_OK) err = nvs_set_blob(h, "pw_salt", salt, 16);
  if (err == ESP_OK) err = nvs_set_blob(h, "pw_hash", hash, 32);
  if (err == ESP_OK) err = nvs_commit(h);
  nvs_close(h);
  return err == ESP_OK;
}

uint32_t MorseLockComponent::load_unlock_ms(uint32_t fallback_ms) {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) return fallback_ms;
  uint32_t val = fallback_ms;
  nvs_get_u32(h, "unlock_ms", &val);
  nvs_close(h);
  return val;
}

bool MorseLockComponent::save_unlock_ms(uint32_t unlock_ms) {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
  esp_err_t err = nvs_set_u32(h, "unlock_ms", unlock_ms);
  if (err == ESP_OK) err = nvs_commit(h);
  nvs_close(h);
  return err == ESP_OK;
}

uint8_t MorseLockComponent::load_fail_count() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) return 0;
  uint8_t val = 0;
  nvs_get_u8(h, "fail_cnt", &val);
  nvs_close(h);
  return val;
}

bool MorseLockComponent::save_fail_count(uint8_t count) {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
  esp_err_t err = nvs_set_u8(h, "fail_cnt", count);
  if (err == ESP_OK) err = nvs_commit(h);
  nvs_close(h);
  return err == ESP_OK;
}

}  // namespace morse_lock
}  // namespace esphome
