// VT/ANSI-Parser: State-Machine über den (UTF-8-)Ausgabestrom der Shell.
// Schreibt in ein Zell-Grid (Task 002) — Rendering kommt in us_004.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace winterm::vt {

// Zellen-Attribute (us_003: nur das, was der Parser setzen kann).
struct Attr {
    uint32_t fg = 7;  // Index 0..255 oder 0x1000000 | 0xRRGGBB (Truecolor, us_004)
    uint32_t bg = 0;
    bool bold = false;
    bool dim = false;
    bool italic = false;
    bool underline = false;
    bool blink = false;
    bool inverse = false;
    bool operator==(const Attr& o) const = default;
};

struct Cell {
    uint32_t cp = ' ';     // Basis-Codepoint (0 = leer)
    Attr attr;
    bool wide = false;       // Wide-Char (2-spaltig)
    bool wide_cont = false;  // rechte Fortsetzungszelle eines Wide-Chars
    uint8_t extra_len = 0;   // Zusatz-Codepoints im Graphem-Cluster (0..6)
    uint32_t extra[6] = {};  // Combining, VS15/16, Skin-Tone, ZWJ-Folge
};

// Grid mit View + Scrollback (Zeilen hängen an einer Linearen Puffer-Liste;
// Scrollback = Zeilen vor view_top).
class Grid {
public:
    void resize(int cols, int rows, int scrollback);

    // View-Zugriff.
    int cols() const { return cols_; }
    int rows() const { return rows_; }
    int view_top() const { return view_top_; }   // Index der sichtbaren Zeile 0
    int line(int v) const { return view_top_ + v; }
    Cell* at(int row, int col);
    const Cell* at(int row, int col) const;
    const Cell* at_abs(int row, int col) const;
    // View-Zugriff mit Scrollback-Offset (0 = aktueller unterer Rand).
    const Cell* at_view(int row, int col, int scroll_offset) const;
    Cell* row_ptr(int row);

    void put(uint32_t cp, bool wide);
    void newline();
    void scroll_up(int n); // Region [top,bottom) → oben raus
    void scroll_down(int n);
    void erase_line(int mode);   // 0=von Cursor an, 1=bis Cursor, 2=ganz
    void erase_display(int mode);
    void clear();

    // Cursor-State.
    void set_cursor(int x, int y) { cx_ = x; cy_ = y; }
    int cx() const { return cx_; }
    int cy() const { return cy_; }
    void set_fg(uint32_t c) { attr_.fg = c; }
    void set_bg(uint32_t c) { attr_.bg = c; }
    void move_rel(int dx, int dy);
    void clamp_cursor();

    // Saved cursor (DECSC/DECRC).
    struct SavedCursor { int x = 0, y = 0; Attr attr; bool valid = false; };
    void save_cursor() { saved_ = {cx_, cy_, attr_, true}; }
    void restore_cursor();

    // Scroll-Region (DECSTBM).
    void set_region(int top, int bottom);

    Attr attr() const { return attr_; }
    void set_attr(const Attr& a) { attr_ = a; }
    Cell blank_cell() const;
    void apply_sgr(int code); // einzelner SGR-Parameter (0..49-Bereich, 38/48er)

    // Alt-Screen (DECALTSCR/DECALTN): separater Grid-Inhalt.
    bool alt_active() const { return alt_active_; }
    void alt_activate();
    void alt_deactivate();

    // Dirty-Row-Tracking (us_007): markiert geänderte sichtbare Zeilen.
    void mark_row_dirty(int view_row);
    void mark_all_dirty();
    bool is_row_dirty(int view_row) const;
    bool all_dirty() const { return all_dirty_; }
    void clear_dirty();

    int scrollback() const { return scrollback_; }
    int region_top() const { return region_top_; }
    int region_bottom() const { return region_bottom_; }
    const Attr* cell_attr(int row, int col) const {
        const Cell* c = at(row, col);
        return c ? &c->attr : nullptr;
    }

    // Für Tests: Copy der sichtbaren Region als Strings.
    std::string_view line_text(int row) const;
    // Absolute Buffer-Zeile (0 = älteste Scrollback-Zeile).
    std::string_view line_text_abs(int row) const;
    int scrollback_used() const { return view_top_; }

private:
    Cell* at_abs(int row, int col);
    int cols_ = 80, rows_ = 24, scrollback_ = 0;
    std::vector<Cell> lines_;  // (rows_ + scrollback_) * cols_ Zellen
    int ring_head_ = 0;        // O(1) Ring-Buffer-Startzeile in lines_
    int view_top_ = 0;         // Index der sichtbaren Zeile 0 relativ zu ring_head_
    int cx_ = 0, cy_ = 0;      // Cursor (view-relativ)
    int region_top_ = 0, region_bottom_ = 23;
    Attr attr_;
    SavedCursor saved_;
    std::vector<uint8_t> dirty_rows_;
    bool all_dirty_ = true;

