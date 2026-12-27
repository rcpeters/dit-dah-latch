#pragma once

#include <string_view>

namespace morse_core {

// Looks up an ITU Morse glyph (e.g. ".-" -> 'A', "-----" -> '0').
// Returns '?' if the glyph is unrecognized.
char morse_table_lookup(std::string_view glyph);

}  // namespace morse_core
