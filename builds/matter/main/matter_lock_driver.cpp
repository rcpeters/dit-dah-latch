#include <esp_err.h>
#include <esp_log.h>
#include <esp_matter.h>
#include <esp_matter_core.h>
#include <app/clusters/door-lock-server/door-lock-server.h>

#include "morse_core/lock_controller.hpp"

using namespace esp_matter;
using namespace chip::app::Clusters;

namespace {

constexpr const char* TAG = "matter_lock_driver";
morse_core::LockController* g_controller = nullptr;
uint16_t g_lock_endpoint_id = 0;

esp_err_t app_attribute_update_cb(attribute::callback_type_t type,
                                  uint16_t endpoint_id,
                                  uint32_t cluster_id,
                                  uint32_t attribute_id,
                                  esp_matter_attr_val_t* val,
                                  void*) {
  if (type != attribute::PRE_UPDATE || endpoint_id != g_lock_endpoint_id ||
      g_controller == nullptr) {
    return ESP_OK;
  }

  if (cluster_id == DoorLock::Id) {
    if (attribute_id == DoorLock::Attributes::LockState::Id) {
      if (val->val.u8 == static_cast<uint8_t>(DoorLock::DlLockState::kUnlocked)) {
        g_controller->remote_unlock();
      } else if (val->val.u8 ==
                 static_cast<uint8_t>(DoorLock::DlLockState::kLocked)) {
        g_controller->remote_lock();
      }
    } else if (attribute_id == DoorLock::Attributes::AutoRelockTime::Id) {
      g_controller->set_unlock_duration_ms(val->val.u32 * 1000u);
    }
  }
  return ESP_OK;
}

esp_err_t app_identification_cb(identification::callback_type_t,
                                uint16_t,
                                uint8_t,
                                uint8_t,
                                void*) {
  return ESP_OK;
}

void app_event_cb(const ChipDeviceEvent* event, intptr_t) {
  ESP_LOGI(TAG, "CHIP device event: %d", static_cast<int>(event->Type));
}

}  // namespace

void matter_lock_init(morse_core::LockController* controller) {
  g_controller = controller;

  node::config_t node_config;
  node_t* node = node::create(&node_config, app_attribute_update_cb,
                              app_identification_cb);

  endpoint::door_lock::config_t lock_config;
  lock_config.door_lock.lock_state =
      static_cast<uint8_t>(DoorLock::DlLockState::kLocked);
  lock_config.door_lock.auto_relock_time =
      controller->unlock_duration_ms() / 1000u;

  endpoint_t* ep =
      endpoint::door_lock::create(node, &lock_config, ENDPOINT_FLAG_NONE, nullptr);
  if (ep == nullptr) {
    ESP_LOGE(TAG, "Failed to create Matter Door Lock endpoint");
    return;
  }
  g_lock_endpoint_id = endpoint::get_id(ep);
  ESP_ERROR_CHECK(esp_matter::start(app_event_cb));
  ESP_LOGI(TAG, "Matter Door Lock endpoint %u started (WrongCodeLimit=5, Disable=30s)",
           g_lock_endpoint_id);
}
