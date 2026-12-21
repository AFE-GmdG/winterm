// Windows-Zwischenablage (CF_UNICODETEXT <-> UTF-8) für winterm (us_005).
#pragma once

#include <windows.h>

#include <string>
#include <string_view>

namespace winterm::ui {

// Kopiert UTF-8-Text als CF_UNICODETEXT in die Zwischenablage.
bool copy_utf8(HWND hwnd, std::string_view utf8);

// Liest CF_UNICODETEXT aus der Zwischenablage, normalisiert \r\n / \n -> \r
// und liefert UTF-8 (leer bei leerer/nicht-textueller Zwischenablage).
std::string paste_utf8(HWND hwnd);

} // namespace winterm::ui
