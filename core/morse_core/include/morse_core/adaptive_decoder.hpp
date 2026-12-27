#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "morse_core/hal_interfaces.hpp"

namespace morse_core {

struct DecodedSequence {
  static constexpr size_t kMaxWords = 8;
  static constexpr size_t kMaxWordLen = 16;

  char words[kMaxWords][kMaxWordLen + 1] = {};
  size_t word_lens[kMaxWords] = {};
  size_t word_count = 0;
  bool has_unknown = false;
  bool overflow = false;
  float wpm = 10.0f;

  void append_char(char c);
  void end_word();
  std::string_view word(size_t index) const;
};

struct SymbolEvent {
  uint16_t press_ms = 0;
  uint16_t gap_after_ms = 0;
};

class AdaptiveMorseDecoder {
 public:
  static constexpr size_t kMaxSymbols = 256;
  static constexpr uint16_t kMinDotMs = 40;
  static constexpr uint16_t kMaxDotMs = 240;
  static constexpr uint16_t kDebounceMs = 25;
  static constexpr uint16_t kStuckPressMs = 2000;
  static constexpr float kEmaAlpha = 0.25f;

  void reset_buffer();
  void on_press_release(uint16_t press_ms, uint16_t gap_before_ms);
  size_t symbol_count() const { return count_; }
  uint32_t submit_timeout_ms() const;     // clamp(11 * T_dot, 1800, 3000)
  DecodedSequence finalize_sequence();    // Hybrid EMA + 1D 2-cluster split
  void commit_accepted_speed();           // Updates persistent EMA baseline
  void discard_pending_speed();           // Reverts live EMA after rejected input
  float current_wpm() const;
  float live_dot_ms() const { return t_dot_live_; }
  const DecodeDebugInfo& last_decode_debug() const { return last_debug_; }

 private:
  static float clamp_dot(float ms);
  static float clamp_dash(float dot_ms, float dash_ms);

  SymbolEvent buf_[kMaxSymbols] = {};
  size_t count_ = 0;

  // Persistent baseline (updated only on accepted sequences)
  float t_dot_ema_ = 120.0f;
  float t_dash_ema_ = 360.0f;

  // Live tracking for current sequence submit timeout
  float t_dot_live_ = 120.0f;
  float t_dash_live_ = 360.0f;

  // Pending cluster estimate from last finalize_sequence()
  float last_mu_dot_ = 120.0f;
  float last_mu_dash_ = 360.0f;
  bool last_clustered_ = false;
  bool has_pending_speed_ = false;
  DecodeDebugInfo last_debug_{};
};

}  // namespace morse_core
