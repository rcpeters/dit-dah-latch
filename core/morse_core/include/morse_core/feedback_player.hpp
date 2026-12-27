#pragma once

#include <cstddef>
#include <cstdint>

#include "morse_core/hal_interfaces.hpp"

namespace morse_core {

struct FeedbackStep {
  uint16_t duration_ms;
  uint16_t buzzer_hz;
  bool led_on;
};

class FeedbackPlayer {
 public:
  void play_no();
  void play_ok();
  void play_unlock_chime();
  void stop(IPlatformHal& hal);
  void stop();
  bool is_active() const { return active_; }
  void tick(uint32_t now_ms, IPlatformHal& hal);

 private:
  void start_pattern(const FeedbackStep* steps, size_t count);

  const FeedbackStep* steps_ = nullptr;
  size_t count_ = 0;
  size_t index_ = 0;
  uint32_t step_start_ms_ = 0;
  bool active_ = false;
  bool started_ = false;
};

}  // namespace morse_core