    // Alt-Screen
    bool alt_active_ = false;
    std::vector<Cell> alt_lines_;
    int alt_ring_head_ = 0;
    int alt_cx_ = 0, alt_cy_ = 0;
    int alt_view_top_ = 0;
    Attr alt_attr_;
};

// Konfiguration aus config.yml (scrollback_lines).
struct Options {
    int scrollback_lines = 1000;
};

class Vt {
public:
    // on_sequence: Trace-Hook (Name der geparsten Sequenz, z. B. "CSI[2J").
    // on_resize:  Shell meldet neue Größe (cols, rows) — Grid wächst mit.
    Vt(int cols, int rows, const Options& opts,
       std::function<void(std::string_view)> on_sequence = {},
       std::function<void(int, int)> on_resize = {});

    void feed(std::string_view bytes); // UTF-8 (nach Decoder)
    void resize(int cols, int rows);

    Grid& grid() { return grid_; }
    const Grid& grid() const { return grid_; }

    // DECCTCEM-Zustand (Cursor sichtbar?) — Rendering fragt es ab (Task 004).
    bool cursor_visible() const { return cursor_visible_; }
    bool app_cursor() const { return app_cursor_; }
    bool focus_reporting() const { return focus_reporting_; }
    bool bracketed_paste() const { return bracketed_paste_; }
    int mouse_mode() const { return mouse_mode_; }
    bool mouse_sgr() const { return mouse_sgr_; }
    bool sync_output() const { return sync_output_; }

    // Antwort-Kanal an die Shell (DSR/CPR `ESC[6n`, DA `ESC[c`): die Bytes
    // gehen direkt in den Pty-Input. PSReadLine/vim fragen die Cursor-Position
    // ab — ohne Antwort tracken sie den Caret falsch (Testrunde 8/9-Befund).
    void set_responder(std::function<void(std::string_view)> fn) { on_respond_ = std::move(fn); }

    // Fenstertitel-Callback (OSC 0 / OSC 2).
    void set_title_callback(std::function<void(std::string_view)> fn) { on_title_ = std::move(fn); }

private:
    enum class State { Ground, Escape, Csi, Osc, OscEsc, Dcs };

    void csi_dispatch();
    void osc_dispatch();
    void dcs_dispatch();
    void escape_dispatch(uint8_t b);
    void put_codepoint(uint32_t cp);
    void reset_cluster() { last_cx_ = last_cy_ = -1; last_was_zwj_ = false; ri_count_ = 0; }

    Grid grid_;
    State state_ = State::Ground;
    std::string params_;               // CSI-Parameter (Ziffern/;/:)
    std::string inter_;                // CSI-Intermediates (<=>?)
    std::string osc_data_;             // OSC-Nutzdaten
    std::string dcs_data_;
    int pending_sgr_ = -1;             // 38/48/5 erwartet Farbangaben
    std::vector<int> pending_parts_;   // Sammelteiler für 38;2;r;g;b
    std::function<void(std::string_view)> on_sequence_;
    std::function<void(int, int)> on_resize_;
    std::function<void(std::string_view)> on_respond_;
    std::function<void(std::string_view)> on_title_;
    int respond_logged_ = 0; // Rate-Limit für Antwort-Log

    // DECSET/DECRST-Flags
    bool cursor_visible_ = true;
    bool app_cursor_ = false;          // DECCKM (Application Cursor Keys)
    bool focus_reporting_ = false;     // DECSET 1004
    bool bracketed_paste_ = false;     // DECSET 2004
    int mouse_mode_ = 0;               // 0 / 1000 / 1002 / 1003
    bool mouse_sgr_ = false;           // DECSET 1006
    bool sync_output_ = false;         // DECSET 2026 (Synchronized Output)
    bool wraparound_ = true;
    bool origin_mode_ = false;
    bool pending_wrap_ = false;        // VT100 Deferred Wrap am rechten Rand
    int last_cx_ = -1, last_cy_ = -1;  // letzte geschriebene Basiszelle für Cluster
    bool last_was_zwj_ = false;
    int ri_count_ = 0;
    uint32_t last_graphic_cp_ = 0;     // letztes druckbares Zeichen für CSI b (REP)
    std::string pending_utf8_;         // unvollständige UTF-8-Folge über feed()-Aufrufen
    int pending_utf8_len_ = 0;         // erwartete Länge der laufenden Folge
};

} // namespace winterm::vt