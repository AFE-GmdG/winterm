// VT/ANSI-Parser-Implementierung (siehe vt.hpp).
#include "vt/vt.hpp"
#include "unicode/unicode.hpp"

#include <algorithm>
#include <cstring>
#include <unordered_map>

namespace winterm::vt {
namespace {

int clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Farbiges Schema (konsistent über Parser + Renderer):
//   0..15   → Palette-Index (Renderer: 30+n/40+n bzw. DirectWrite-Palette)
//   16..255 → 256-Farbrandex (Renderer: 38;5;n)
//   0x1000000 | 0xRRGGBB → Truecolor
// Default: fg=7 (Weiß-Index), bg=0 (Schwarz-Index).
uint32_t color_index(int n) {
    if (n < 256) return (uint32_t)n;
    return 0x1000000u | 0xAAAAAAu; // jenseits: Hellgrau (sollte nicht vorkommen)
}

} // namespace

// ---------------------------------------------------------------- Grid

void Grid::resize(int cols, int rows, int scrollback) {
    cols = std::max(1, cols);
    rows = std::max(1, rows);
    scrollback = std::max(0, scrollback);
    if (cols == cols_ && rows == rows_ && scrollback == scrollback_ &&
        lines_.size() == (size_t)(rows + scrollback) * cols)
        return;

    std::vector<Cell> new_lines((size_t)(rows + scrollback) * cols, Cell{});
    const size_t old_cols = cols_;
    // Inhalt der sichtbaren Zeilen + Scrollback mitnehmen (logische Reihenfolge über row_ptr).
    const size_t old_total = lines_.size();
    const size_t new_rows_total = (size_t)(rows + scrollback);
    const size_t old_rows_total = old_cols ? (old_total / old_cols) : 0;
    const size_t copy_rows = std::min(old_rows_total, new_rows_total);
    for (size_t row = 0; row < copy_rows; ++row) {
        const Cell* src = row_ptr((int)row);
        const size_t n = std::min((size_t)old_cols, (size_t)cols);
        if (src) std::copy(src, src + n, new_lines.begin() + row * cols);
    }
    // Cursor/Region neu einschränken.
    view_top_ = clamp(view_top_, 0, scrollback);
    cx_ = clamp(cx_, 0, cols - 1);
    cy_ = clamp(cy_, 0, rows - 1);
    if (region_top_ == 0 && region_bottom_ == rows_ - 1) {
        region_bottom_ = rows - 1;
    } else {
        region_top_ = clamp(region_top_, 0, rows - 1);
        region_bottom_ = clamp(std::max(region_bottom_, region_top_), 0, rows - 1);
    }
    // Alt-Screen-Buffer mirrornt das Layout von lines_ (Swap-safe).
    std::vector<Cell> new_alt(new_lines.size(), Cell{});
    if (alt_active_ && old_cols > 0) {
        const size_t old_alt_rows = alt_lines_.size() / old_cols;
        const size_t copy_alt = std::min(old_alt_rows, new_rows_total);
        for (size_t row = 0; row < copy_alt; ++row) {
            const size_t phys = (old_alt_rows > 0) ? ((alt_ring_head_ + row) % old_alt_rows) : row;
            const size_t n = std::min((size_t)old_cols, (size_t)cols);
            std::copy(alt_lines_.begin() + phys * old_cols,
                      alt_lines_.begin() + phys * old_cols + n,
                      new_alt.begin() + row * cols);
        }
    }
    alt_lines_.swap(new_alt);
    alt_ring_head_ = 0;
    alt_cx_ = clamp(alt_cx_, 0, cols - 1);
    alt_cy_ = clamp(alt_cy_, 0, rows - 1);

    cols_ = cols; rows_ = rows; scrollback_ = scrollback;
    lines_ = std::move(new_lines);
    ring_head_ = 0;
    dirty_rows_.assign((size_t)rows_, 1);
    all_dirty_ = true;
}

Cell* Grid::at(int row, int col) {
    if (row < 0 || row >= rows() || col < 0 || col >= cols_) return nullptr;
    return row_ptr(line(row)) + col;
}
const Cell* Grid::at(int row, int col) const {
    if (row < 0 || row >= rows() || col < 0 || col >= cols_) return nullptr;
    return const_cast<Grid*>(this)->row_ptr(line(row)) + col;
}
const Cell* Grid::at_view(int row, int col, int scroll_offset) const {
    if (alt_active_) return at(row, col);
    if (row < 0 || row >= rows_ || col < 0 || col >= cols_) return nullptr;
    const int off = clamp(scroll_offset, 0, view_top_);
    const int abs_row = view_top_ - off + row;
    const Cell* rp = const_cast<Grid*>(this)->row_ptr(abs_row);
    return rp ? rp + col : nullptr;
}
Cell* Grid::row_ptr(int row) {
    if (cols_ <= 0) return nullptr;
    const int total = (int)(lines_.size() / (size_t)cols_);
    if (row < 0 || row >= total) return nullptr;
    const int phys = (ring_head_ + row) % total;
    return lines_.data() + (size_t)phys * cols_;
}

Cell* Grid::at_abs(int row, int col) {
    Cell* rp = row_ptr(row);
    if (!rp || col < 0 || col >= cols_) return nullptr;
    return rp + col;
}
const Cell* Grid::at_abs(int row, int col) const {
    return const_cast<Grid*>(this)->at_abs(row, col);
}

void Grid::put(uint32_t cp, bool wide) {
    if (cx_ >= cols_) return; // Wrapover wird vom Caller (Vt) gehandhabt
    Cell* c = at(cy_, cx_);
    if (!c) return;
    c->cp = cp;
    c->attr = attr_;
    c->wide = wide;
    mark_row_dirty(cy_);
}

void Grid::newline() {
    cy_++;
    if (cy_ > region_bottom_) {
        scroll_up(1);
        cy_ = region_bottom_;
    }
}

void Grid::scroll_up(int n) {
    const bool full_screen = (region_top_ == 0 && region_bottom_ == rows_ - 1);
    const int total = cols_ > 0 ? (int)(lines_.size() / (size_t)cols_) : 0;
    for (int i = 0; i < n; ++i) {
        if (full_screen) {
            if (view_top_ < scrollback_) {
                view_top_++;
            } else if (total > 0) {
                ring_head_ = (ring_head_ + 1) % total;
            }
            if (Cell* bottom = row_ptr(line(region_bottom_)))
                std::fill(bottom, bottom + cols_, blank_cell());
        } else {
            for (int r = region_top_; r < region_bottom_; ++r) {
                Cell* dst = row_ptr(line(r));
                const Cell* src = row_ptr(line(r + 1));
                if (dst && src) std::copy(src, src + cols_, dst);
            }
            if (Cell* bottom = row_ptr(line(region_bottom_)))
                std::fill(bottom, bottom + cols_, blank_cell());
        }
    }
    mark_all_dirty();
}

void Grid::scroll_down(int n) {
    for (int i = 0; i < n; ++i) {
        for (int r = region_bottom_; r > region_top_; --r) {
            Cell* dst = row_ptr(line(r));
            const Cell* src = row_ptr(line(r - 1));
            if (dst && src) std::copy(src, src + cols_, dst);
        }
        if (Cell* top = row_ptr(line(region_top_)))
            std::fill(top, top + cols_, blank_cell());
    }
    mark_all_dirty();
}

void Grid::erase_line(int mode) {
    int from = 0, to = cols_ - 1;
    if (mode == 0) from = cx_;
    else if (mode == 1) to = cx_;
    const Cell blank = blank_cell();
    for (int c = from; c <= to; ++c)
        if (Cell* cell = at(cy_, c)) *cell = blank;
    mark_row_dirty(cy_);
}

void Grid::erase_display(int mode) {
    const int saved_cx = cx_, saved_cy = cy_;
    if (mode == 0) {
        erase_line(0);
        for (int r = saved_cy + 1; r < rows_; ++r) { cy_ = r; erase_line(2); }
    } else if (mode == 1) {
        erase_line(1);
        for (int r = saved_cy - 1; r >= 0; --r) { cy_ = r; erase_line(2); }
    } else {
        for (int r = 0; r < rows_; ++r) { cy_ = r; erase_line(2); }
    }
    cx_ = clamp(saved_cx, 0, cols_ - 1);
    cy_ = clamp(saved_cy, 0, rows_ - 1);
    mark_all_dirty();
}

void Grid::clear() {
    std::fill(lines_.begin(), lines_.end(), Cell{});
    alt_lines_.assign(lines_.size(), Cell{});
    ring_head_ = 0;
    alt_ring_head_ = 0;
    cx_ = cy_ = view_top_ = 0;
    region_top_ = 0; region_bottom_ = rows_ - 1;
    mark_all_dirty();
}

void Grid::move_rel(int dx, int dy) {
    cx_ = clamp(cx_ + dx, 0, cols_ - 1);
    cy_ = clamp(cy_ + dy, 0, rows_ - 1);
}

void Grid::clamp_cursor() {
    cx_ = clamp(cx_, 0, cols_ - 1);
    cy_ = clamp(cy_, 0, rows_ - 1);
}

void Grid::restore_cursor() {
    if (!saved_.valid) return;
    cx_ = clamp(saved_.x, 0, cols_ - 1);
    cy_ = clamp(saved_.y, 0, rows_ - 1);
    attr_ = saved_.attr;
}

void Grid::set_region(int top, int bottom) {
    region_top_ = clamp(top, 0, rows_ - 1);
    region_bottom_ = clamp(bottom, region_top_, rows_ - 1);
}

Cell Grid::blank_cell() const {
    Cell c;
    c.cp = ' ';
    c.attr.bg = attr_.bg;
    return c;
}

void Grid::apply_sgr(int code) {
    switch (code) {
        case 0: attr_ = Attr{}; break;
        case 1: attr_.bold = true; break;
        case 2: attr_.dim = true; break;
        case 3: attr_.italic = true; break;
        case 4: attr_.underline = true; break;
        case 5: case 6: attr_.blink = true; break;
        case 7: attr_.inverse = true; break;
        case 21: case 22: attr_.bold = attr_.dim = false; break;
        case 23: attr_.italic = false; break;
        case 24: attr_.underline = false; break;
        case 25: attr_.blink = false; break;
        case 27: attr_.inverse = false; break;
        case 30: case 31: case 32: case 33:
        case 34: case 35: case 36: case 37:
            attr_.fg = color_index(code - 30); break;
        case 90: case 91: case 92: case 93:
        case 94: case 95: case 96: case 97:
            attr_.fg = color_index(8 + code - 90); break;
        case 39: attr_.fg = 7; break;
        case 40: case 41: case 42: case 43:
        case 44: case 45: case 46: case 47:
            attr_.bg = color_index(code - 40); break;
        case 100: case 101: case 102: case 103:
        case 104: case 105: case 106: case 107:
            attr_.bg = color_index(8 + code - 100); break;
        case 49: attr_.bg = 0; break;
        default: break; // 38/48/58/59 werden vom Parser (Vt) behandelt
    }
}

void Grid::alt_activate() {
    if (alt_active_) return;
    alt_active_ = true;
    alt_view_top_ = view_top_;
    alt_cx_ = cx_;
    alt_cy_ = cy_;
    alt_attr_ = attr_;
    // Alten Inhalt beiseitelegen, Alt-Screen frisch. Buffer-Swap => alle
    // Grid-Operationen schreiben automatisch in den Alt-Screen.
    alt_lines_.assign(lines_.size(), Cell{});
    lines_.swap(alt_lines_);
    std::swap(ring_head_, alt_ring_head_);
    ring_head_ = 0;
    view_top_ = 0;
    region_top_ = 0;
    region_bottom_ = rows_ - 1;
    clamp_cursor();
    mark_all_dirty();
}

void Grid::alt_deactivate() {
    if (!alt_active_) return;
    alt_active_ = false;
    lines_.swap(alt_lines_); // Main-Screen (inkl. Scrollback) zurück
    std::swap(ring_head_, alt_ring_head_);
    view_top_ = clamp(alt_view_top_, 0, scrollback_);
    cx_ = clamp(alt_cx_, 0, cols_ - 1);
    cy_ = clamp(alt_cy_, 0, rows_ - 1);
    attr_ = alt_attr_;
    region_top_ = 0;
    region_bottom_ = rows_ - 1;
    mark_all_dirty();
}

void Grid::mark_row_dirty(int view_row) {
    if (view_row >= 0 && view_row < (int)dirty_rows_.size())
        dirty_rows_[(size_t)view_row] = 1;
}

void Grid::mark_all_dirty() {
    all_dirty_ = true;
    std::fill(dirty_rows_.begin(), dirty_rows_.end(), (uint8_t)1);
}

bool Grid::is_row_dirty(int view_row) const {
    if (all_dirty_) return true;
    if (view_row < 0 || view_row >= (int)dirty_rows_.size()) return false;
    return dirty_rows_[(size_t)view_row] != 0;
}

void Grid::clear_dirty() {
    all_dirty_ = false;
    std::fill(dirty_rows_.begin(), dirty_rows_.end(), (uint8_t)0);
}

std::string_view Grid::line_text(int row) const {
    return line_text_abs(line(row));
}

std::string_view Grid::line_text_abs(int row) const {
    const Cell* c = const_cast<Grid*>(this)->at_abs(row, 0);
    if (!c) return {};
    // Flatten zu UTF-8 (für Tests).
    thread_local std::string buf;
    buf.clear();
    for (int col = 0; col < cols_; ++col) {
        const Cell& cell = c[col];
        if (cell.wide_cont) continue;
        const auto emit = [&](uint32_t cp) {
            if (cp == 0) cp = ' ';
            if (cp < 0x80) buf += (char)cp;
            else if (cp < 0x800) { buf += (char)(0xC0 | (cp >> 6)); buf += (char)(0x80 | (cp & 0x3F)); }
            else if (cp < 0x10000) {
                buf += (char)(0xE0 | (cp >> 12)); buf += (char)(0x80 | ((cp >> 6) & 0x3F));
                buf += (char)(0x80 | (cp & 0x3F));
            } else {
                buf += (char)(0xF0 | (cp >> 18)); buf += (char)(0x80 | ((cp >> 12) & 0x3F));
                buf += (char)(0x80 | ((cp >> 6) & 0x3F)); buf += (char)(0x80 | (cp & 0x3F));
            }
        };
        emit(cell.cp);
        for (uint8_t k = 0; k < cell.extra_len && k < 6; ++k) emit(cell.extra[k]);
    }
    return std::string_view(buf);
}

// ---------------------------------------------------------------- Vt

Vt::Vt(int cols, int rows, const Options& opts,
       std::function<void(std::string_view)> on_sequence,
       std::function<void(int, int)> on_resize)
    : grid_(), on_sequence_(std::move(on_sequence)), on_resize_(std::move(on_resize)) {
    grid_.resize(cols, rows, opts.scrollback_lines);
}

void Vt::resize(int cols, int rows) {
    const int sb = grid_.scrollback();
    pending_wrap_ = false;
    last_graphic_cp_ = 0;
    reset_cluster();
    grid_.resize(cols, rows, sb);
    if (on_resize_) on_resize_(cols, rows);
}

void Vt::put_codepoint(uint32_t cp) {
    const auto attach_to_last = [&](uint32_t extra_cp, bool upgrade_wide) -> bool {
        if (last_cx_ < 0 || last_cy_ < 0) return false;
        Cell* base = grid_.at(last_cy_, last_cx_);
        if (!base) return false;
        if (base->extra_len < 6) {
            base->extra[base->extra_len++] = extra_cp;
        }
        grid_.mark_row_dirty(last_cy_);
        if (upgrade_wide && !base->wide && last_cx_ + 1 < grid_.cols()) {
            base->wide = true;
            if (Cell* cont = grid_.at(last_cy_, last_cx_ + 1)) {
                cont->cp = base->cp;
                cont->attr = base->attr;
                cont->wide = true;
                cont->wide_cont = true;
                cont->extra_len = 0;
            }
            if (grid_.cx() == last_cx_ + 1) {
                if (grid_.cx() + 1 >= grid_.cols()) {
                    grid_.set_cursor(grid_.cols() - 1, grid_.cy());
                    pending_wrap_ = wraparound_;
                } else {
                    grid_.set_cursor(last_cx_ + 2, last_cy_);
                }
            }
        }
        return true;
    };

    // 1. Graphem-Cluster-Fortsetzung (ZWJ-Folge, ZWJ, Extending/VS/Skin-Tone, 2. Regional Indicator).
    if (last_was_zwj_) {
        last_was_zwj_ = winterm::unicode::is_zwj(cp);
        if (attach_to_last(cp, true)) return;
    }
    if (winterm::unicode::is_zwj(cp)) {
        if (attach_to_last(cp, false)) {
            last_was_zwj_ = true;
            return;
        }
    }
    if (winterm::unicode::is_extending(cp)) {
        last_was_zwj_ = false;
        if (attach_to_last(cp, winterm::unicode::is_vs16(cp))) return;
        return; // verwaistes Combining-Zeichen am Zeilenanfang ignorieren
    }
    if (winterm::unicode::is_regional_indicator(cp) && ri_count_ == 1) {
        ri_count_ = 0;
        if (attach_to_last(cp, true)) return;
    }

    last_was_zwj_ = false;
    ri_count_ = winterm::unicode::is_regional_indicator(cp) ? 1 : 0;

    const int w = winterm::unicode::char_width(cp);
    if (w == 0) return;
    const bool wide = (w == 2);
    const int step = wide ? 2 : 1;

    if (pending_wrap_) {
        pending_wrap_ = false;
        if (wraparound_) {
            grid_.set_cursor(0, grid_.cy() + 1);
            if (grid_.cy() > grid_.region_bottom()) {
                grid_.scroll_up(1);
                grid_.set_cursor(0, grid_.region_bottom());
            }
        }
    }
    if (wide && grid_.cx() == grid_.cols() - 1 && wraparound_) {
        // Wide-Char passt nicht in die letzte Spalte → vorher umbrechen.
        grid_.set_cursor(0, grid_.cy() + 1);
        if (grid_.cy() > grid_.region_bottom()) {
            grid_.scroll_up(1);
            grid_.set_cursor(0, grid_.region_bottom());
        }
    }

    const int base_x = grid_.cx();
    const int base_y = grid_.cy();
    grid_.put(cp, wide);
    last_graphic_cp_ = cp;
    if (Cell* base = grid_.at(base_y, base_x)) {
        base->wide_cont = false;
        base->extra_len = 0;
    }
    if (wide && base_x + 1 < grid_.cols()) {
        if (Cell* c = grid_.at(base_y, base_x + 1)) {
            c->cp = cp;
            c->attr = grid_.attr();
            c->wide = true;
            c->wide_cont = true;
            c->extra_len = 0;
        }
    }
    last_cx_ = base_x;
    last_cy_ = base_y;

    if (base_x + step >= grid_.cols()) {
        // VT100 Deferred Wrap: Cursor bleibt in der letzten Spalte; Umbruch
        // erfolgt erst beim NÄCHSTEN druckbaren Zeichen (nicht bei \r/\n/CSI H!).
        grid_.set_cursor(grid_.cols() - 1, base_y);
        pending_wrap_ = wraparound_;
    } else {
        grid_.set_cursor(base_x + step, base_y);
    }
}

void Vt::csi_dispatch() {
    // Parameter parsen (Ziffern, ';', ':'; leading '?' = DEC-privat).
    std::vector<int> args;
    {
        int cur = 0; bool has = false;
        for (char c : params_) {
            if (c >= '0' && c <= '9') { cur = cur * 10 + (c - '0'); has = true; }
            else if (c == ';' || c == ':') { args.push_back(has ? cur : 0); cur = 0; has = false; }
            // '?' wird übersprungen
        }
        args.push_back(has ? cur : 0);
    }
    auto arg = [&](size_t i, int def) { return i < args.size() ? args[i] : def; };

    // Final-Zeichen = letztes Byte von inter_; davor stehen Intermediates.
    // (Der State-Byte selbst wurde vom State-Reader in inter_ gehängt.)
    std::string priv;
    if (!params_.empty() && params_[0] == '?') priv = "?";
    std::string fin = inter_;
    char final_b = 0;
    if (!fin.empty()) { final_b = fin.back(); fin.pop_back(); }
    if (final_b == 0) { params_.clear(); inter_.clear(); return; }
    std::string seq = "CSI" + params_ + fin + final_b;
    if (on_sequence_) on_sequence_(seq);

    switch (final_b) {
        case 'A': pending_wrap_ = false; reset_cluster(); grid_.move_rel(0, -std::max(1, arg(0, 1))); break;
        case 'B': pending_wrap_ = false; reset_cluster(); grid_.move_rel(0, std::max(1, arg(0, 1))); break;
        case 'C': pending_wrap_ = false; reset_cluster(); grid_.move_rel(std::max(1, arg(0, 1)), 0); break;
        case 'D': pending_wrap_ = false; reset_cluster(); grid_.move_rel(-std::max(1, arg(0, 1)), 0); break;
        case 'E': pending_wrap_ = false; reset_cluster(); grid_.set_cursor(0, grid_.cy() + std::max(1, arg(0, 1))); grid_.clamp_cursor(); break;
        case 'F': pending_wrap_ = false; reset_cluster(); grid_.set_cursor(0, grid_.cy() - std::max(1, arg(0, 1))); grid_.clamp_cursor(); break;
        case 'G': pending_wrap_ = false; reset_cluster(); grid_.set_cursor(std::max(1, arg(0, 1)) - 1, grid_.cy()); grid_.clamp_cursor(); break;
        case 'H': case 'f': {
            pending_wrap_ = false; reset_cluster();
            int row = arg(0, 1), col = arg(1, 1);
            if (origin_mode_) row += grid_.region_top();
            grid_.set_cursor(col - 1, row - 1);
            grid_.clamp_cursor();
            break;
        }
        case 'J': pending_wrap_ = false; reset_cluster(); grid_.erase_display(arg(0, 0)); break;
        case 'K': pending_wrap_ = false; reset_cluster(); grid_.erase_line(arg(0, 0)); break;
        case 'L': pending_wrap_ = false; reset_cluster(); grid_.scroll_down(std::max(1, arg(0, 1))); break;
        case 'M': pending_wrap_ = false; reset_cluster(); grid_.scroll_up(std::max(1, arg(0, 1))); break;
        case 'P': { // DCH: Zeichen löschen (Zeile)
            const int n = std::max(1, arg(0, 1));
            for (int i = 0; i < n; ++i) {
                for (int x = grid_.cx(); x < grid_.cols() - 1; ++x) {
                    const Cell* src = grid_.at(grid_.cy(), x + 1);
                    Cell* dst = grid_.at(grid_.cy(), x);
                    if (src && dst) *dst = *src;
                }
                if (Cell* end = grid_.at(grid_.cy(), grid_.cols() - 1)) *end = grid_.blank_cell();
            }
            grid_.mark_row_dirty(grid_.cy());
            break;
        }
        case 'S': pending_wrap_ = false; grid_.scroll_up(std::max(1, arg(0, 1))); break;   // SCRU
        case 'T': pending_wrap_ = false; grid_.scroll_down(std::max(1, arg(0, 1))); break; // SDN
        case 'X': { // ECH: überschreiben
            const int n = std::max(1, arg(0, 1));
            const Cell blank = grid_.blank_cell();
            for (int i = 0; i < n && grid_.cx() + i < grid_.cols(); ++i)
                if (Cell* c = grid_.at(grid_.cy(), grid_.cx() + i)) *c = blank;
            grid_.mark_row_dirty(grid_.cy());
            break;
        }
        case 'b': { // REP: letztes druckbares Zeichen wiederholen (bug_003)
            if (last_graphic_cp_ != 0) {
                const uint32_t cp = last_graphic_cp_;
                const int n = clamp(arg(0, 1), 1, grid_.cols() * grid_.rows());
                for (int i = 0; i < n; ++i) put_codepoint(cp);
            }
            break;
        }
        case 'p': { // DECRQM: CSI ? <mode> $ p (bug_004)
            if (priv == "?" && fin == "$" && on_respond_) {
                const int m = arg(0, 0);
                int status = 0; // 0 = not recognized, 1 = set, 2 = reset
                switch (m) {
                    case 1:    status = app_cursor_ ? 1 : 2; break;
                    case 6:    status = origin_mode_ ? 1 : 2; break;
                    case 7:    status = wraparound_ ? 1 : 2; break;
                    case 25:   status = cursor_visible_ ? 1 : 2; break;
                    case 47:
                    case 1047:
                    case 1049: status = grid_.alt_active() ? 1 : 2; break;
                    case 1000: status = (mouse_mode_ == 1000) ? 1 : 2; break;
                    case 1002: status = (mouse_mode_ == 1002) ? 1 : 2; break;
                    case 1003: status = (mouse_mode_ == 1003) ? 1 : 2; break;
                    case 1004: status = focus_reporting_ ? 1 : 2; break;
                    case 1006: status = mouse_sgr_ ? 1 : 2; break;
                    case 2004: status = bracketed_paste_ ? 1 : 2; break;
                    case 2026: status = sync_output_ ? 1 : 2; break;
                    default:   status = 0; break;
                }
                const std::string r = "\x1B[?" + std::to_string(m) + ";" +
                                      std::to_string(status) + "$y";
                if (respond_logged_ < 10) {
                    ++respond_logged_;
                    if (on_sequence_) on_sequence_("-> " + r);
                }
                on_respond_(r);
            }
            break;
        }
        case 'n': { // DSR: 6 = Cursor-Position (CPR), sonst Operating Status
            if (on_respond_) {
                std::string r;
                if (arg(0, 0) == 6)
                    r = "\x1B[" + std::to_string(grid_.cy() + 1) + ";" +
                        std::to_string(grid_.cx() + 1) + "R";
                else
                    r = "\x1B[0n";
                if (respond_logged_ < 10) {
                    ++respond_logged_;
                    on_sequence_("-> " + r); // Trace zeigt die Antwort
                }
                on_respond_(r);
            }
            break;
        }
        case 'c': { // DA: Device Attributes (fin == ">" → Secondary/DA2)
            if (on_respond_) {
                const std::string r = (fin == ">") ? "\x1B[>1;2c" : "\x1B[?62;1;6c";
                if (respond_logged_ < 10) {
                    ++respond_logged_;
                    on_sequence_("-> " + r);
                }
                on_respond_(r);
            }
            break;
        }
        case 'd': pending_wrap_ = false; grid_.set_cursor(grid_.cx(), std::max(1, arg(0, 1)) - 1); grid_.clamp_cursor(); break;
        case 'r': pending_wrap_ = false; grid_.set_region(arg(0, 1) - 1, arg(1, grid_.rows()) - 1); break;
        case 's': grid_.save_cursor(); break;
        case 'u': pending_wrap_ = false; grid_.restore_cursor(); break;
        case 'm': {
            // SGR inkl. 38/48/58-Farben (evtl. multi-Teil: 38;5;n / 38;2;r;g;b)
            for (size_t i = 0; i < args.size(); ++i) {
                const int a = args[i];
                if (pending_sgr_ > 0) {
                    pending_parts_.push_back(a);
                    // Nach dem 38/48/58-Token: …;5;n braucht 2 Teile gesamt,
                    // …;2;r;g;b braucht 4 (Token + 3 Komponenten).
                    const int first = pending_parts_[0];
                    const int need = (first == 5) ? 2 : (first == 2) ? 4 : 2;
                    if ((int)pending_parts_.size() >= need) {
                        const uint32_t color =
                            (first == 5)
                                ? color_index(clamp(pending_parts_[1], 0, 255))
                                : (0x1000000u |
                                   ((uint32_t)clamp(pending_parts_[1], 0, 255) << 16) |
                                   ((uint32_t)clamp(pending_parts_[2], 0, 255) << 8) |
                                   (uint32_t)clamp(pending_parts_[3], 0, 255));
                        if (pending_sgr_ == 38 || pending_sgr_ == 58) grid_.set_fg(color);
                        else grid_.set_bg(color);
                        pending_sgr_ = -1;
                        pending_parts_.clear();
                    }
                    continue;
                }
                if (a == 38 || a == 48 || a == 58) {
                    pending_sgr_ = a;
                    pending_parts_.clear();
                    continue;
                }
                grid_.apply_sgr(a);
            }
            break;
        }
        case 'h': {
            for (int a : args) {
                if (priv == "?" && a == 1) app_cursor_ = true;
                else if (priv == "?" && a == 25) cursor_visible_ = true;
                else if (priv == "?" && a == 1000) mouse_mode_ = 1000;
                else if (priv == "?" && a == 1002) mouse_mode_ = 1002;
                else if (priv == "?" && a == 1003) mouse_mode_ = 1003;
                else if (priv == "?" && a == 1004) focus_reporting_ = true;
                else if (priv == "?" && a == 1006) mouse_sgr_ = true;
                else if (priv == "?" && (a == 47 || a == 1047 || a == 1049)) { pending_wrap_ = false; grid_.alt_activate(); cursor_visible_ = true; }
                else if (priv == "?" && a == 2004) bracketed_paste_ = true;
                else if (priv == "?" && a == 2026) sync_output_ = true;
                else if (priv == "?" && a == 6) origin_mode_ = true;
                else if (priv == "?" && a == 7) wraparound_ = true;
                else if (a == 25) cursor_visible_ = true;
            }
            break;
        }
        case 'l': {
            for (int a : args) {
                if (priv == "?" && a == 1) app_cursor_ = false;
                else if (priv == "?" && a == 25) cursor_visible_ = false;
                else if (priv == "?" && (a == 1000 || a == 1002 || a == 1003)) mouse_mode_ = 0;
                else if (priv == "?" && a == 1004) focus_reporting_ = false;
                else if (priv == "?" && a == 1006) mouse_sgr_ = false;
                else if (priv == "?" && (a == 47 || a == 1047 || a == 1049)) { pending_wrap_ = false; grid_.alt_deactivate(); cursor_visible_ = true; }
                else if (priv == "?" && a == 2004) bracketed_paste_ = false;
                else if (priv == "?" && a == 2026) sync_output_ = false;
                else if (priv == "?" && a == 6) origin_mode_ = false;
                else if (priv == "?" && a == 7) wraparound_ = false;
                else if (a == 25) cursor_visible_ = false;
            }
            break;
        }
        // 'c' = DA (oben). RIS ist "ESC c" (escape_dispatch) — nicht CSI c.
        default: break;
    }
    params_.clear();
    inter_.clear();
}

void Vt::escape_dispatch(uint8_t b) {
    std::string seq = std::string("ESC") + (char)b;
    if (on_sequence_) on_sequence_(seq);
    switch (b) {
        case 'D': pending_wrap_ = false; grid_.newline(); break;              // IND
        case 'M': {                                     // RI
            pending_wrap_ = false;
            const int top = grid_.region_top();
            const int bottom = grid_.region_bottom();
            grid_.set_cursor(grid_.cx(), grid_.cy() - 1);
            if (grid_.cy() < top) {
                // Region um 1 nach oben scrollen (top..bottom bleibt Region).
                grid_.scroll_up(1);
                grid_.set_cursor(grid_.cx(), bottom);
            }
            break;
        }
        case 'E': pending_wrap_ = false; grid_.set_cursor(0, grid_.cy() + 1); grid_.clamp_cursor(); break; // NEL
        case '7': grid_.save_cursor(); break;           // DECSC
        case '8': pending_wrap_ = false; grid_.restore_cursor(); break;        // DECRC
        case 'c': pending_wrap_ = false; last_graphic_cp_ = 0; grid_.clear(); break;                 // RIS
        case '(': case ')': case '*': case '+':         // Charset-Indikatoren: ignorieren
            inter_.clear();
            // nächstes Byte ist Charset-Designator → Zustand bleibt Escape,
            // bis ein Final-Zeichen (0x30..0x7E) kommt.
            state_ = State::Escape;
            break;
        default: break;
    }
    if (state_ != State::Escape) { params_.clear(); inter_.clear(); }
}

void Vt::osc_dispatch() {
    std::string seq = "OSC " + osc_data_;
    if (on_sequence_) on_sequence_(seq);
    const size_t sep = osc_data_.find(';');
    if (sep != std::string::npos) {
        const std::string_view code(osc_data_.data(), sep);
        const std::string_view payload(osc_data_.data() + sep + 1, osc_data_.size() - sep - 1);
        if ((code == "0" || code == "2") && on_title_) {
            on_title_(payload);
        } else if (code == "10" && payload == "?" && on_respond_) {
            on_respond_("\x1B]10;rgb:c0c0/c0c0/c0c0\x1B\\");
        } else if (code == "11" && payload == "?" && on_respond_) {
            on_respond_("\x1B]11;rgb:1e1e/1e1e/1e1e\x1B\\");
        }
    }
    osc_data_.clear();
}

void Vt::dcs_dispatch() {
    if (on_sequence_) on_sequence_("DCS " + dcs_data_);
    dcs_data_.clear();
}

void Vt::feed(std::string_view bytes) {
    for (size_t i = 0; i < bytes.size(); ++i) {
        const uint8_t b = (uint8_t)bytes[i];
        switch (state_) {
            case State::Ground:
                if (b == 0x1B) { state_ = State::Escape; params_.clear(); inter_.clear(); }
                else if (b == '\n' || b == '\x0B' || b == '\x0C') { pending_wrap_ = false; reset_cluster(); grid_.newline(); } // LF/VT/FF: 1 Zeile runter, Spalte behalten (xterm cud1=^J)
                else if (b == '\r') { pending_wrap_ = false; reset_cluster(); grid_.set_cursor(0, grid_.cy()); }
                else if (b == '\b') { pending_wrap_ = false; reset_cluster(); grid_.move_rel(-1, 0); }
                else if (b == '\t') {
                    pending_wrap_ = false;
                    reset_cluster();
                    const int next = ((grid_.cx() / 8) + 1) * 8;
                    grid_.set_cursor(std::min(next, grid_.cols() - 1), grid_.cy());
                }
                else if (b == 0x07) { /* BEL */ }
                else if (b < 0x20) { /* andere C0 */ }
                else {
                    // UTF-8 → Codepoint. Unvollständige Folgen am Chunk-Ende
                    // bleiben in pending_utf8_ (überleben feed()-Aufrufe).
                    // WICHTIG: `need` nur vom Lead-Byte bestimmen (wenn der
                    // Puffer leer ist); Continuation-Bytes (0x80..0xBF) hätten
                    // sonst need==0 → FFFD.
                    if (pending_utf8_.empty()) {
                        pending_utf8_len_ = ((uint8_t)b < 0x80) ? 1
                                          : (((uint8_t)b & 0xE0) == 0xC0) ? 2
                                          : (((uint8_t)b & 0xF0) == 0xE0) ? 3
                                          : (((uint8_t)b & 0xF8) == 0xF0) ? 4 : 0;
                        if (pending_utf8_len_ == 0) { // ungültiges Lead-Byte
                            put_codepoint(0xFFFD);
                            continue;
                        }
                    }
                    pending_utf8_ += (char)b;
                    if ((int)pending_utf8_.size() >= pending_utf8_len_) {
                        uint32_t cp = 0;
                        for (int k = 0; k < pending_utf8_len_; ++k) {
                            const uint8_t cb = (uint8_t)pending_utf8_[k];
                            cp = (k == 0) ? (cb & ((1 << (8 - pending_utf8_len_)) - 1))
                                          : ((cp << 6) | (cb & 0x3F));
                        }
                        pending_utf8_.clear();
                        pending_utf8_len_ = 0;
                        put_codepoint(cp);
                    }
                    // sonst: auf weitere Bytes warten (kein consume)
                }
                break;

            case State::Escape:
                if (b == '[') { state_ = State::Csi; params_.clear(); inter_.clear(); }
                else if (b == ']') { state_ = State::Osc; osc_data_.clear(); }
                else if (b == 'P') { state_ = State::Dcs; dcs_data_.clear(); }
                else if (b >= 0x20 && b <= 0x2F) { inter_ += (char)b; }
                else if (b >= 0x30 && b <= 0x7E) { escape_dispatch(b); state_ = State::Ground; }
                else { state_ = State::Ground; }
                break;

            case State::Csi:
                if (b >= 0x30 && b <= 0x3F) {
                    // Parameter-Bytes: Ziffern, ':;<=>?' — '?' markiert DEC-privat
                    params_ += (char)b;
                } else if (b >= 0x20 && b <= 0x2F) {
                    inter_ += (char)b; // Intermediates: "$" etc.
                } else if (b >= 0x40 && b <= 0x7E) {
                    // Final-Zeichen: an inter_ anhängen und dispatchen.
                    inter_ += (char)b;
                    csi_dispatch();
                    state_ = State::Ground;
                } else { state_ = State::Ground; }
                break;

            case State::Osc:
                if (b == 0x07 || b == 0x9C) { osc_dispatch(); state_ = State::Ground; }
                else if (b == 0x1B) { state_ = State::OscEsc; }
                else osc_data_ += (char)b;
                break;

            case State::OscEsc:
                if (b == '\\') {
                    osc_dispatch();
                    state_ = State::Ground;
                } else {
                    osc_data_.clear();
                    state_ = State::Escape;
                    --i;
                }
                break;

            case State::Dcs:
                if (b == 0x9C || b == 0x07) { dcs_dispatch(); state_ = State::Ground; }
                else if (b == 0x1B) { state_ = State::Escape; }
                else dcs_data_ += (char)b;
                break;
        }
    }
}

} // namespace winterm::vt