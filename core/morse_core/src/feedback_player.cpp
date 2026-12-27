#include "morse_core/feedback_player.hpp"

namespace morse_core {
namespace {

// "NO" = -. --- at 100 ms unit (12 WPM), 350 Hz buzz + synchronized red LED
constexpr FeedbackStep kPatternNo[] = {
    {300, 350, true},   // -
    {100, 0, false},    // intra-char gap
    {100, 350, true},   // .
    {300, 0, false},    // char gap
    {300, 350, true},   // -
    {100, 0, false},    // intra-char gap
    {300, 350, true},   // -
    {100, 0, false},    // intra-char gap
    {300, 350, true},   // -
};

// "OK" = --- -.- at 100 ms unit, 880 Hz tone + confirmation chime
constexpr FeedbackStep kPatternOk[] = {
    {300, 880, true},   // -
    {100, 0, false},    // intra-char gap
    {300, 880, true},   // -
    {100, 0, false},    // intra-char gap
    {300, 880, true},   // -
    {300, 0, false},    // char gap
    {300, 880, true},   // -
    {100, 0, false},    // intra-char gap
    {100, 880, true},   // .
    {100, 0, false},    // intra-char gap
    {300, 880, true},   // -
    {200, 0, false},    // pause before chime
    {80, 659, true},    // E5
    {140, 988, true},   // B5
};

// Ascending unlock chime (LED stays solid ON during unlock)
constexpr FeedbackStep kPatternUnlockChime[] = {
    {80, 523, true},    // C5
    {80, 659, true},    // E5
    {160, 784, true},   // G5
};

}  // namespace

void FeedbackPlayer::start_pattern(const FeedbackStep* steps, size_t count) {
  steps_ = steps;
  count_ = count;
  index_ = 0;
  active_ = (count > 0);
  started_ = false;
}

void FeedbackPlayer::play_no() {
  start_pattern(kPatternNo, sizeof(kPatternNo) / sizeof(kPatternNo[0]));
}

void FeedbackPlayer::play_ok() {
  start_pattern(kPatternOk, sizeof(kPatternOk) / sizeof(kPatternOk[0]));
}

void FeedbackPlayer::play_unlock_chime() {
  start_pattern(kPatternUnlockChime,
                sizeof(kPatternUnlockChime) / sizeof(kPatternUnlockChime[0]));
}

void FeedbackPlayer::stop() {
  active_ = false;
  started_ = false;
  steps_ = nullptr;
  count_ = 0;
  index_ = 0;
}

void FeedbackPlayer::stop(IPlatformHal& hal) {
  stop();
  hal.set_buzzer_hz(0);
  hal.set_led(false);
}

void FeedbackPlayer::tick(uint32_t now_ms, IPlatformHal& hal) {
  if (!active_ || steps_ == nullptr || count_ == 0) {
    return;
  }

  if (!started_) {
    started_ = true;
    step_start_ms_ = now_ms;
    hal.set_led(steps_[index_].led_on);
    hal.set_buzzer_hz(steps_[index_].buzzer_hz);
    return;
  }

  if (static_cast<uint32_t>(now_ms - step_start_ms_) >= steps_[index_].duration_ms) {
    ++index_;
    if (index_ >= count_) {
      hal.set_buzzer_hz(0);
      active_ = false;
      started_ = false;
      steps_ = nullptr;
      count_ = 0;
      index_ = 0;
      return;
    }
    step_start_ms_ = now_ms;
    hal.set_led(steps_[index_].led_on);
    hal.set_buzzer_hz(steps_[index_].buzzer_hz);
  }
}

}  // namespace morse_core
