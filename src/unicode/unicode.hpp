// Unicode-Breite (UAX #11 + Emoji) und Graphem-Cluster-Helfer (UAX #29) für winterm (us_006).
#pragma once

#include <cstdint>

namespace winterm::unicode {

// Anzeigebreite eines Codepoints in Terminalzellen:
//   0 = Steuerzeichen, Combining Marks, Format-Zeichen, Variation Selectors
//   2 = East Asian Wide / Fullwidth + Emoji Presentation (UAX #11 / Unicode 15.1)
//   1 = Standard
int char_width(uint32_t cp);

// Combining Marks, Variation Selectors, Fitzpatrick Skin-Tone-Modifier (hängen an Vorgängerzelle).
bool is_extending(uint32_t cp);

inline bool is_zwj(uint32_t cp) { return cp == 0x200Du; }
inline bool is_regional_indicator(uint32_t cp) { return cp >= 0x1F1E6u && cp <= 0x1F1FFu; }
inline bool is_vs16(uint32_t cp) { return cp == 0xFE0Fu; }
inline bool is_vs15(uint32_t cp) { return cp == 0xFE0Eu; }

} // namespace winterm::unicode
