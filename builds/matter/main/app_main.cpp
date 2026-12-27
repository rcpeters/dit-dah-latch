#include "default_secret.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "morse_core/lock_controller.hpp"
#include "nvs.h"
#include "nvs_flash.h"

namespace {

constexpr const char* TAG = "ditdah_matter";
constexpr const char* kNvsNamespace = "morse_lock";

// Pin mapping matches HARDWARE.md (Table A) verbatim.
constexpr gpio_num_t kPinButton = GPIO_NUM_0;   // D0: INPUT_PULLUP, active-LOW
constexpr gpio_num_t kPinLock = GPIO_NUM_1;     // D1: LR7843 MOSFET, active-HIGH
constexpr gpio_num_t kPinBuzzer = GPIO_NUM_2;   // D2: LEDC PWM via 100 Ohm
constexpr gpio_num_t kPinLed = GPIO_NUM_21;     // D3: Red LED, active-HIGH

constexpr ledc_mode_t kLedcMode = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t kLedcTimer = LEDC_TIMER_0;
constexpr ledc_channel_t kLedcChannel = LEDC_CHANNEL_0;

class EspIdfHal : public morse_core::IPlatformHal {
 public:
  void init_pins() {
    // Fail-secure boot state: keep lock un-energized before anything else.
    gpio_reset_pin(kPinLock);
    gpio_set_direction(kPinLock, GPIO_MODE_OUTPUT);
    gpio_set_level(kPinLock, 0);

    gpio_reset_pin(kPinLed);
    gpio_set_direction(kPinLed, GPIO_MODE_OUTPUT);
    gpio_set_level(kPinLed, 0);

    gpio_reset_pin(kPinButton);
    gpio_set_direction(kPinButton, GPIO_MODE_INPUT);
    gpio_set_pull_mode(kPinButton, GPIO_PULLUP_ONLY);

    ledc_timer_config_t tcfg = {};
    tcfg.speed_mode = kLedcMode;
    tcfg.duty_resolution = LEDC_TIMER_10_BIT;
    tcfg.timer_num = kLedcTimer;
    tcfg.freq_hz = 700;
    tcfg.clk_cfg = LEDC_AUTO_CLK;
    ledc_timer_config(&tcfg);

    ledc_channel_config_t ccfg = {};
    ccfg.gpio_num = kPinBuzzer;
    ccfg.speed_mode = kLedcMode;
    ccfg.channel = kLedcChannel;
    ccfg.timer_sel = kLedcTimer;
    ccfg.duty = 0;
    ccfg.hpoint = 0;
    ledc_channel_config(&ccfg);
  }

  uint32_t now_ms() const override {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000ULL);
  }
  bool is_button_pressed() const override {
    return gpio_get_level(kPinButton) == 0;
  }
  void set_lock_energized(bool on) override {
    gpio_set_level(kPinLock, on ? 1 : 0);
  }
  void set_led(bool on) override { gpio_set_level(kPinLed, on ? 1 : 0); }
  void set_buzzer_hz(uint16_t hz) override {
    if (hz == current_hz_) return;
    current_hz_ = hz;
    if (hz == 0) {
      ledc_set_duty(kLedcMode, kLedcChannel, 0);
      ledc_update_duty(kLedcMode, kLedcChannel);
    } else {
      ledc_set_freq(kLedcMode, kLedcTimer, hz);
      ledc_set_duty(kLedcMode, kLedcChannel, 512);
      ledc_update_duty(kLedcMode, kLedcChannel);
    }
  }
  void fill_random(uint8_t* dst, size_t len) override {
    esp_fill_random(dst, len);
  }
  void on_event(const morse_core::LockEvent& ev) override {
    ESP_LOGI(TAG, "Lock event=%u fail_cnt=%u last_wpm=%.1f",
             static_cast<unsigned>(ev.type), ev.fail_count, ev.last_wpm);
    // Hook into matter_lock_report_event(ev) in matter_lock_driver.cpp
  }

 private:
  uint16_t current_hz_ = 0;
};

class NvsPasswordStore : public morse_core::IPasswordStore {
 public:
  bool load_credentials(uint8_t salt[16], uint8_t hash[32]) override {
    nvs_handle_t h;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) return false;
    size_t s_len = 16, h_len = 32;
    const esp_err_t e1 = nvs_get_blob(h, "pw_salt", salt, &s_len);
    const esp_err_t e2 = nvs_get_blob(h, "pw_hash", hash, &h_len);
    nvs_close(h);
    return (e1 == ESP_OK && e2 == ESP_OK && s_len == 16 && h_len == 32);
  }
  bool save_credentials(const uint8_t salt[16], const uint8_t hash[32]) override {
    nvs_handle_t h;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t err = nvs_set_u8(h, "pw_ver", 1);
    if (err == ESP_OK) err = nvs_set_blob(h, "pw_salt", salt, 16);
    if (err == ESP_OK) err = nvs_set_blob(h, "pw_hash", hash, 32);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
  }
  uint32_t load_unlock_ms(uint32_t fallback_ms) override {
    nvs_handle_t h;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) return fallback_ms;
    uint32_t val = fallback_ms;
    nvs_get_u32(h, "unlock_ms", &val);
    nvs_close(h);
    return val;
  }
  bool save_unlock_ms(uint32_t unlock_ms) override {
    nvs_handle_t h;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t err = nvs_set_u32(h, "unlock_ms", unlock_ms);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
  }
  uint8_t load_fail_count() override {
    nvs_handle_t h;
    if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) return 0;
    uint8_t val = 0;
    nvs_get_u8(h, "fail_cnt", &val);
    nvs_close(h);
    return val;
  }
  bool save_fail_count(uint8_t count) override {
    nvs_handle_t h;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t err = nvs_set_u8(h, "fail_cnt", count);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err == ESP_OK;
  }
};

EspIdfHal g_hal;
NvsPasswordStore g_store;
morse_core::LockController g_lock(g_hal, g_store);

void lock_poll_task(void*) {
  while (true) {
    g_lock.tick();
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

}  // namespace

extern void matter_lock_init(morse_core::LockController* controller);

extern "C" void app_main(void) {
  g_hal.init_pins();

  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    err = nvs_flash_init();
  }
  ESP_ERROR_CHECK(err);

  g_lock.set_pbkdf2_iterations(DEFAULT_PW_ITERATIONS);
  g_lock.begin(DEFAULT_PW_SALT, DEFAULT_PW_HASH);

  matter_lock_init(&g_lock);
  xTaskCreate(lock_poll_task, "morse_lock_task", 4096, nullptr, 5, nullptr);
}
