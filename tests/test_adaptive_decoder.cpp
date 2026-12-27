#include <cstdint>
#include <string>
#include <string_view>

#include "morse_core/adaptive_decoder.hpp"
#include "morse_core/morse_table.hpp"
#include "test_harness.hpp"

using namespace morse_core;

namespace {

const char* char_to_morse(char c) {
  switch (c) {
    case 'A': return ".-";
    case 'B': return "-...";
    case 'C': return "-.-.";
    case 'D': return "-..";
    case 'E': return ".";
    case 'F': return "..-.";
    case 'G': return "--.";
    case 'H': return "....";
    case 'I': return "..";
    case 'J': return ".---";
    case 'K': return "-.-";
    case 'L': return ".-..";
    case 'M': return "--";
    case 'N': return "-.";
    case 'O': return "---";
    case 'P': return ".--.";
    case 'Q': return "--.-";
    case 'R': return ".-.";
    case 'S': return "...";
    case 'T': return "-";
    case 'U': return "..-";
    case 'V': return "...-";
    case 'W': return ".--";
    case 'X': return "-..-";
    case 'Y': return "-.--";
    case 'Z': return "--..";
    case '0': return "-----";
    case '1': return ".----";
    case '2': return "..---";
    case '3': return "...--";
    case '4': return "....-";
    case '5': return ".....";
    case '6': return "-....";
    case '7': return "--...";
    case '8': return "---..";
    case '9': return "----.";
    default: return "";
  }
}

void feed_phrase(AdaptiveMorseDecoder& dec,
                 std::string_view phrase,
                 float unit_ms,
                 bool jitter = false) {
  dec.reset_buffer();
  uint32_t rng = 0x12345678u;
  auto next_scale = [&]() -> float {
    if (!jitter) return 1.0f;
    rng = rng * 1664525u + 1013904223u;
    const float u = static_cast<float>((rng >> 8) & 0xFFFFu) / 65535.0f;
    return 0.80f + 0.40f * u;  // ±20% human jitter
  };

  uint16_t pending_gap = 0;
  bool first = true;
  for (size_t wi = 0; wi < phrase.size(); ++wi) {
    char ch = phrase[wi];
    if (ch == ' ') {
      pending_gap = static_cast<uint16_t>(7.0f * unit_ms * (jitter ? next_scale() : 1.0f));
      continue;
    }
    const char* code = char_to_morse(ch);
    for (size_t si = 0; code[si] != '\0'; ++si) {
      const float base_p = (code[si] == '.') ? unit_ms : (3.0f * unit_ms);
      const uint16_t press = static_cast<uint16_t>(base_p * next_scale());
      dec.on_press_release(press, first ? 0 : pending_gap);
      first = false;
      pending_gap = static_cast<uint16_t>(1.0f * unit_ms * next_scale());
    }
    // Character gap if next char is not a space or end
    if (wi + 1 < phrase.size() && phrase[wi + 1] != ' ') {
      pending_gap = static_cast<uint16_t>(3.0f * unit_ms * next_scale());
    }
  }
}

}  // namespace

TEST_CASE(morse_table_complete_itu) {
  const std::string all = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
  for (char c : all) {
    CHECK_EQ(morse_table_lookup(char_to_morse(c)), c);
  }
  CHECK_EQ(morse_table_lookup("......"), '?');
  CHECK_EQ(morse_table_lookup(""), '?');
}

TEST_CASE(adaptive_decoder_speeds_6_12_25_wpm) {
  AdaptiveMorseDecoder dec;

  // 6 WPM (T = 200 ms)
  feed_phrase(dec, "OWL", 200.0f);
  DecodedSequence s6 = dec.finalize_sequence();
  CHECK(!s6.has_unknown);
  CHECK_EQ(s6.word_count, static_cast<size_t>(1));
  CHECK_EQ(s6.word(0), std::string_view("OWL"));
  CHECK_NEAR(s6.wpm, 6.0f, 1.0f);
  dec.commit_accepted_speed();

  // 12 WPM (T = 100 ms)
  feed_phrase(dec, "FOX9", 100.0f);
  DecodedSequence s12 = dec.finalize_sequence();
  CHECK(!s12.has_unknown);
  CHECK_EQ(s12.word_count, static_cast<size_t>(1));
  CHECK_EQ(s12.word(0), std::string_view("FOX9"));
  CHECK_NEAR(s12.wpm, 12.0f, 1.5f);
  dec.commit_accepted_speed();

  // 25 WPM (T = 48 ms)
  feed_phrase(dec, "DITDAH", 48.0f);
  DecodedSequence s25 = dec.finalize_sequence();
  CHECK(!s25.has_unknown);
  CHECK_EQ(s25.word_count, static_cast<size_t>(1));
  CHECK_EQ(s25.word(0), std::string_view("DITDAH"));
  CHECK_NEAR(s25.wpm, 25.0f, 3.0f);
}

