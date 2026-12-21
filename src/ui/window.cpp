// Fenster-Implementierung (siehe window.hpp).
#include "ui/window.hpp"

#include "logging/log.hpp"

#include <imm.h>
#include <string>
#include <vector>

namespace winterm::ui {
namespace {

// Einzige Fenster-Instanz (Terminals haben genau eines) — vom WndProc-Thunk
// über WM_NCCREATE/lpParam gesetzt.
Window* g_window = nullptr;

const wchar_t* kClass = L"winterm";
const wchar_t* kTitle = L"winterm";

} // namespace

bool Window::create(HINSTANCE instance, const WindowEvents& events,
                    int cols, int rows, int cell_w, int cell_h,
                    std::string* error) {
    ev_ = events;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = thunk;
    wc.hInstance = instance;
    wc.hIcon = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(101), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    wc.hCursor = LoadCursor(nullptr, IDC_IBEAM);
    wc.lpszClassName = kClass;
    if (!RegisterClassExW(&wc)) {
        // Zweiter Create-Versuch nach Crash wäre sonst "class already exists" —
        // Unregister ist hier ok (Prozess-Lokal).
        UnregisterClassW(kClass, instance);
        if (!RegisterClassExW(&wc)) {
            if (error) *error = "RegisterClassExW fehlgeschlagen";
            return false;
        }
    }

    // Gewünschte Client-Größe → inkl. Rahmen/Titlebar (DPI-bewusst).
    RECT r{0, 0, cols * cell_w, rows * cell_h};
    UINT sys_dpi = GetDpiForSystem();
    if (!sys_dpi) sys_dpi = 96;
    AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, sys_dpi);

    hwnd_ = CreateWindowExW(
        0, kClass, kTitle, WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
        nullptr, nullptr, instance, this);
    if (!hwnd_) {
        if (error) *error = "CreateWindowExW fehlgeschlagen";
        return false;
    }

    // Testrunde 1 (Log winterm-23188): Fenster wurde erzeugt, aber NIE gezeigt
    // — ohne ShowWindow bleibt es unsichtbar und die Message-Loop läuft ins
    // Leere. Jetzt sichtbar machen + in den Vordergrund.
    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
    SetForegroundWindow(hwnd_);

    log::info("fenster erstellt+sichtbar: client " + std::to_string(cols * cell_w) + "x" +
              std::to_string(rows * cell_h) + " px (" + std::to_string(cols) + "x" +
              std::to_string(rows) + " Zellen à " + std::to_string(cell_w) + "x" +
              std::to_string(cell_h) + " px)");
    const UINT dpi = GetDpiForWindow(hwnd_);
    if (dpi) log::info("fenster-dpi: " + std::to_string(dpi) + " (" +
                       std::to_string((dpi * 100) / 96) + "%)");
    return true;
}

int Window::run() {
    MSG m{};
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m); // erzeugt WM_CHAR aus WM_KEYDOWN
        DispatchMessageW(&m);
    }
    return (int)m.wParam;
}

void Window::request_close() {
    if (hwnd_) PostMessageW(hwnd_, WM_CLOSE, 0, 0);
}

void Window::set_title(const std::wstring& title) {
    {
        std::lock_guard<std::mutex> lock(title_mutex_);
        pending_title_ = title;
    }
    if (hwnd_) PostMessageW(hwnd_, WM_APP + 1, 0, 0);
}

