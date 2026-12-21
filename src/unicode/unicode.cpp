// Unicode-Breite (UAX #11 + Emoji) und Graphem-Cluster-Helfer (siehe unicode.hpp).
#include "unicode/unicode.hpp"

#include <algorithm>
#include <iterator>

namespace winterm::unicode {
namespace {

struct Range {
    uint32_t lo;
    uint32_t hi;
};

bool in_ranges(const Range* r, size_t n, uint32_t cp) {
    size_t lo = 0, hi = n;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (cp < r[mid].lo) hi = mid;
        else if (cp > r[mid].hi) lo = mid + 1;
        else return true;
    }
    return false;
}

// Sortierte, disjunkte Zero-Width-Bereiche (Combining Marks, Format-Zeichen, Variation Selectors, Hangul Jamo V/T).
constexpr Range kZeroWidth[] = {
    {0x0000, 0x001F}, {0x007F, 0x009F}, {0x0300, 0x036F}, {0x0483, 0x0489},
    {0x0591, 0x05BD}, {0x05BF, 0x05BF}, {0x05C1, 0x05C2}, {0x05C4, 0x05C5},
    {0x05C7, 0x05C7}, {0x0610, 0x061A}, {0x061C, 0x061C}, {0x064B, 0x065F},
    {0x0670, 0x0670}, {0x06D6, 0x06DC}, {0x06DF, 0x06E4}, {0x06E7, 0x06E8},
    {0x06EA, 0x06ED}, {0x0711, 0x0711}, {0x0730, 0x074A}, {0x07A6, 0x07B0},
    {0x07EB, 0x07F3}, {0x07FD, 0x07FD}, {0x0816, 0x0819}, {0x081B, 0x0823},
    {0x0825, 0x0827}, {0x0829, 0x082D}, {0x0859, 0x085B}, {0x0898, 0x089F},
    {0x08CA, 0x08E1}, {0x08E3, 0x0902}, {0x093A, 0x093A}, {0x093C, 0x093C},
    {0x0941, 0x0948}, {0x094D, 0x094D}, {0x0951, 0x0957}, {0x0962, 0x0963},
    {0x0981, 0x0981}, {0x09BC, 0x09BC}, {0x09C1, 0x09C4}, {0x09CD, 0x09CD},
    {0x09E2, 0x09E3}, {0x0A01, 0x0A02}, {0x0A3C, 0x0A3C}, {0x0A41, 0x0A42},
    {0x0A47, 0x0A48}, {0x0A4B, 0x0A4D}, {0x0A51, 0x0A51}, {0x0A70, 0x0A71},
    {0x0A75, 0x0A75}, {0x0E31, 0x0E31}, {0x0E34, 0x0E3A}, {0x0E47, 0x0E4E},
    {0x0EB1, 0x0EB1}, {0x0EB4, 0x0EBC}, {0x0EC8, 0x0ECD}, {0x1160, 0x11FF},
    {0x135D, 0x135F}, {0x1AB0, 0x1ACE}, {0x1DC0, 0x1DFF}, {0x200B, 0x200F},
    {0x202A, 0x202E}, {0x2060, 0x206F}, {0x20D0, 0x20F0}, {0xFE00, 0xFE0F},
    {0xFE20, 0xFE2F}, {0xFEFF, 0xFEFF}, {0xFFF9, 0xFFFB}, {0x101FD, 0x101FD},
    {0x13430, 0x1343F}, {0x1D167, 0x1D169}, {0x1D173, 0x1D182}, {0x1D185, 0x1D18B},
    {0x1D1AA, 0x1D1AD}, {0xE0001, 0xE007F}, {0xE0100, 0xE01EF},
};

// Sortierte, disjunkte Wide/Fullwidth-Bereiche (UAX #11 East Asian Wide/Fullwidth + Emoji Presentation).
constexpr Range kWide[] = {
    {0x1100, 0x115F},   // Hangul Jamo Initial
    {0x231A, 0x231B},   // Watch, Hourglass
    {0x2329, 0x232A},   // Angle Brackets
    {0x23E9, 0x23EC},   // Fast-Forward..
    {0x23F0, 0x23F0},   // Alarm Clock
    {0x23F3, 0x23F3},   // Hourglass Flowing
    {0x25FD, 0x25FE},   // Medium Squares
    {0x2614, 0x2615},   // Umbrella, Hot Beverage
    {0x2648, 0x2653},   // Zodiac
    {0x267F, 0x267F},   // Wheelchair
    {0x2693, 0x2693},   // Anchor
    {0x26A1, 0x26A1},   // High Voltage
    {0x26AA, 0x26AB},   // Circles
    {0x26BD, 0x26BE},   // Soccer, Baseball
    {0x26C4, 0x26C5},   // Snowman, Sun Behind Cloud
    {0x26CE, 0x26CE},   // Ophiuchus
    {0x26D4, 0x26D4},   // No Entry
    {0x26EA, 0x26EA},   // Church
    {0x26F2, 0x26F3},   // Fountain, Golf
    {0x26F5, 0x26F5},   // Sailboat
    {0x26FA, 0x26FA},   // Tent
    {0x26FD, 0x26FD},   // Fuel Pump
    {0x2705, 0x2705},   // White Heavy Check Mark
    {0x270A, 0x270B},   // Fist, Raised Hand
    {0x2728, 0x2728},   // Sparkles
    {0x274C, 0x274C},   // Cross Mark
    {0x274E, 0x274E},   // Cross Mark Button
    {0x2753, 0x2755},   // Question/Exclamation Ornaments
    {0x2757, 0x2757},   // Heavy Exclamation
    {0x2795, 0x2797},   // Plus, Minus, Division
    {0x27B0, 0x27B0},   // Curly Loop
    {0x27BF, 0x27BF},   // Double Curly Loop
    {0x2B1B, 0x2B1C},   // Large Squares
    {0x2B50, 0x2B50},   // Star
    {0x2B55, 0x2B55},   // Heavy Large Circle
    {0x2E80, 0x303E},   // CJK Radicals, Kangxi, Symbols
    {0x3041, 0x33FF},   // Hiragana, Katakana, Bopomofo, Kanbun, CJK Compat
    {0x3400, 0x4DBF},   // CJK Unified Ideographs Ext A
    {0x4E00, 0xA4CF},   // CJK Unified Ideographs, Yi
    {0xA960, 0xA97C},   // Hangul Jamo Ext A
    {0xAC00, 0xD7A3},   // Hangul Syllables
    {0xF900, 0xFAFF},   // CJK Compatibility Ideographs
    {0xFE10, 0xFE19},   // Vertical Forms
    {0xFE30, 0xFE6B},   // CJK Compat Forms, Small Form Variants
    {0xFF01, 0xFF60},   // Fullwidth ASCII & Punctuation
    {0xFFE0, 0xFFE6},   // Fullwidth Currency & Symbols
    {0x16FE0, 0x16FE4}, // Ideographic Symbols
    {0x17000, 0x187F7}, // Tangut
    {0x18800, 0x18CD5}, // Tangut Components
    {0x1B000, 0x1B11F}, // Kana Supplement
    {0x1B132, 0x1B167}, // Small Kana Extension
    {0x1B170, 0x1B2FB}, // Nushu
    {0x1F004, 0x1F004}, // Mahjong Red Dragon
    {0x1F0CF, 0x1F0CF}, // Playing Card Black Joker
    {0x1F18E, 0x1F18E}, // Negative Squared AB
    {0x1F191, 0x1F19A}, // Squared CL..VS
    {0x1F200, 0x1F251}, // Enclosed Ideographic Supplement
    {0x1F300, 0x1F3FA}, // Misc Symbols & Pictographs (bis vor Fitzpatrick Skin-Tones)
    {0x1F400, 0x1F64F}, // Misc Pictographs & Emoticons
    {0x1F680, 0x1F6FF}, // Transport & Map Symbols
    {0x1F7E0, 0x1F7EB}, // Colored Circles & Squares
    {0x1F900, 0x1F9FF}, // Supplemental Symbols & Pictographs
    {0x1FA70, 0x1FAFF}, // Symbols & Pictographs Extended-A
    {0x20000, 0x2FFFD}, // CJK Ext B..F
    {0x30000, 0x3FFFD}, // CJK Ext G+
};

} // namespace

int char_width(uint32_t cp) {
    if (cp >= 0x20 && cp < 0x7F) return 1; // ASCII-Fastpath
    if (in_ranges(kZeroWidth, std::size(kZeroWidth), cp)) return 0;
    if (cp >= 0x1F3FB && cp <= 0x1F3FF) return 0; // Fitzpatrick Skin-Tone-Modifier
    if (in_ranges(kWide, std::size(kWide), cp)) return 2;
    return 1;
}

bool is_extending(uint32_t cp) {
    if (cp >= 0x1F3FB && cp <= 0x1F3FF) return true; // Fitzpatrick Skin-Tones
    if ((cp >= 0xFE00 && cp <= 0xFE0F) || (cp >= 0xE0100 && cp <= 0xE01EF)) return true; // Variation Selectors
    if (cp == 0x200D || cp < 0x0300) return false; // ZWJ separat behandelt
    return in_ranges(kZeroWidth, std::size(kZeroWidth), cp);
}

} // namespace winterm::unicode
