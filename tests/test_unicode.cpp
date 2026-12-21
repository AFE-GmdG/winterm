// Dedizierte Unicode-Testsuite (US-006): UAX #11 Breite, Graphem-Cluster (UAX #29),
// Wide-Handling, ZWJ/VS15/VS16, Skin-Tones, Flaggen und line_text-Roundtrip.
#include "unicode/unicode.hpp"
#include "vt/vt.hpp"

#include <cstdio>
#include <string>

namespace {

int g_failed = 0;

void check(bool cond, const char* name) {
    if (!cond) {
        std::printf("FAIL: %s\n", name);
        ++g_failed;
    }
}

} // namespace

int main() {
    using namespace winterm::unicode;
    using winterm::vt::Vt;

    // 1. UAX #11 Breiten
    check(char_width(' ') == 1, "space width 1");
    check(char_width('A') == 1, "ASCII width 1");
    check(char_width(0x00E4) == 1, "umlaut width 1");
    check(char_width(0x000A) == 0, "control width 0");
    check(char_width(0x0301) == 0, "combining acute width 0");
    check(char_width(0xFE0F) == 0, "VS16 width 0");
    check(char_width(0x1F3FE) == 0, "skin-tone width 0");
    check(char_width(0x3042) == 2, "hiragana width 2");
    check(char_width(0x65E5) == 2, "CJK width 2");
    check(char_width(0xAC00) == 2, "Hangul width 2");
    check(char_width(0xFF21) == 2, "Fullwidth A width 2");
    check(char_width(0x1F680) == 2, "Rocket emoji width 2");

    // 2. NFD Combining Mark (e + U+0301) -> 1 Zelle
    {
        Vt vt(10, 2, {});
        vt.feed("e\xCC\x81x");
        check(vt.grid().cx() == 2, "e+acute + x advances 2 cols");
        const auto* c0 = vt.grid().at(0, 0);
        const auto* c1 = vt.grid().at(0, 1);
        check(c0 && c0->cp == 'e' && c0->extra_len == 1 && c0->extra[0] == 0x0301, "e+acute cluster");
        check(c1 && c1->cp == 'x' && c1->extra_len == 0, "next char x clean");
    }

    // 3. VS16-Upgrade: U+2600 (Sun, 1 col) + U+FE0F -> 2 cols
    {
        Vt vt(10, 2, {});
        vt.feed("\xE2\x98\x80\xEF\xB8\x8F");
        const auto* c0 = vt.grid().at(0, 0);
        const auto* c1 = vt.grid().at(0, 1);
        check(vt.grid().cx() == 2, "sun+VS16 upgrades to 2 cols");
        check(c0 && c0->wide && !c0->wide_cont && c0->extra_len == 1 && c0->extra[0] == 0xFE0F,
              "sun+VS16 base cell");
        check(c1 && c1->wide_cont, "sun+VS16 continuation cell");
    }

    // 4. Flagge (DE) + Skin-Tone + ZWJ-Familie
    {
        Vt vt(20, 2, {});
        vt.feed("\xF0\x9F\x87\xA9\xF0\x9F\x87\xAA"); // DE
        vt.feed("\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBE"); // Thumbs up + skin tone
        const std::string fam =
            "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D"
            "\xF0\x9F\x91\xA7\xE2\x80\x8D\xF0\x9F\x91\xA6";
        vt.feed(fam);
        check(vt.grid().cx() == 6, "flag+skin+family occupy 6 cols");
        check(std::string(vt.grid().line_text(0)).find(fam) != std::string::npos,
              "line_text preserves ZWJ family");
    }

    // 5. Zwei identische Wide-Zeichen nebeneinander + Wrap vor Wide-Char am Zeilenende
    {
        Vt vt(3, 2, {});
        vt.feed("\xE6\x97\xA5\xE6\x97\xA5"); // "日日" in 3-Spalten-Grid: 1. auf col 0..1, 2. bricht auf Zeile 1 um
        const auto* r0c0 = vt.grid().at(0, 0);
        const auto* r0c1 = vt.grid().at(0, 1);
        const auto* r1c0 = vt.grid().at(1, 0);
        const auto* r1c1 = vt.grid().at(1, 1);
        check(r0c0 && r0c0->cp == 0x65E5 && !r0c0->wide_cont, "first wide at 0,0");
        check(r0c1 && r0c1->wide_cont, "first wide cont at 0,1");
        check(r1c0 && r1c0->cp == 0x65E5 && !r1c0->wide_cont, "second wide wraps to 1,0");
        check(r1c1 && r1c1->wide_cont, "second wide cont at 1,1");
    }

    if (g_failed == 0) {
        std::printf("test_unicode: PASS\n");
        return 0;
    }
    return 1;
}
