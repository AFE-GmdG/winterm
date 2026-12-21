// winterm — Einstiegspunkt.
//
// us_004 (Gate B): natives Fenster via wWinMain + D3D11-Swapchain, Grid
// via DirectWrite (Text/Zellmaß: render/text, Frame: render/grid_renderer).
// PTY/VT-Pipeline läuft unverändert weiter (us_002/003); der Konsolen-
// Renderer (vt/ansi) bleibt als Referenz stehen und fliegt erst in Task 005 raus.
#include "config/cli.hpp"
#include "config/config.hpp"
#include "logging/log.hpp"
#include "pty/pty.hpp"
#include "vt/vt.hpp"
#include "render/d3d11.hpp"
#include "render/grid_renderer.hpp"
#include "render/text.hpp"
#include "ui/clipboard.hpp"
#include "ui/window.hpp"
#include "ui/keys.hpp"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <future>
#include <mutex>
#include <string>
#include <thread>

namespace {

// Globaler Fehlerhandler (Wunsch aus Testrunde 1): unhandled exceptions
// landen mit Code+Adresse im Log, bevor der Default-Handler (WER) läuft.
LONG WINAPI unhandled_filter(EXCEPTION_POINTERS* ep) {
    char buf[160];
    std::snprintf(buf, sizeof(buf), "unhandled exception 0x%08lX at %p",
                  (unsigned long)ep->ExceptionRecord->ExceptionCode,
                  ep->ExceptionRecord->ExceptionAddress);
    winterm::log::error(buf);
    return EXCEPTION_CONTINUE_SEARCH; // Default-Verhalten (WER-Crash) bleibt
}

std::wstring to_wide(std::string_view s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

std::string to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string out((size_t)n, '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), out.data(), n, nullptr, nullptr);
    return out;
}

// Zellmaß-SCHÄTZUNG nur für die initiale Fenstergröße (vor D3D/DWrite). Ab
// Font-Init (Task 003) liefern echte DWRITE_FONT_METRICS + DPI-Skalierung die
// Maße; das Fenster wird dann per Window::resize_to angeglichen.
// Hausnummern: Advance ≈ 0.55 em (Mono), Zeilenhöhe ≈ 1.3 em.
struct CellSize { int w = 10, h = 20; };

CellSize estimate_cell(int font_size_pt) {
    const double em = font_size_pt * 96.0 / 72.0;
    CellSize c;
    c.w = std::max(4, (int)(em * 0.55 + 0.5));
    c.h = std::max(8, (int)(em * 1.30 + 0.5));
    return c;
}

} // namespace

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    winterm::log::init();
    SetUnhandledExceptionFilter(unhandled_filter);
    winterm::log::info("winterm " + std::to_string(WINTERM_VERSION_MAJOR) + "." +
                       std::to_string(WINTERM_VERSION_MINOR) + "." +
                       std::to_string(WINTERM_VERSION_PATCH) + " start (us_004)");
    // Diagnose Testrunde 8: mit welcher Kommandozeile started winterm?
    winterm::log::info("commandline: " + to_utf8(GetCommandLineW()));