void Window::resize_to(int cols, int rows, int cell_w, int cell_h) {
    if (!hwnd_) return;
    RECT r{0, 0, cols * cell_w, rows * cell_h};
    UINT dpi = GetDpiForWindow(hwnd_);
    if (!dpi) dpi = 96;
    AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
    const int ww = r.right - r.left, wh = r.bottom - r.top;

    RECT cur{};
    GetClientRect(hwnd_, &cur);
    log::info("fenster-resize (echte Zellmaße): client " +
              std::to_string(cur.right - cur.left) + "x" + std::to_string(cur.bottom - cur.top) +
              " → " + std::to_string(cols * cell_w) + "x" + std::to_string(rows * cell_h) +
              " px (" + std::to_string(cols) + "x" + std::to_string(rows) + " Zellen à " +
              std::to_string(cell_w) + "x" + std::to_string(cell_h) + " px)");
    SetWindowPos(hwnd_, nullptr, 0, 0, ww, wh, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

LRESULT Window::thunk(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        g_window = static_cast<Window*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(g_window));
    }
    Window* self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self) return self->on_message(hwnd, msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT Window::on_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    const auto mods = []() {
        struct M { bool ctrl, alt, shift; };
        return M{
            (GetKeyState(VK_CONTROL) & 0x8000) != 0,
            (GetKeyState(VK_MENU) & 0x8000) != 0,
            (GetKeyState(VK_SHIFT) & 0x8000) != 0,
        };
    };
    const auto is_altgr = []() {
        return ((GetKeyState(VK_RMENU) & 0x8000) != 0) &&
               ((GetKeyState(VK_LCONTROL) & 0x8000) != 0);
    };

    switch (msg) {
    case WM_SIZE:
        // kein DefWindowProc/WM_PAINT: der Flip-Swapchain präsentiert drüber.
        if (ev_.on_resize) ev_.on_resize((int)(SHORT)LOWORD(lp), (int)(SHORT)HIWORD(lp));
        return 0;

    case WM_CHAR: {
        const auto m = mods();
        // Shift+Tab wird als ESC[Z in WM_KEYDOWN behandelt; Ctrl+Shift+C/V als Copy/Paste.
        if (wp == 0x09 && m.shift && !m.ctrl && !m.alt) return 0;
        if ((wp == 0x03 || wp == 0x16) && m.ctrl && m.shift && !m.alt) return 0;
        // VK_BACK wird in key_to_vt gemappt (0x7F vs Ctrl+Back=0x08); Ctrl+H bleibt 0x08.
        if ((wp == 0x08 || wp == 0x7F) &&
            (((lp >> 16) & 0xFF) == MapVirtualKeyW(VK_BACK, MAPVK_VK_TO_VSC))) {
            return 0;
        }
        if (ev_.on_text && wp != 0) ev_.on_text((wchar_t)wp);
        return 0;
    }

    case WM_SYSCHAR: {
        if (wp == L' ') break; // Alt+Space → Windows-Systemmenü
        if (!is_altgr() && wp != 0 && ev_.on_sys_text) {
            ev_.on_sys_text((wchar_t)wp);
            return 0;
        }
        break;
    }

    case WM_KEYDOWN:
    case WM_KEYUP: {
        if (!ev_.on_key) break;
        const auto m = mods();
        ev_.on_key((UINT)wp, msg == WM_KEYUP, m.ctrl, m.alt, m.shift);
        return 0;
    }

    case WM_SYSKEYDOWN: {
        if (wp == VK_F4 || wp == VK_SPACE) break; // Alt+F4 / Alt+Space an Windows
        if (!is_altgr() && ev_.on_key) {
            const auto m = mods();
            ev_.on_key((UINT)wp, false, m.ctrl, m.alt, m.shift);
            // Nur abfangen, wenn es keine druckbare Taste für WM_SYSCHAR ist;
            // für Funktionstasten/Pfeile sofort 0 zurückgeben, sonst WM_SYSCHAR abwarten.
            if (wp == VK_UP || wp == VK_DOWN || wp == VK_LEFT || wp == VK_RIGHT ||
                wp == VK_HOME || wp == VK_END || wp == VK_INSERT || wp == VK_DELETE ||
                wp == VK_PRIOR || wp == VK_NEXT || (wp >= VK_F1 && wp <= VK_F12)) {
                return 0;
            }
        }
        break;
    }

    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        if (ev_.on_focus) ev_.on_focus(msg == WM_SETFOCUS);
        return 0;

    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        const int x = (int)(SHORT)LOWORD(lp);
        const int y = (int)(SHORT)HIWORD(lp);
        const ULONGLONG now = GetTickCount64();
        const int dx = x - last_click_x_;
        const int dy = y - last_click_y_;
        const int max_dx = GetSystemMetrics(SM_CXDOUBLECLK);
        const int max_dy = GetSystemMetrics(SM_CYDOUBLECLK);
        if (now - last_click_ms_ <= GetDoubleClickTime() &&
            dx * dx <= max_dx * max_dx && dy * dy <= max_dy * max_dy) {
            click_count_ = (click_count_ % 3) + 1;
        } else {
            click_count_ = 1;
        }
        last_click_ms_ = now;
        last_click_x_ = x;
        last_click_y_ = y;

        SetCapture(hwnd);
        if (ev_.on_lbutton_down) {
            const auto m = mods();
            ev_.on_lbutton_down(x, y, m.shift, m.ctrl, m.alt, click_count_);
        }
        return 0;
    }

    case WM_LBUTTONUP: {
        if (GetCapture() == hwnd) ReleaseCapture();
        if (ev_.on_lbutton_up) {
            const auto m = mods();
            ev_.on_lbutton_up((int)(SHORT)LOWORD(lp), (int)(SHORT)HIWORD(lp),
                              m.shift, m.ctrl, m.alt);
        }
        return 0;
    }

    case WM_MOUSEMOVE: {
        if (ev_.on_mouse_move) {
            const auto m = mods();
            const UINT btns = static_cast<UINT>(wp & (MK_LBUTTON | MK_MBUTTON | MK_RBUTTON));
            ev_.on_mouse_move((int)(SHORT)LOWORD(lp), (int)(SHORT)HIWORD(lp),
                              btns, m.shift, m.ctrl, m.alt);
        }
        return 0;
    }

    case WM_RBUTTONDOWN: {
        if (ev_.on_rbutton_down) {
            const auto m = mods();
            ev_.on_rbutton_down((int)(SHORT)LOWORD(lp), (int)(SHORT)HIWORD(lp),
                                m.shift, m.ctrl, m.alt);
        }
        return 0;
    }

    case WM_RBUTTONUP: {
        if (ev_.on_rbutton_up) {
            const auto m = mods();
            ev_.on_rbutton_up((int)(SHORT)LOWORD(lp), (int)(SHORT)HIWORD(lp),
                              m.shift, m.ctrl, m.alt);
        }
        return 0;
    }

    case WM_MBUTTONDOWN: {
        if (ev_.on_mbutton_down) {
            const auto m = mods();
            ev_.on_mbutton_down((int)(SHORT)LOWORD(lp), (int)(SHORT)HIWORD(lp),
                                m.shift, m.ctrl, m.alt);
        }
        return 0;
    }

    case WM_MBUTTONUP: {
        if (ev_.on_mbutton_up) {
            const auto m = mods();
            ev_.on_mbutton_up((int)(SHORT)LOWORD(lp), (int)(SHORT)HIWORD(lp),
                              m.shift, m.ctrl, m.alt);
        }
        return 0;
    }

    case WM_MOUSEWHEEL: {
        if (ev_.on_mouse_wheel) {
            POINT pt{(int)(SHORT)LOWORD(lp), (int)(SHORT)HIWORD(lp)};
            ScreenToClient(hwnd, &pt);
            const auto m = mods();
            ev_.on_mouse_wheel(pt.x, pt.y, GET_WHEEL_DELTA_WPARAM(wp),
                               m.shift, m.ctrl, m.alt);
        }
        return 0;
    }

    case WM_IME_STARTCOMPOSITION: {
        if (ev_.on_ime_cursor) {
            int cx = 0, cy = 0, ch = 20;
            ev_.on_ime_cursor(cx, cy, ch);
            HIMC himc = ImmGetContext(hwnd);
            if (himc) {
                COMPOSITIONFORM cf{};
                cf.dwStyle = CFS_POINT;
                cf.ptCurrentPos = {cx, cy};
                ImmSetCompositionWindow(himc, &cf);

                CANDIDATEFORM cdf{};
                cdf.dwIndex = 0;
                cdf.dwStyle = CFS_EXCLUDE;
                cdf.ptCurrentPos = {cx, cy + ch};
                cdf.rcArea = {cx, cy, cx + 1, cy + ch};
                ImmSetCandidateWindow(himc, &cdf);
                ImmReleaseContext(hwnd, himc);
            }
        }
        break;
    }

    case WM_IME_COMPOSITION: {
        if (ev_.on_ime_cursor) {
            int cx = 0, cy = 0, ch = 20;
            ev_.on_ime_cursor(cx, cy, ch);
            HIMC himc = ImmGetContext(hwnd);
            if (himc) {
                COMPOSITIONFORM cf{};
                cf.dwStyle = CFS_POINT;
                cf.ptCurrentPos = {cx, cy};
                ImmSetCompositionWindow(himc, &cf);

                CANDIDATEFORM cdf{};
                cdf.dwIndex = 0;
                cdf.dwStyle = CFS_EXCLUDE;
                cdf.ptCurrentPos = {cx, cy + ch};
                cdf.rcArea = {cx, cy, cx + 1, cy + ch};
                ImmSetCandidateWindow(himc, &cdf);
                ImmReleaseContext(hwnd, himc);
            }
        }
        if ((lp & GCS_RESULTSTR) != 0 && ev_.on_ime_commit) {
            HIMC himc = ImmGetContext(hwnd);
            if (himc) {
                LONG bytes = ImmGetCompositionStringW(himc, GCS_RESULTSTR, nullptr, 0);
                if (bytes > 0) {
                    std::vector<wchar_t> buf(static_cast<size_t>(bytes) / sizeof(wchar_t), L'\0');
                    ImmGetCompositionStringW(himc, GCS_RESULTSTR, buf.data(), (DWORD)bytes);
                    ev_.on_ime_commit(std::u16string_view(
                        reinterpret_cast<const char16_t*>(buf.data()), buf.size()));
                }
                ImmReleaseContext(hwnd, himc);
            }
            if ((lp & GCS_COMPSTR) == 0) return 0;
            lp &= ~static_cast<LPARAM>(GCS_RESULTSTR);
        }
        break;
    }

    case WM_APP + 1: {
        std::wstring title;
        {
            std::lock_guard<std::mutex> lock(title_mutex_);
            title = pending_title_;
        }
        SetWindowTextW(hwnd, title.c_str());
        return 0;
    }

    case WM_DPICHANGED: {
        const UINT new_dpi = HIWORD(wp);
        const RECT* suggested = reinterpret_cast<const RECT*>(lp);
        if (suggested) {
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                         suggested->right - suggested->left,
                         suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        if (ev_.on_dpi_changed && suggested) {
            ev_.on_dpi_changed(new_dpi, *suggested);
        }
        return 0;
    }

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        hwnd_ = nullptr;
        if (ev_.on_destroy) ev_.on_destroy();
        PostQuitMessage(0);
        return 0;

    case WM_ERASEBKGND:
        return 1; // kein Lösch-Flicker; D3D präsentiert über der Fläche
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace winterm::ui