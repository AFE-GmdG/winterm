// Win32-Fenster für winterm (us_004, Task 001).
//
// Ersetzt das Konsolenfenster: wWinMain + Message-Loop laufen im Haupt-Thread,
// PTY/Render laufen in Worker-Threads. Input (WM_CHAR/Tasten) wird per Callback
// weitergereicht; WM_SIZE triggert Swapchain-Resize (Task 002) und ab Task 005
// die Zell-/Pty-Resize-Kette.
#pragma once

#include <windows.h>

#include <functional>
#include <mutex>
#include <string>
#include <string_view>

namespace winterm::ui {

struct WindowEvents {
    // Pixelgröße hat sich geändert (WM_SIZE, inkl. dem einen beim Erstellen).
    // Thread: Fenster-Thread.
    std::function<void(int px_w, int px_h)> on_resize;
    // Fenster wird geschlossen (WM_CLOSE → WM_DESTROY); Loop endet danach.
    std::function<void()> on_destroy;
    // Text-Input (WM_CHAR) — direkt an die Shell (Pty::write).
    std::function<void(wchar_t ch)> on_text;
    // Alt+<Zeichen> (WM_SYSCHAR, ohne AltGr) → ESC + Zeichen.
    std::function<void(wchar_t ch)> on_sys_text;
    // Sonder-Tasten (Pfeile, F-Keys, Insert, ...); keys.hpp mappt auf VT.
    // key_up=true bei WM_KEYUP (dann i. d. R. ignorieren).
    std::function<void(UINT vk, bool key_up, bool ctrl, bool alt, bool shift)> on_key;
    // Fokus-Wechsel (WM_SETFOCUS / WM_KILLFOCUS) → DECSET 1004.
    std::function<void(bool focused)> on_focus;
    // Maus-Events (Client-Pixel-Koordinaten, clicks = 1/2/3).
    std::function<void(int x, int y, bool shift, bool ctrl, bool alt, int clicks)> on_lbutton_down;
    std::function<void(int x, int y, bool shift, bool ctrl, bool alt)> on_lbutton_up;
    std::function<void(int x, int y, UINT buttons, bool shift, bool ctrl, bool alt)> on_mouse_move;
    std::function<void(int x, int y, bool shift, bool ctrl, bool alt)> on_rbutton_down;
    std::function<void(int x, int y, bool shift, bool ctrl, bool alt)> on_rbutton_up;
    std::function<void(int x, int y, bool shift, bool ctrl, bool alt)> on_mbutton_down;
    std::function<void(int x, int y, bool shift, bool ctrl, bool alt)> on_mbutton_up;
    std::function<void(int x, int y, int delta, bool shift, bool ctrl, bool alt)> on_mouse_wheel;
    // IME-Events (Japanisch Microsoft-IME / Emoji-Panel).
    std::function<void(int& out_x, int& out_y, int& out_h)> on_ime_cursor;
    std::function<void(std::u16string_view text)> on_ime_commit;
    // Monitor-DPI-Wechsel (WM_DPICHANGED).
    std::function<void(UINT dpi, const RECT& suggested)> on_dpi_changed;
};

class Window {
public:
    // Registriert die Fensterklasse und erzeugt das Fenster. Client-Fläche ≈
    // cols*cell_w × rows*cell_h Pixel (AdjustWindowRect für den Rahmen).
    // error: Diagnose-String bei Fehlschlag.
    bool create(HINSTANCE instance, const WindowEvents& events,
                int cols, int rows, int cell_w, int cell_h,
                std::string* error);

    // Blockierende Message-Loop bis WM_DESTROY/WM_QUIT.
    int run();

    // Client-Fläche auf cols×rows Zellen à cell_w×cell_h px umbiegen
    // (SetWindowPos; löst WM_SIZE aus). Nutzung: nach Font-Init (Task 003),
    // wenn die echten DWRITE-Zellmaße statt der Schätzung vorliegen.
    void resize_to(int cols, int rows, int cell_w, int cell_h);

    // Thread-sicher (PostMessage): schließt das Fenster, z. B. bei Shell-Ende.
    void request_close();

    // Thread-sicher (PostMessage): aktualisiert die Fenstertitel-Leiste.
    void set_title(const std::wstring& title);

    HWND hwnd() const { return hwnd_; }

private:
    LRESULT on_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT thunk(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    HWND hwnd_ = nullptr;
    WindowEvents ev_;
    std::mutex title_mutex_;
    std::wstring pending_title_;
    ULONGLONG last_click_ms_ = 0;
    int last_click_x_ = 0, last_click_y_ = 0;
    int click_count_ = 0;
};

} // namespace winterm::ui