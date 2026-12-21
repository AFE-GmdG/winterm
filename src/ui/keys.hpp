// Tastatur → VT-Sequenzen für das PTY (us_004, Brücke bis us_005).
//
// WM_CHAR deckt Druckzeichen, Enter, Tab, Backspace und Esc ab — die kommen
// direkt als Text durch (window.cpp → on_text). Hier bleiben nur die Tasten,
// die KEIN WM_CHAR erzeugen: Pfeile, Bild auf/ab, Entf, Einfg, F-Keys.
// us_005 verfeinert das (Modifier-Komplett, Maus, IME).
#pragma once

#include <windows.h>

#include <string>
#include <string_view>

namespace winterm::ui {

// WM_KEYDOWN/WM_KEYUP → VT-Sequenz als UTF-16 (leer = ignorieren/Key-Up).
// Modifikatoren werden als xterm-Codes angehängt (1 + shift + 2*alt + 4*ctrl).
std::u16string key_to_vt(UINT vk, bool key_up, bool ctrl, bool alt, bool shift,
                         bool app_cursor = false);

// SGR-1006-Maus-Sequenz: ESC[<btn;col;rowM (press/motion/wheel) bzw. ...m (release).
// button: 0=Links, 1=Mitte, 2=Rechts, 64=WheelUp, 65=WheelDown; col_0/row_0 0-basiert.
std::string mouse_sgr_seq(int button, int col_0, int row_0, bool pressed,
                          bool motion, bool shift, bool alt, bool ctrl);

// Klassisches X10/xterm-Maus-Encoding (6 Bytes: ESC[M <cb+32> <cx+33> <cy+33>)
// für Apps wie mc, die DECSET 1000 ohne 1006 aktivieren.
std::string mouse_x10_seq(int button, int col_0, int row_0, bool pressed,
                          bool motion, bool shift, bool alt, bool ctrl);

// Klammert Paste-Text in ESC[200~ ... ESC[201~ wenn Bracketed Paste aktiv ist.
std::string wrap_bracketed_paste(std::string_view text, bool enabled);

// Reine C++-UTF-16->UTF-8-Konvertierung (inkl. Surrogate-Paaren für IME/Emoji).
std::string utf16_to_utf8(std::u16string_view u16);

} // namespace winterm::ui