// Tastatur → VT-Sequenzen (siehe keys.hpp).
#include "ui/keys.hpp"

#include <string>

namespace winterm::ui {
namespace {

// xterm-Modifikatorcode: 1 + shift + 2*alt + 4*ctrl (0 = ohne Modifikator).
UINT mod_code(bool ctrl, bool alt, bool shift) {
    const UINT bits = (shift ? 1u : 0u) | (alt ? 2u : 0u) | (ctrl ? 4u : 0u);
    return bits ? (1u + bits) : 0u;
}

// Achtung: u"" ist char16_t[], to_wstring() aber wchar_t[] — auf mingw
// verschiedene Typen. Zahlen daher zeichenweise anhängen.
void append_num(std::u16string& s, UINT v) {
    for (const char c : std::to_string(v)) s += (char16_t)c;
}

// "ESC[1;<m><tail>" bzw. ohne Modifikator "ESC[<tail>".
std::u16string csi_mod(UINT m, std::u16string_view tail) {
    std::u16string s = u"\x1b[";
    if (m > 0) {
        s += u"1;";
        append_num(s, m);
    }
    s += tail;
    return s;
}

std::u16string tilde_mod(UINT m, UINT code) {
    std::u16string s = u"\x1b[";
    append_num(s, code);
    if (m > 0) {
        s += u";";
        append_num(s, m);
    }
    s += u"~";
    return s;
}

} // namespace

std::u16string key_to_vt(UINT vk, bool key_up, bool ctrl, bool alt, bool shift,
                         bool app_cursor) {
    if (key_up) return {};
    const UINT m = mod_code(ctrl, alt, shift);

    switch (vk) {
    // Pfeile (normal: ESC[A-D, DECCKM ohne Modifikator: ESC O A-D).
    case VK_UP:    return (m == 0 && app_cursor) ? std::u16string(u"\x1bOA") : csi_mod(m, u"A");
    case VK_DOWN:  return (m == 0 && app_cursor) ? std::u16string(u"\x1bOB") : csi_mod(m, u"B");
    case VK_RIGHT: return (m == 0 && app_cursor) ? std::u16string(u"\x1bOC") : csi_mod(m, u"C");
    case VK_LEFT:  return (m == 0 && app_cursor) ? std::u16string(u"\x1bOD") : csi_mod(m, u"D");
    // Shift+Tab (Backtab) + Ctrl+Space (NUL).
    case VK_TAB:
        if (shift && !ctrl && !alt) return u"\x1b[Z";
        return {};
    case VK_SPACE:
        if (ctrl && !alt) return std::u16string(1, u'\0');
        return {};
    case VK_BACK:
        if (ctrl && !alt) return std::u16string(1, u'\x08');
        if (alt && !ctrl) return u"\x1b\x7f";
        if (!ctrl && !alt) return std::u16string(1, u'\x7f');
        return {};
    // Home/End.
    case VK_HOME: return csi_mod(m, u"H");
    case VK_END: return csi_mod(m, u"F");
    // Einfg/Entf/Bild auf-ab.
    case VK_INSERT: return tilde_mod(m, 2);
    case VK_DELETE: return tilde_mod(m, 3);
    case VK_PRIOR: return tilde_mod(m, 5); // Bild hoch
    case VK_NEXT: return tilde_mod(m, 6);  // Bild runter
    // F1–F4: ESC O P..S (mit Modifikator: ESC[1;<m>P). F5+: ESC[n~.
    case VK_F1: return m ? csi_mod(m, u"P") : std::u16string(u"\x1bOP");
    case VK_F2: return m ? csi_mod(m, u"Q") : std::u16string(u"\x1bOQ");
    case VK_F3: return m ? csi_mod(m, u"R") : std::u16string(u"\x1bOR");
    case VK_F4: return m ? csi_mod(m, u"S") : std::u16string(u"\x1bOS");
    case VK_F5: return tilde_mod(m, 15);
    case VK_F6: return tilde_mod(m, 17);
    case VK_F7: return tilde_mod(m, 18);
    case VK_F8: return tilde_mod(m, 19);
    case VK_F9: return tilde_mod(m, 20);
    case VK_F10: return tilde_mod(m, 21);
    case VK_F11: return tilde_mod(m, 23);
    case VK_F12: return tilde_mod(m, 24);
    }
    return {}; // Rest (Tab/Enter/Backspace/Esc/Druckzeichen) läuft über WM_CHAR
}

std::string mouse_sgr_seq(int button, int col_0, int row_0, bool pressed,
                          bool motion, bool shift, bool alt, bool ctrl) {
    int btn = button;
    if (motion) btn |= 32;
    if (shift) btn |= 4;
    if (alt) btn |= 8;
    if (ctrl) btn |= 16;
    const int c1 = (col_0 < 0 ? 0 : col_0) + 1;
    const int r1 = (row_0 < 0 ? 0 : row_0) + 1;
    std::string out = "\x1b[<";
    out += std::to_string(btn);
    out += ';';
    out += std::to_string(c1);
    out += ';';
    out += std::to_string(r1);
    out += (pressed ? 'M' : 'm');
    return out;
}

std::string mouse_x10_seq(int button, int col_0, int row_0, bool pressed,
                          bool motion, bool shift, bool alt, bool ctrl) {
    int cb = pressed ? button : 3; // Release ist im X10-Protokoll immer 3
    if (motion) cb |= 32;
    if (shift) cb |= 4;
    if (alt) cb |= 8;
    if (ctrl) cb |= 16;
    const int c = col_0 < 0 ? 0 : (col_0 > 94 ? 94 : col_0);
    const int r = row_0 < 0 ? 0 : (row_0 > 94 ? 94 : row_0);
    std::string out = "\x1b[M";
    out += static_cast<char>(32 + cb);
    out += static_cast<char>(33 + c);
    out += static_cast<char>(33 + r);
    return out;
}

std::string wrap_bracketed_paste(std::string_view text, bool enabled) {
    if (!enabled) return std::string(text);
    std::string out;
    out.reserve(text.size() + 12);
    out += "\x1b[200~";
    out += text;
    out += "\x1b[201~";
    return out;
}

std::string utf16_to_utf8(std::u16string_view u16) {
    std::string out;
    out.reserve(u16.size());
    for (size_t i = 0; i < u16.size(); ++i) {
        uint32_t cp = u16[i];
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < u16.size()) {
            const uint32_t lo = u16[i + 1];
            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                cp = 0x10000u + (((cp - 0xD800u) << 10) | (lo - 0xDC00u));
                ++i;
            }
        }
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }
    return out;
}

} // namespace winterm::ui