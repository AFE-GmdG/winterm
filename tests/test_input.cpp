// Unit-Tests für US-005 (key_to_vt, SGR-1006-Maus, Bracketed Paste, IME UTF-16->UTF-8, VT-Modes)
// sowie US-008 (CLI-Shell-Auswahl).
#include "config/cli.hpp"
#include "ui/keys.hpp"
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
    using namespace winterm::ui;

    // 1. key_to_vt: Normal-Pfeile vs. DECCKM + xterm-Modifier (1 + shift + 2*alt + 4*ctrl)
    check(key_to_vt(VK_UP, false, false, false, false, false) == u"\x1b[A", "up normal");
    check(key_to_vt(VK_UP, false, false, false, false, true) == u"\x1bOA", "up DECCKM");
    check(key_to_vt(VK_DOWN, false, false, false, false, true) == u"\x1bOB", "down DECCKM");
    check(key_to_vt(VK_RIGHT, false, false, false, false, true) == u"\x1bOC", "right DECCKM");
    check(key_to_vt(VK_LEFT, false, false, false, false, true) == u"\x1bOD", "left DECCKM");
    check(key_to_vt(VK_UP, false, false, false, true, false) == u"\x1b[1;2A", "shift+up (mod 2)");
    check(key_to_vt(VK_UP, false, false, true, false, false) == u"\x1b[1;3A", "alt+up (mod 3)");
    check(key_to_vt(VK_UP, false, true, false, false, false) == u"\x1b[1;5A", "ctrl+up (mod 5)");
    check(key_to_vt(VK_UP, true, false, false, false, false).empty(), "key_up ignored");

    // 2. Shift+Tab, Ctrl+Space, F1..F12
    check(key_to_vt(VK_TAB, false, false, false, true) == u"\x1b[Z", "shift+tab");
    check(key_to_vt(VK_TAB, false, false, false, false).empty(), "plain tab via WM_CHAR");
    check(key_to_vt(VK_SPACE, false, true, false, false) == std::u16string(1, u'\0'), "ctrl+space NUL");
    check(key_to_vt(VK_F1, false, false, false, false) == u"\x1bOP", "F1");
    check(key_to_vt(VK_F5, false, false, false, false) == u"\x1b[15~", "F5");
    check(key_to_vt(VK_F10, false, false, false, false) == u"\x1b[21~", "F10 (mc quit)");

    // 3. SGR-1006-Maus-Encoding (1-basierte Koordinaten, Buttons, Motion, Modifier)
    check(mouse_sgr_seq(0, 0, 0, true, false, false, false, false) == "\x1b[<0;1;1M", "SGR left press");
    check(mouse_sgr_seq(0, 9, 4, false, false, false, false, false) == "\x1b[<0;10;5m", "SGR left release");
    check(mouse_sgr_seq(2, 3, 7, true, false, false, false, false) == "\x1b[<2;4;8M", "SGR right press");
    check(mouse_sgr_seq(0, 12, 2, true, true, false, false, false) == "\x1b[<32;13;3M", "SGR left drag (+32)");
    check(mouse_sgr_seq(64, 5, 6, true, false, false, false, false) == "\x1b[<64;6;7M", "SGR wheel up");
    check(mouse_sgr_seq(65, 5, 6, true, false, false, false, false) == "\x1b[<65;6;7M", "SGR wheel down");
    check(mouse_sgr_seq(0, 1, 1, true, false, true, true, true) == "\x1b[<28;2;2M", "SGR shift+alt+ctrl");
    check(mouse_x10_seq(0, 0, 0, true, false, false, false, false) == "\x1b[M !!", "X10 left press");
    check(mouse_x10_seq(0, 0, 0, false, false, false, false, false) == "\x1b[M#!!", "X10 release");

    // 4. Bracketed Paste
    check(wrap_bracketed_paste("abc", false) == "abc", "paste plain");
    check(wrap_bracketed_paste("abc", true) == "\x1b[200~abc\x1b[201~", "paste bracketed");

    // 5. IME UTF-16 -> UTF-8 (ASCII, Umlaute, Japanisch, Surrogate-Paar Emoji)
    check(utf16_to_utf8(u"abc") == "abc", "utf16->utf8 ascii");
    check(utf16_to_utf8(u"\u00E4\u00F6\u00FC\u00DF") == "\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F", "utf16->utf8 de");
    check(utf16_to_utf8(u"\u3053\u3093\u306B\u3061\u306F") == "\xE3\x81\x93\xE3\x82\x93\xE3\x81\xAB\xE3\x81\xA1\xE3\x81\xAF", "utf16->utf8 konnichiwa");
    check(utf16_to_utf8(u"\u65E5\u672C\u8A9E") == "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E", "utf16->utf8 nihongo");
    check(utf16_to_utf8(u"\U0001F680") == "\xF0\x9F\x9A\x80", "utf16->utf8 surrogate rocket");

    // 6. Vt-Mode-Parsing (DECCKM 1, Mouse 1000/1002/1003/1006, Focus 1004, Paste 2004)
    winterm::vt::Vt vt(80, 24, winterm::vt::Options{100});
    vt.feed("\x1b[?1h\x1b[?1002h\x1b[?1006h\x1b[?1004h\x1b[?2004h");
    check(vt.app_cursor(), "vt DECCKM on");
    check(vt.mouse_mode() == 1002, "vt mouse 1002 on");
    check(vt.mouse_sgr(), "vt mouse SGR 1006 on");
    check(vt.focus_reporting(), "vt focus 1004 on");
    check(vt.bracketed_paste(), "vt bracketed paste 2004 on");
    vt.feed("\x1b[?1l\x1b[?1002l\x1b[?1006l\x1b[?1004l\x1b[?2004l");
    check(!vt.app_cursor(), "vt DECCKM off");
    check(vt.mouse_mode() == 0, "vt mouse off");
    check(!vt.mouse_sgr(), "vt mouse SGR off");
    check(!vt.focus_reporting(), "vt focus off");
    check(!vt.bracketed_paste(), "vt bracketed paste off");

    // 7. CLI-Shell-Auswahl (us_008)
    check(winterm::parse_cli({"-cmd"}).shell_id == "cmd", "cli -cmd");
    check(winterm::parse_cli({"-gitbash"}).shell_id == "gitbash", "cli -gitbash");
    check(winterm::parse_cli({"--shell", "powershell"}).shell_id == "powershell", "cli --shell powershell");
    check(winterm::parse_cli({"--shell=cmd"}).shell_id == "cmd", "cli --shell=cmd");
    check(winterm::parse_cli({"-s", "gitbash"}).shell_id == "gitbash", "cli -s gitbash");
    check(winterm::parse_cli({}).shell_id.empty(), "cli empty");

    // 8. Backspace-Mapping (bug_005): Backspace=0x7F, Ctrl+Back=0x08, Alt+Back=ESC+0x7F
    check(key_to_vt(VK_BACK, false, false, false, false, false) == std::u16string(1, u'\x7f'), "Backspace -> DEL");
    check(key_to_vt(VK_BACK, false, true, false, false, false) == std::u16string(1, u'\x08'), "Ctrl+Backspace -> BS");
    check(key_to_vt(VK_BACK, false, false, true, false, false) == u"\x1b\x7f", "Alt+Backspace -> ESC DEL");

    if (g_failed == 0) {
        std::printf("test_input: PASS\n");
        return 0;
    }
    return 1;
}