TEST_CASE(adaptive_decoder_speed_switch_and_jitter) {
  AdaptiveMorseDecoder dec;

  // Start slow (6 WPM) and commit
  feed_phrase(dec, "OWL", 200.0f);
  CHECK_EQ(dec.finalize_sequence().word(0), std::string_view("OWL"));
  dec.commit_accepted_speed();

  // Immediately jump to fast (24 WPM, T = 50 ms) with ±20% jitter
  feed_phrase(dec, "OWL SET FOX SET FOX", 50.0f, true);
  DecodedSequence seq = dec.finalize_sequence();
  CHECK(!seq.has_unknown);
  CHECK_EQ(seq.word_count, static_cast<size_t>(5));
  CHECK_EQ(seq.word(0), std::string_view("OWL"));
  CHECK_EQ(seq.word(1), std::string_view("SET"));
  CHECK_EQ(seq.word(2), std::string_view("FOX"));
  CHECK_EQ(seq.word(3), std::string_view("SET"));
  CHECK_EQ(seq.word(4), std::string_view("FOX"));
}

TEST_CASE(adaptive_decoder_all_dot_and_all_dash_fallback) {
  AdaptiveMorseDecoder dec;

  // Establish 10 WPM baseline (T = 120 ms)
  feed_phrase(dec, "OWL", 120.0f);
  CHECK_EQ(dec.finalize_sequence().word(0), std::string_view("OWL"));
  dec.commit_accepted_speed();

  // All-dot word (EEE)
  feed_phrase(dec, "EEE", 120.0f);
  DecodedSequence eee = dec.finalize_sequence();
  CHECK(!eee.has_unknown);
  CHECK_EQ(eee.word(0), std::string_view("EEE"));

  // All-dot digit sequence (555)
  feed_phrase(dec, "555", 120.0f);
  DecodedSequence fives = dec.finalize_sequence();
  CHECK(!fives.has_unknown);
  CHECK_EQ(fives.word(0), std::string_view("555"));

  // All-dash word (OOO)
  feed_phrase(dec, "OOO", 120.0f);
  DecodedSequence ooo = dec.finalize_sequence();
  CHECK(!ooo.has_unknown);
  CHECK_EQ(ooo.word(0), std::string_view("OOO"));
}

TEST_CASE(adaptive_decoder_debounce_stuck_and_max_buffer) {
  AdaptiveMorseDecoder dec;
  dec.reset_buffer();

  // Bounces (<25 ms) and stuck presses (>2000 ms) are ignored
  dec.on_press_release(10, 0);
  dec.on_press_release(24, 0);
  dec.on_press_release(2500, 0);
  CHECK_EQ(dec.symbol_count(), static_cast<size_t>(0));

  // Worst-case 12-digit password change = 190 symbols fits in 256-symbol buffer
  const std::string worst = "123456789012 SET 987654321098 SET 987654321098";
  feed_phrase(dec, worst, 100.0f);
  CHECK_EQ(dec.symbol_count(), static_cast<size_t>(190));
  DecodedSequence seq = dec.finalize_sequence();
  CHECK(!seq.has_unknown);
  CHECK(!seq.overflow);
  CHECK_EQ(seq.word_count, static_cast<size_t>(5));
  CHECK_EQ(seq.word(0), std::string_view("123456789012"));
  CHECK_EQ(seq.word(2), std::string_view("987654321098"));
  CHECK_EQ(seq.word(4), std::string_view("987654321098"));
}

int main() { return test_harness::run_all(); }