    // --- DPI: per-monitor aware V2, VOR der Fenster-Erstellung ---
    if (SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
        winterm::log::info("dpi: PER_MONITOR_AWARE_V2 aktiv");
    else
        winterm::log::warn("dpi: SetProcessDpiAwarenessContext fehlgeschlagen — System-DPI-Fallback");

    // --- CLI-Parameter ---
    winterm::CliOptions cli;
    {
        int argc = 0;
        if (LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
            std::vector<std::string> cli_args;
            for (int i = 1; i < argc; ++i) cli_args.push_back(to_utf8(argv[i]));
            LocalFree(argv);
            cli = winterm::parse_cli(cli_args);
        }
    }

    // --- Config ---
    winterm::Config cfg;
    std::string config_error;
    cfg = winterm::Config::load(&config_error);
    const winterm::ShellEntry* shell = nullptr;
    if (!cli.shell_id.empty()) {
        shell = cfg.find_shell(cli.shell_id);
        if (shell) {
            winterm::log::info("cli shell: " + shell->id);
        } else {
            winterm::log::warn("cli shell '" + cli.shell_id +
                               "' nicht in config.yml gefunden — Fallback auf default_shell");
            shell = cfg.shell();
        }
    } else {
        shell = cfg.shell();
    }
    winterm::log::info("config: " + (cfg.source.empty() ? std::string("(Defaults)") : cfg.source) +
                       (config_error.empty() ? std::string() : " | fehler: " + config_error));
    if (shell)
        winterm::log::info("shell: " + shell->label + " -> " + shell->command + " (" +
                           std::to_string(shell->args.size()) + " args)");
    else
        winterm::log::error("keine Shell in Config gefunden");
    winterm::log::set_trace(cfg.log.trace);
    winterm::log::info(std::string("log.trace: ") + (cfg.log.trace ? "an" : "aus"));
    winterm::log::info("window: " + std::to_string(cfg.window.cols) + "x" +
                       std::to_string(cfg.window.rows) + " Zellen");
    if (!shell) {
        winterm::log::shutdown();
        return 1;
    }

    // --- Zellmaß schätzen (Task 003: echte DWRITE-Metrik) ---
    const CellSize cell = estimate_cell(cfg.font.size);
    winterm::log::info("zellmaß-schätzung: " + std::to_string(cell.w) + "x" +
                       std::to_string(cell.h) + " px @ font " +
                       std::to_string(cfg.font.size) + "pt");

    // --- Geteilter Zustand ---
    // Fenster-Thread schreibt px_w/px_h + dirty (release); der Render-Thread
    // liest nach dirty.exchange (acquire). Grid-Mutex wie in us_003.
    std::atomic<int> px_w{0}, px_h{0};
    std::atomic<int> cell_w_px{cell.w}, cell_h_px{cell.h};
    std::atomic<int> desired_font_pt{cfg.font.size};
    std::atomic<UINT> desired_dpi{0};
    std::atomic<bool> font_dirty{false};
    std::atomic<bool> dirty{false};
    std::atomic<bool> urgent_dirty{false};
    std::atomic<bool> alive{true};
    std::atomic<long long> pty_bytes{0};
    std::mutex vt_mutex;
    std::mutex wake_mutex;
    std::condition_variable wake_cv;
    const auto notify_render = [&](bool urgent) {
        {
            std::lock_guard<std::mutex> lk(wake_mutex);
            if (urgent) urgent_dirty.store(true, std::memory_order_release);
            dirty.store(true, std::memory_order_release);
        }
        wake_cv.notify_one();
    };
    winterm::render::Selection sel;
    int scroll_offset = 0; // Zeilen in den Scrollback (0 = aktueller unterer Rand)

    // --- Pty + Vt (Pipeline wie us_003, ohne Konsolen-Renderer) ---
    winterm::Pty pty;
    winterm::vt::Vt vt(cfg.window.cols, cfg.window.rows,
                   winterm::vt::Options{cfg.scrollback.lines},
                   [](std::string_view seq) { winterm::log::trace(seq); },
                   [](int, int) {});

    // DSR/CPR + DA beantworten (Testrunde 9): die Shell fragt unsere
    // Cursor-Position ab; ohne Antwort rendert PSReadLine den Caret falsch.
    vt.set_responder([&pty](std::string_view resp) { pty.write(resp); });

    // --- Fenster + Events ---
    winterm::ui::Window window;
    vt.set_title_callback([&window](std::string_view title_utf8) {
        window.set_title(title_utf8.empty() ? std::wstring(L"winterm") : to_wide(title_utf8));
    });
    winterm::ui::WindowEvents ev;

    // UI-Thread-Zustand für Links-Drag-Selektion (Einzelklick markiert nicht)
    // sowie Motion-Dedup bei SGR-1006-Maus-Reporting.
    bool mouse_down = false;
    int down_px_x = 0, down_px_y = 0;
    int down_col = 0, down_abs_row = 0;
    int last_app_col = -1, last_app_row = -1;

    const auto view_to_abs_row = [](const winterm::vt::Grid& g, int view_row, int off) {
        if (g.alt_active()) return view_row;
        const int clamped_off = std::clamp(off, 0, g.view_top());
        return g.view_top() - clamped_off + view_row;
    };

    const auto snap_to_bottom = [&]() {
        bool changed = false;
        {
            std::lock_guard<std::mutex> lock(vt_mutex);
            if (scroll_offset != 0) {
                scroll_offset = 0;
                changed = true;
            }
        }
        if (changed) notify_render(true);
    };

    const auto app_mouse_active = [&](bool shift) {
        if (shift) return false; // Shift erzwingt lokales Markieren/Copy/Paste/Scrollback
        std::lock_guard<std::mutex> lock(vt_mutex);
        return vt.mouse_mode() != 0;
    };

    const auto send_app_mouse = [&](int button, int col, int row, bool pressed,
                                    bool motion, bool shift, bool alt, bool ctrl) {
        bool sgr = false;
        {
            std::lock_guard<std::mutex> lock(vt_mutex);
            sgr = vt.mouse_sgr();
        }
        if (sgr) pty.write(winterm::ui::mouse_sgr_seq(button, col, row, pressed, motion, shift, alt, ctrl));
        else pty.write(winterm::ui::mouse_x10_seq(button, col, row, pressed, motion, shift, alt, ctrl));
    };

    const auto px_to_cell = [&](int mx, int my, int& out_col, int& out_row) {
        const int w = std::max(1, px_w.load(std::memory_order_acquire));
        const int h = std::max(1, px_h.load(std::memory_order_acquire));
        const int cw = std::max(1, cell_w_px.load(std::memory_order_acquire));
        const int ch = std::max(1, cell_h_px.load(std::memory_order_acquire));
        const int vis_cols = std::max(1, w / cw);
        const int vis_rows = std::max(1, h / ch);
        const int margin_x = (w - vis_cols * cw) / 2;
        const int margin_y = (h - vis_rows * ch) / 2;
        out_col = std::clamp((mx - margin_x) / cw, 0, vis_cols - 1);
        out_row = std::clamp((my - margin_y) / ch, 0, vis_rows - 1);
    };

    const auto cp_to_utf8 = [](uint32_t cp, std::string& out) {
        if (cp < 0x80) {
            out += (char)cp;
        } else if (cp < 0x800) {
            out += (char)(0xC0 | (cp >> 6));
            out += (char)(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += (char)(0xE0 | (cp >> 12));
            out += (char)(0x80 | ((cp >> 6) & 0x3F));
            out += (char)(0x80 | (cp & 0x3F));
        } else {
            out += (char)(0xF0 | (cp >> 18));
            out += (char)(0x80 | ((cp >> 12) & 0x3F));
            out += (char)(0x80 | ((cp >> 6) & 0x3F));
            out += (char)(0x80 | (cp & 0x3F));
        }
    };

    const auto extract_selection_utf8 = [&](const winterm::vt::Grid& g,
                                            const winterm::render::Selection& s) {
        if (!s.active) return std::string{};
        int r0 = s.start_row, c0 = s.start_col;
        int r1 = s.end_row, c1 = s.end_col;
        if (r0 > r1 || (r0 == r1 && c0 > c1)) {
            std::swap(r0, r1);
            std::swap(c0, c1);
        }
        const int max_abs_row = std::max(0, (g.alt_active() ? g.rows() : (g.view_top() + g.rows())) - 1);
        r0 = std::clamp(r0, 0, max_abs_row);
        r1 = std::clamp(r1, 0, max_abs_row);

        std::string out;
        for (int r = r0; r <= r1; ++r) {
            const int start_c = (r == r0) ? std::clamp(c0, 0, g.cols() - 1) : 0;
            const int end_c = (r == r1) ? std::clamp(c1, 0, g.cols() - 1) : (g.cols() - 1);
            std::string line;
            for (int c = start_c; c <= end_c; ++c) {
                const auto* cell_p = g.at_abs(r, c);
                if (!cell_p || cell_p->wide_cont) continue;
                if (cell_p->cp == 0) {
                    line += ' ';
                } else {
                    cp_to_utf8(cell_p->cp, line);
                    for (uint8_t k = 0; k < cell_p->extra_len && k < 6; ++k) {
                        cp_to_utf8(cell_p->extra[k], line);
                    }
                }
            }
            const size_t last = line.find_last_not_of(' ');
            if (last == std::string::npos) line.clear();
            else line.resize(last + 1);
            out += line;
            if (r < r1) out += "\r\n";
        }
        return out;
    };

    const auto do_copy = [&]() {
        std::string text_utf8;
        {
            std::lock_guard<std::mutex> lock(vt_mutex);
            if (!sel.active) return;
            text_utf8 = extract_selection_utf8(vt.grid(), sel);
            sel.active = false;
        }
        notify_render(true);
        if (!text_utf8.empty()) winterm::ui::copy_utf8(window.hwnd(), text_utf8);
    };

    const auto do_paste = [&]() {
        std::string text_utf8 = winterm::ui::paste_utf8(window.hwnd());
        if (text_utf8.empty()) return;
        bool bracketed = false;
        {
            std::lock_guard<std::mutex> lock(vt_mutex);
            bracketed = vt.bracketed_paste();
        }
        if (bracketed) {
            pty.write(winterm::ui::wrap_bracketed_paste(text_utf8, true));
        } else {
            pty.write(text_utf8);
        }
        snap_to_bottom();
    };

    ev.on_resize = [&](int w, int h) {
        // WM_SIZE feuert beim Erstellen und laufend beim Ziehen. Dedupe
        // gegen identische Folgen; Drag-Spam räumt Task 005 auf.
        static int last_w = -1, last_h = -1;
        if (w != last_w || h != last_h) {
            last_w = w;
            last_h = h;
            winterm::log::trace("wm_size → " + std::to_string(w) + "x" + std::to_string(h) + " px");
        }
        px_w.store(w, std::memory_order_release);
        px_h.store(h, std::memory_order_release);
        notify_render(true);
    };
    ev.on_destroy = [&] { winterm::log::info("fenster destroy (WM_DESTROY)"); };
    char16_t pending_high_surrogate = 0;
    ev.on_text = [&](wchar_t ch) {
        snap_to_bottom();
        const char16_t u = static_cast<char16_t>(ch);
        if (u >= 0xD800 && u <= 0xDBFF) {
            pending_high_surrogate = u;
            return;
        }
        if (pending_high_surrogate != 0) {
            if (u >= 0xDC00 && u <= 0xDFFF) {
                const char16_t pair[2] = {pending_high_surrogate, u};
                pending_high_surrogate = 0;
                pty.write(std::u16string_view(pair, 2));
                return;
            }
            pending_high_surrogate = 0;
        }
        pty.write(std::u16string_view(&u, 1));
    };
    ev.on_sys_text = [&](wchar_t ch) {
        snap_to_bottom();
        const char16_t pair[2] = {u'\x1b', static_cast<char16_t>(ch)};
        pty.write(std::u16string_view(pair, 2));
    };
    const auto apply_zoom = [&](int delta_pt, bool reset) {
        const int cur = desired_font_pt.load(std::memory_order_acquire);
        const int next = reset ? std::clamp(cfg.font.size, 6, 48)
                               : std::clamp(cur + delta_pt, 6, 48);
        if (next != cur) {
            desired_font_pt.store(next, std::memory_order_release);
            font_dirty.store(true, std::memory_order_release);
            notify_render(true);
            winterm::log::info("zoom: " + std::to_string(next) + "pt");
        }
    };

    ev.on_key = [&](UINT vk, bool key_up, bool ctrl, bool alt, bool shift) {
        if (!key_up && ctrl && !alt && !shift) {
            if (vk == VK_OEM_PLUS || vk == VK_ADD) { apply_zoom(+1, false); return; }
            if (vk == VK_OEM_MINUS || vk == VK_SUBTRACT) { apply_zoom(-1, false); return; }
            if (vk == VK_NUMPAD0) { apply_zoom(0, true); return; }
        }
        if (!key_up && shift && !ctrl && !alt) {
            if (vk == VK_PRIOR || vk == VK_NEXT || vk == VK_HOME || vk == VK_END) {
                std::lock_guard<std::mutex> lock(vt_mutex);
                if (!vt.grid().alt_active()) {
                    const int max_off = vt.grid().scrollback_used();
                    const int page = std::max(1, vt.grid().rows() - 1);
                    if (vk == VK_PRIOR) scroll_offset = std::min(max_off, scroll_offset + page);
                    else if (vk == VK_NEXT) scroll_offset = std::max(0, scroll_offset - page);
                    else if (vk == VK_HOME) scroll_offset = max_off;
                    else if (vk == VK_END) scroll_offset = 0;
                    notify_render(true);
                    return;
                }
            }
        }
        if (!key_up && ctrl && shift && !alt) {
            if (vk == 'C') { do_copy(); return; }
            if (vk == 'V') { do_paste(); return; }
        }
        bool app_cursor = false;
        {
            std::lock_guard<std::mutex> lock(vt_mutex);
            app_cursor = vt.app_cursor();
        }
        const std::u16string seq = winterm::ui::key_to_vt(vk, key_up, ctrl, alt, shift, app_cursor);
        if (!seq.empty()) {
            snap_to_bottom();
            pty.write(seq);
        }
    };
    ev.on_focus = [&](bool focused) {
        bool report = false;
        {
            std::lock_guard<std::mutex> lock(vt_mutex);
            report = vt.focus_reporting();
        }
        if (report) pty.write(focused ? std::string_view("\x1b[I") : std::string_view("\x1b[O"));
    };
    ev.on_lbutton_down = [&](int mx, int my, bool shift, bool ctrl, bool alt, int clicks) {
        int col = 0, row = 0;
        px_to_cell(mx, my, col, row);
        if (app_mouse_active(shift)) {
            last_app_col = col;
            last_app_row = row;
            send_app_mouse(0, col, row, true, false, shift, alt, ctrl);
            return;
        }
        if (clicks == 1) {
            mouse_down = true;
            down_px_x = mx;
            down_px_y = my;
            down_col = col;
            std::lock_guard<std::mutex> lock(vt_mutex);
            down_abs_row = view_to_abs_row(vt.grid(), row, scroll_offset);
            if (sel.active) {
                sel.active = false;
                notify_render(true);
            }
            return;
        }
        mouse_down = false;
        std::lock_guard<std::mutex> lock(vt_mutex);
        const auto& g = vt.grid();
        const int abs_r = view_to_abs_row(g, row, scroll_offset);
        if (clicks == 2) {
            // Wort markieren (Leerzeichen / NUL als Trenner).
            const auto is_word = [&](int c) {
                const auto* cell_p = g.at_view(row, c, scroll_offset);
                return cell_p && cell_p->cp != 0 && cell_p->cp != ' ';
            };
            int c0 = col, c1 = col;
            if (is_word(col)) {
                while (c0 > 0 && is_word(c0 - 1)) --c0;
                while (c1 + 1 < g.cols() && is_word(c1 + 1)) ++c1;
            }
            sel = {true, c0, abs_r, c1, abs_r};
        } else {
            // Dreifachklick: gesamte Zeile.
            sel = {true, 0, abs_r, g.cols() - 1, abs_r};
        }
        notify_render(true);
    };
    ev.on_mouse_move = [&](int mx, int my, UINT buttons, bool shift, bool ctrl, bool alt) {
        int col = 0, row = 0;
        px_to_cell(mx, my, col, row);
        if (app_mouse_active(shift)) {
            int mode = 0;
            {
                std::lock_guard<std::mutex> lock(vt_mutex);
                mode = vt.mouse_mode();
            }
            if ((mode == 1003 || (mode == 1002 && buttons != 0)) &&
                (col != last_app_col || row != last_app_row)) {
                last_app_col = col;
                last_app_row = row;
                int btn = 3; // kein Button gedrückt (1003)
                if (buttons & MK_LBUTTON) btn = 0;
                else if (buttons & MK_MBUTTON) btn = 1;
                else if (buttons & MK_RBUTTON) btn = 2;
                send_app_mouse(btn, col, row, true, true, shift, alt, ctrl);
            }
            return;
        }
        if (!mouse_down || !(buttons & MK_LBUTTON)) return;
        const int dx = mx - down_px_x;
        const int dy = my - down_px_y;
        std::lock_guard<std::mutex> lock(vt_mutex);
        const int abs_r = view_to_abs_row(vt.grid(), row, scroll_offset);
        if (!sel.active) {
            if (col == down_col && abs_r == down_abs_row && (dx * dx + dy * dy) < 16) return;
            sel.active = true;
            sel.start_col = down_col;
            sel.start_row = down_abs_row;
        }
        sel.end_col = col;
        sel.end_row = abs_r;
        notify_render(true);
    };
    ev.on_lbutton_up = [&](int mx, int my, bool shift, bool ctrl, bool alt) {
        mouse_down = false;
        if (app_mouse_active(shift)) {
            int col = 0, row = 0;
            px_to_cell(mx, my, col, row);
            send_app_mouse(0, col, row, false, false, shift, alt, ctrl);
        }
    };
    ev.on_rbutton_down = [&](int mx, int my, bool shift, bool ctrl, bool alt) {
        if (app_mouse_active(shift)) {
            int col = 0, row = 0;
            px_to_cell(mx, my, col, row);
            send_app_mouse(2, col, row, true, false, shift, alt, ctrl);
            return;
        }
        bool has_sel = false;
        {
            std::lock_guard<std::mutex> lock(vt_mutex);
            has_sel = sel.active;
        }
        if (has_sel) do_copy();
        else do_paste();
    };
    ev.on_rbutton_up = [&](int mx, int my, bool shift, bool ctrl, bool alt) {
        if (app_mouse_active(shift)) {
            int col = 0, row = 0;
            px_to_cell(mx, my, col, row);
            send_app_mouse(2, col, row, false, false, shift, alt, ctrl);
        }
    };
    ev.on_mbutton_down = [&](int mx, int my, bool shift, bool ctrl, bool alt) {
        if (app_mouse_active(shift)) {
            int col = 0, row = 0;
            px_to_cell(mx, my, col, row);
            send_app_mouse(1, col, row, true, false, shift, alt, ctrl);
        }
    };
    ev.on_mbutton_up = [&](int mx, int my, bool shift, bool ctrl, bool alt) {
        if (app_mouse_active(shift)) {
            int col = 0, row = 0;
            px_to_cell(mx, my, col, row);
            send_app_mouse(1, col, row, false, false, shift, alt, ctrl);
        }
    };
    ev.on_mouse_wheel = [&](int mx, int my, int delta, bool shift, bool ctrl, bool alt) {
        if (ctrl && !shift && !alt) {
            apply_zoom(delta > 0 ? +1 : -1, false);
            return;
        }
        int col = 0, row = 0;
        px_to_cell(mx, my, col, row);
        if (app_mouse_active(shift)) {
            const int btn = (delta > 0) ? 64 : 65;
            send_app_mouse(btn, col, row, true, false, shift, alt, ctrl);
            return;
        }
        const int lines = std::max(1, (std::abs(delta) * 3) / WHEEL_DELTA);
        std::lock_guard<std::mutex> lock(vt_mutex);
        if (vt.grid().alt_active()) return;
        const int max_off = vt.grid().scrollback_used();
        if (delta > 0) scroll_offset = std::min(max_off, scroll_offset + lines);
        else scroll_offset = std::max(0, scroll_offset - lines);
        if (mouse_down) {
            if (!sel.active) {
                sel.active = true;
                sel.start_col = down_col;
                sel.start_row = down_abs_row;
            }
            sel.end_col = col;
            sel.end_row = view_to_abs_row(vt.grid(), row, scroll_offset);
        }
        notify_render(true);
    };
    ev.on_ime_cursor = [&](int& out_x, int& out_y, int& out_h) {
        const int w = std::max(1, px_w.load(std::memory_order_acquire));
        const int h = std::max(1, px_h.load(std::memory_order_acquire));
        const int cw = std::max(1, cell_w_px.load(std::memory_order_acquire));
        const int ch = std::max(1, cell_h_px.load(std::memory_order_acquire));
        const int vis_cols = std::max(1, w / cw);
        const int vis_rows = std::max(1, h / ch);
        const int margin_x = (w - vis_cols * cw) / 2;
        const int margin_y = (h - vis_rows * ch) / 2;
        int cx = 0, cy = 0;
        {
            std::lock_guard<std::mutex> lock(vt_mutex);
            cx = std::clamp(vt.grid().cx(), 0, vis_cols - 1);
            cy = std::clamp(vt.grid().cy(), 0, vis_rows - 1);
        }
        out_x = margin_x + cx * cw;
        out_y = margin_y + cy * ch;
        out_h = ch;
    };
    ev.on_ime_commit = [&](std::u16string_view ime_text) {
        snap_to_bottom();
        pty.write(ime_text);
    };
    ev.on_dpi_changed = [&](UINT new_dpi, const RECT&) {
        winterm::log::info("wm_dpichanged: dpi=" + std::to_string(new_dpi) + " (" +
                           std::to_string((new_dpi * 100) / 96) + "%)");
        desired_dpi.store(new_dpi, std::memory_order_release);
        font_dirty.store(true, std::memory_order_release);
        notify_render(true);
    };

    std::string win_err;
    if (!window.create(instance, ev, cfg.window.cols, cfg.window.rows, cell.w, cell.h, &win_err)) {
        winterm::log::error("fenster: " + win_err);
        winterm::log::shutdown();
        return 1;
    }
    window.set_title(shell->label.empty() ? std::wstring(L"winterm")
                                          : to_wide("winterm — " + shell->label));
    UINT init_dpi = GetDpiForWindow(window.hwnd());
    if (!init_dpi) init_dpi = 96;
    desired_dpi.store(init_dpi, std::memory_order_release);

    // --- D3D11 + Swapchain (Task 002) ---
    RECT crect{};
    GetClientRect(window.hwnd(), &crect);
    const UINT client_w = (UINT)(crect.right - crect.left);
    const UINT client_h = (UINT)(crect.bottom - crect.top);
    // Testrunde 1: WM_SIZE feuerte beim Erstellen (vermeintlich) nicht ins
    // Log — px_w/px_h hier schon seeden, damit der erste Frame auch ohne
    // WM_SIZE korrekt präsentiert.
    px_w.store((int)client_w, std::memory_order_release);
    px_h.store((int)client_h, std::memory_order_release);
    winterm::render::D3d d3d;
    std::string d3d_err;
    if (!d3d.init(window.hwnd(), client_w, client_h, &d3d_err)) {
        winterm::log::error("d3d11: " + d3d_err);
        window.request_close();
        window.run(); // Loop laufen lassen, damit Destroy geloggt wird
        d3d.shutdown();
        winterm::log::shutdown();
        return 1;
    }
    notify_render(true); // erster Frame

    // --- DirectWrite: Font-Kette, Zellmaß, Glyphen-Atlas (Task 003) ---
    winterm::render::Text text;
    winterm::render::TextConfig tcfg;
    tcfg.family = cfg.font.family;
    tcfg.size_pt = cfg.font.size;
    tcfg.ligatures = cfg.font.ligatures;
    tcfg.dpi = init_dpi;
    std::string text_err;
    if (!text.init(d3d.device(), tcfg, &text_err)) {
        winterm::log::error("text: " + text_err);
        window.request_close();
        window.run(); // Loop laufen lassen, damit Destroy geloggt wird
        d3d.shutdown();
        winterm::log::shutdown();
        return 1;
    }
    // Kickoff-Anforderung (Testrunde 2): VRAM-Stand nach Font-Init erneut
    // loggen — "0 MB genutzt" war die Abfrage VOR aller Allokation.
    d3d.log_video_memory("nach font-init");
    // Fenster an ECHTE Zellmaße angleichen (Schätzung s. estimate_cell).
    cell_w_px.store(text.metrics().cell_w, std::memory_order_release);
    cell_h_px.store(text.metrics().cell_h, std::memory_order_release);
    window.resize_to(cfg.window.cols, cfg.window.rows,
                     text.metrics().cell_w, text.metrics().cell_h);

    // --- Grid→Screen-Renderer (Task 004) ---
    winterm::render::GridRenderer grid_renderer;
    std::string gr_err;
    if (!grid_renderer.init(d3d.device(), text, &gr_err)) {
        winterm::log::error("grid-renderer: " + gr_err);
        text.shutdown();
        window.request_close();
        window.run();
        d3d.shutdown();
        winterm::log::shutdown();
        return 1;
    }

    // --- Pty starten (Resize-Kette an WM_SIZE folgt in Task 005) ---
    winterm::Pty::Options opts;
    opts.command = to_wide(shell->command);
    for (const auto& a : shell->args) opts.args.push_back(to_wide(a));
    opts.size = COORD{(SHORT)cfg.window.cols, (SHORT)cfg.window.rows};
    winterm::log::info("pty start (" + std::to_string(opts.size.X) + "x" +
                       std::to_string(opts.size.Y) + ")");
    if (!pty.start(opts, [&](std::string_view utf8) {
            bool sync_ended = false;
            {
                std::lock_guard<std::mutex> lock(vt_mutex);
                const bool was_sync = vt.sync_output();
                vt.feed(utf8);
                sync_ended = was_sync && !vt.sync_output();
            }
            pty_bytes.fetch_add((long long)utf8.size(), std::memory_order_relaxed);
            notify_render(sync_ended);
        })) {
        winterm::log::error("ConPTY/Shell-Start fehlgeschlagen");
        grid_renderer.shutdown();
        text.shutdown();
        window.request_close();
        window.run();
        d3d.shutdown();
        winterm::log::shutdown();
        return 1;
    }

    // --- Render-Thread: event-basiert, Coalescing + Frame-Latency-Pacing (us_007) ---
    std::thread render([&] {
        long long frames = 0;
        int cur_cols = cfg.window.cols;
        int cur_rows = cfg.window.rows;
        ULONGLONG resize_hud_until = 0;
        bool last_phase = ((GetTickCount64() / 500) & 1) == 0;
        while (alive.load(std::memory_order_acquire)) {
            {
                std::unique_lock<std::mutex> lk(wake_mutex);
                const ULONGLONG now_ms = GetTickCount64();
                ULONGLONG rem_ms = 500 - (now_ms % 500);
                if (resize_hud_until > now_ms) {
                    rem_ms = std::min<ULONGLONG>(rem_ms, (resize_hud_until - now_ms) + 2);
                }
                wake_cv.wait_for(lk, std::chrono::milliseconds(rem_ms), [&] {
                    return !alive.load(std::memory_order_acquire) ||
                           dirty.load(std::memory_order_acquire);
                });
            }
            if (!alive.load(std::memory_order_acquire)) break;

            if (resize_hud_until != 0 && GetTickCount64() >= resize_hud_until) {
                resize_hud_until = 0;
                dirty.store(true, std::memory_order_release);
            }

            const bool phase = ((GetTickCount64() / 500) & 1) == 0;
            if (phase != last_phase) {
                last_phase = phase;
                bool cvis = false;
                {
                    std::lock_guard<std::mutex> lock(vt_mutex);
                    cvis = vt.cursor_visible();
                }
                if (cvis) dirty.store(true, std::memory_order_release);
            }

            if (!dirty.exchange(false, std::memory_order_acq_rel)) continue;

            // PTY-Burst-Coalescing (~2ms) + DECSET 2026 (max 100ms), sofern nicht urgent.
            if (!urgent_dirty.exchange(false, std::memory_order_acq_rel)) {
                {
                    std::unique_lock<std::mutex> lk(wake_mutex);
                    wake_cv.wait_for(lk, std::chrono::milliseconds(2), [&] {
                        return !alive.load(std::memory_order_acquire) ||
                               urgent_dirty.load(std::memory_order_acquire);
                    });
                }
                const auto sync_deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(100);
                while (alive.load(std::memory_order_acquire) &&
                       !urgent_dirty.load(std::memory_order_acquire)) {
                    bool syncing = false;
                    {
                        std::lock_guard<std::mutex> lock(vt_mutex);
                        syncing = vt.sync_output();
                    }
                    if (!syncing || std::chrono::steady_clock::now() >= sync_deadline) break;
                    std::unique_lock<std::mutex> lk(wake_mutex);
                    wake_cv.wait_for(lk, std::chrono::milliseconds(2), [&] {
                        return !alive.load(std::memory_order_acquire) ||
                               urgent_dirty.load(std::memory_order_acquire);
                    });
                }
                dirty.store(false, std::memory_order_release);
                urgent_dirty.store(false, std::memory_order_release);
            }

            if (!alive.load(std::memory_order_acquire)) break;

            // Monitor-Sync (MaxLatency=1) + Frame-Aufbau, OHNE vt_mutex während Present!
            d3d.wait_for_frame(100);

            if (font_dirty.exchange(false, std::memory_order_acq_rel)) {
                winterm::render::TextConfig ntcfg = tcfg;
                ntcfg.size_pt = desired_font_pt.load(std::memory_order_acquire);
                ntcfg.dpi = desired_dpi.load(std::memory_order_acquire);
                text.shutdown();
                std::string reload_err;
                if (!text.init(d3d.device(), ntcfg, &reload_err)) {
                    winterm::log::error("font-reload: " + reload_err);
                    text.init(d3d.device(), tcfg, nullptr);
                } else {
                    tcfg = ntcfg;
                }
                grid_renderer.invalidate_cache();
                cell_w_px.store(text.metrics().cell_w, std::memory_order_release);
                cell_h_px.store(text.metrics().cell_h, std::memory_order_release);
            }

            const int w = px_w.load(std::memory_order_acquire);
            const int h = px_h.load(std::memory_order_acquire);
            if (w <= 0 || h <= 0) continue;

            d3d.resize((UINT)w, (UINT)h);
            const int cw = text.metrics().cell_w;
            const int ch = text.metrics().cell_h;
            const int new_cols = std::max(1, w / cw);
            const int new_rows = std::max(1, h / ch);
            if (new_cols != cur_cols || new_rows != cur_rows) {
                {
                    std::lock_guard<std::mutex> lock(vt_mutex);
                    vt.resize(new_cols, new_rows);
                }
                pty.resize(COORD{(SHORT)new_cols, (SHORT)new_rows});
                const int mx = (w - new_cols * cw) / 2;
                const int my = (h - new_rows * ch) / 2;
                winterm::log::trace("resize: " + std::to_string(cur_cols) + "x" +
                                   std::to_string(cur_rows) + " → " +
                                   std::to_string(new_cols) + "x" +
                                   std::to_string(new_rows) + " Zellen (client " +
                                   std::to_string(w) + "x" + std::to_string(h) +
                                   " px, margin " + std::to_string(mx) + "x" +
                                   std::to_string(my) + " px)");
                cur_cols = new_cols;
                cur_rows = new_rows;
                if (frames > 0) resize_hud_until = GetTickCount64() + 900;
            }

            std::string hud;
            if (resize_hud_until != 0 && GetTickCount64() < resize_hud_until) {
                hud = std::to_string(cur_cols) + " x " + std::to_string(cur_rows);
            }

            bool built = false;
            {
                std::lock_guard<std::mutex> lock(vt_mutex);
                if (vt.grid().alt_active()) scroll_offset = 0;
                else scroll_offset = std::clamp(scroll_offset, 0, vt.grid().scrollback_used());
                built = grid_renderer.build_frame(d3d, vt.grid(), vt.cursor_visible(), &sel, scroll_offset, hud);
            }
            if (built) {
                grid_renderer.present_frame(d3d);
                if (++frames == 1)
                    winterm::log::info("erster grid-frame präsentiert (DirectWrite)");
            }
        }
        winterm::log::info("render-thread beendet (" + std::to_string(frames) + " frames)");
    });

    // --- Watcher: Shell-Ende → Fenster schließen ---
    std::promise<void> watcher_done;
    auto watcher_future = watcher_done.get_future();
    std::thread watcher([&] {
        winterm::log::info("warte auf shell-exit");
        pty.wait();
        winterm::log::info("shell beendet (" + std::to_string(pty_bytes.load()) + " bytes gelesen)");
        window.request_close();
        watcher_done.set_value();
    });

    // --- Message-Loop (Haupt-Thread) ---
    const int rc = window.run();
    winterm::log::info("message-loop beendet (rc=" + std::to_string(rc) + ")");

    // --- Shutdown-Reihenfolge (Task 005) ---
    {
        std::lock_guard<std::mutex> lk(wake_mutex);
        alive.store(false, std::memory_order_release);
    }
    wake_cv.notify_all();
    pty.stop(); // Notaus, falls die Shell noch läuft (X-Klick bei laufender Shell)
    if (watcher_future.wait_for(std::chrono::seconds(2)) == std::future_status::timeout) {
        winterm::log::warn("shell-watcher hängt (shell ignorett pty.stop?) — detach");
        watcher.detach();
    } else {
        watcher.join();
    }
    render.join();
    grid_renderer.shutdown();
    text.shutdown();
    d3d.shutdown();
    winterm::log::shutdown();
    return rc;
}