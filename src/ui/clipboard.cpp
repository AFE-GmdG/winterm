// Zwischenablage-Implementierung (siehe clipboard.hpp).
#include "ui/clipboard.hpp"

#include <vector>

namespace winterm::ui {

bool copy_utf8(HWND hwnd, std::string_view utf8) {
    const int n = utf8.empty()
        ? 0
        : MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(), nullptr, 0);
    std::vector<wchar_t> wide(static_cast<size_t>(n) + 1, L'\0');
    if (n > 0) {
        MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(), wide.data(), n);
    }

    if (!OpenClipboard(hwnd)) return false;
    EmptyClipboard();

    const size_t bytes = wide.size() * sizeof(wchar_t);
    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hmem) {
        CloseClipboard();
        return false;
    }
    void* dst = GlobalLock(hmem);
    if (dst) {
        std::memcpy(dst, wide.data(), bytes);
        GlobalUnlock(hmem);
    }
    if (!SetClipboardData(CF_UNICODETEXT, hmem)) {
        GlobalFree(hmem);
        CloseClipboard();
        return false;
    }
    CloseClipboard();
    return true;
}

std::string paste_utf8(HWND hwnd) {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) return {};
    if (!OpenClipboard(hwnd)) return {};

    std::string out;
    HANDLE hdata = GetClipboardData(CF_UNICODETEXT);
    if (hdata) {
        const wchar_t* src = static_cast<const wchar_t*>(GlobalLock(hdata));
        if (src) {
            const int n = WideCharToMultiByte(CP_UTF8, 0, src, -1, nullptr, 0, nullptr, nullptr);
            if (n > 1) {
                std::string raw(static_cast<size_t>(n - 1), '\0');
                WideCharToMultiByte(CP_UTF8, 0, src, -1, raw.data(), n, nullptr, nullptr);
                out.reserve(raw.size());
                for (size_t i = 0; i < raw.size(); ++i) {
                    if (raw[i] == '\r' && i + 1 < raw.size() && raw[i + 1] == '\n') {
                        out += '\r';
                        ++i;
                    } else if (raw[i] == '\n') {
                        out += '\r';
                    } else {
                        out += raw[i];
                    }
                }
            }
            GlobalUnlock(hdata);
        }
    }
    CloseClipboard();
    return out;
}

} // namespace winterm::ui
