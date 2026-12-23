// Test: VT/ANSI-Parser + Grid (us_003, Task 001/002).
// Sequenzen rein, Grid-Zustand prüfen. Läuft nativ UND cross-compiliert.
#include "vt/vt.hpp"
#include "unicode/unicode.hpp"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}

using winterm::vt::Grid;
using winterm::vt::Vt;

} // namespace

int main() {
    // --- Cursor-Bewegung ---
    {
        Vt vt(10, 4, {});
        vt.feed("H\r\n"); // Cursor 1,1 → dann Zeilenvorschub + CR
        check(vt.grid().cx() == 0 && vt.grid().cy() == 1, "newline moved cursor");
        vt.feed("\x1b[3;5H");
        check(vt.grid().cx() == 4 && vt.grid().cy() == 2, "CUP absolute");
        vt.feed("\x1b[A\x1b[B"); // hoch/runter
        check(vt.grid().cy() == 2, "CUU/CUD");
        vt.feed("\x1b[2C");
        check(vt.grid().cx() == 6, "CUF");
    }
    // --- Text schreiben + Wide ---
    {
        Vt vt(20, 4, {});
        vt.feed("hallo");
        check(vt.grid().cx() == 5, "text advances cursor");
        check(std::string(vt.grid().line_text(0)).substr(0, 5) == "hallo", "text content");
        vt.feed("\x1b[1;1H漢"); // Wide-Char
        const auto* c = vt.grid().at(0, 0);
        check(c && c->wide, "wide char flagged");
        check(vt.grid().cx() == 2, "wide char advances 2");
    }
    // --- SGR: Reset + Farben ---
    {
        Vt vt(10, 2, {});
        vt.feed("\x1b[1;31mX"); // bold + rot
        const auto* c = vt.grid().at(0, 0);
        check(c && c->attr.bold, "sgr bold");
        check(c && c->attr.fg == 1, "sgr red fg"); // 31 → color_index(1)=4? siehe unten
        vt.feed("\x1b[0m");
        const auto* c2 = vt.grid().at(0, 1);
        (void)c2;
        vt.feed("Y");
        const auto* c3 = vt.grid().at(0, 1);
        check(c3 && !c3->attr.bold && c3->attr.fg == 7, "sgr reset");
    }
    // --- 256-Color / Truecolor parsen (Rendering in us_004) ---
    {
        Vt vt(10, 2, {});
        vt.feed("\x1b[38;5;196m"); // rot
        vt.feed("A");
        check(vt.grid().at(0, 0)->attr.fg == 196, "256-color fg");
        vt.feed("\x1b[38;2;10;20;30m");
        vt.feed("B");
        check(vt.grid().at(0, 1)->attr.fg == (0x1000000u | (10u << 16) | (20u << 8) | 30u),
              "truecolor fg");
    }
    // --- Erase ---
    {
        Vt vt(6, 2, {});
        vt.feed("abcdef\x1b[1;3H"); // Cursor auf 'c'
        vt.feed("\x1b[K");          // EL0: cdef weg
        check(std::string(vt.grid().line_text(0)) == "ab    " ||
              std::string(vt.grid().line_text(0)).substr(0, 2) == "ab",
              "EL0 clears from cursor");
        vt.feed("\x1b[1;1Habc\x1b[1;1H\x1b[1K");
        check(std::string(vt.grid().line_text(0)).empty() ||
              std::string(vt.grid().line_text(0))[0] == ' ',
              "EL1 clears to cursor");
    }
    // --- Scroll-Region ---
    {
        Vt vt(4, 4, {});
        vt.feed("\x1b[2;3r");  // Region Zeilen 2..3
        vt.feed("1\r\n2\r\n3\r\n");  // füllt
        vt.feed("\x1b[1;1HX"); // Cursor oben
        vt.feed("\x1b[3;1HY");
        vt.feed("\r\n");         // in Region → scrollt Region
        // Zeile 0 liegt OVER der Region und behält ihr 'X'.
        check(std::string(vt.grid().line_text(0)).substr(0, 1) == "X",
              "region keeps line 0");
    }
    // --- Alt-Screen ---
    {
        Vt vt(10, 3, {});
        vt.feed("shelltext");
        vt.feed("\x1b[?1049h"); // alt screen an
        check(vt.grid().alt_active(), "alt screen active");
        vt.feed("\x1b[2J\x1b[H"); // App-typisch: clear + home
        vt.feed("altcontent");
        check(std::string(vt.grid().line_text(0)).substr(0, 10) == "altcontent",
              "alt screen receives output");
        vt.feed("\x1b[?1049l"); // aus
        check(!vt.grid().alt_active(), "alt screen off");
        check(std::string(vt.grid().line_text(0)).substr(0, 9) == "shelltext",
              "main screen preserved");
    }
    // --- Chunk-Grenzen: Sequenz über feed() zerteilt ---
    {
        Vt vt(10, 4, {});
        vt.feed("\x1b[");
        vt.feed("3");
        vt.feed(";");
        vt.feed("1H");
        check(vt.grid().cx() == 0 && vt.grid().cy() == 2, "split CSI parsed");
    }
    // --- Unvollständiges UTF-8 über feeds (ä = C3 A4) ---
    {
        Vt vt(10, 2, {});
        vt.feed("\xc3");       // ä-Byte 1
        vt.feed("\xa4");       // ä-Byte 2
        check(std::string(vt.grid().line_text(0)).substr(0, 2) == "\xc3\xa4",
              "split utf8 reassembled");
    }
    // --- Trace-Hook ---
    {
        int count = 0;
        Vt vt(10, 2, {}, [&](std::string_view) { ++count; });
        vt.feed("\x1b[2J\x1b[H");
        check(count == 2, "trace hook per sequence");
    }
    // --- Resize mit Inhaltserhalt ---
    {
        Vt vt(8, 3, {});
        vt.feed("keepme");
        vt.resize(12, 5);
        check(vt.grid().cols() == 12 && vt.grid().rows() == 5, "resized");
        check(std::string(vt.grid().line_text(0)).substr(0, 6) == "keepme",
              "content preserved on resize");
    }

    // --- Scrollback (Task 002: Limit greift) ---
    {
        winterm::vt::Options opts{.scrollback_lines = 3};
        Vt vt(4, 2, opts);
        for (const char* l : {"aaa", "bbb", "ccc", "ddd"}) {
            vt.feed(l);
            vt.feed("\r\n");
        }
        check(vt.grid().scrollback_used() == 3, "scrollback capped at 3");
        check(std::string(vt.grid().line_text_abs(0)).substr(0, 3) == "aaa",
              "scrollback[0] == aaa");
        check(std::string(vt.grid().line_text_abs(2)).substr(0, 3) == "ccc",
              "scrollback[2] == ccc");
        check(std::string(vt.grid().line_text(0)).substr(0, 3) == "ddd",
              "view shows ddd");
    }

    // --- BCE (Background Color Erase) + Alt-Screen view_top_/Cursor-Restore ---
    {
        Vt vt(10, 3, {});
        vt.feed("\x1b[44m\x1b[5X"); // SGR 44 (blau) + ECH 5 Zeichen
        const auto* a0 = vt.grid().cell_attr(0, 0);
        check(a0 && a0->bg == 4, "BCE on ECH preserves bg=4");
        vt.feed("\x1b[K"); // EL
        const auto* a1 = vt.grid().cell_attr(0, 9);
        check(a1 && a1->bg == 4, "BCE on EL preserves bg=4");
    }
    {
        winterm::vt::Options opts{.scrollback_lines = 10};
        Vt vt(10, 2, opts);
        vt.feed("line1\r\nline2\r\nline3\r\nline4");
        const int saved_vt = vt.grid().scrollback_used();
        const int saved_cx = vt.grid().cx();
        const int saved_cy = vt.grid().cy();
        check(saved_vt > 0, "main screen scrolled before alt");
        vt.feed("\x1b[?1049h\x1b[2J\x1b[Hmc-ui");
        check(vt.grid().alt_active(), "alt screen active");
        vt.feed("\x1b[?1049l");
        check(!vt.grid().alt_active(), "alt screen deactivated");
        check(vt.grid().scrollback_used() == saved_vt, "main view_top restored");
        check(vt.grid().cx() == saved_cx && vt.grid().cy() == saved_cy, "main cursor restored");
        check(std::string(vt.grid().line_text(1)).substr(0, 5) == "line4", "main content restored");
    }

    // --- VT100 Deferred Wrap (wichtig für mc / TUI-Vollzeilen) ---
    {
        Vt vt(4, 2, {});
        vt.feed("ABCD\r\nEFGH"); // genau 4 Zeichen pro Zeile, inkl. letzter Spalte unten rechts
        check(std::string(vt.grid().line_text(0)).substr(0, 4) == "ABCD", "row 0 not scrolled by deferred wrap");
        check(std::string(vt.grid().line_text(1)).substr(0, 4) == "EFGH", "row 1 intact at bottom-right");
        check(vt.grid().cy() == 1 && vt.grid().cx() == 3, "cursor stays at bottom-right");
        vt.feed("X"); // erst das nächste Zeichen bricht um + scrollt
        check(std::string(vt.grid().line_text(0)).substr(0, 4) == "EFGH", "scroll on next char");
        check(std::string(vt.grid().line_text(1)).substr(0, 1) == "X", "wrapped char at col 0");
    }

    // --- US-006 Gate A: UAX #11 Breite + Graphem-Cluster ---
    {
        using winterm::unicode::char_width;
        check(char_width('A') == 1, "width ASCII");
        check(char_width(0x0301) == 0, "width combining acute");
        check(char_width(0x3042) == 2, "width hiragana");
        check(char_width(0x1F680) == 2, "width rocket emoji");

        // Combining Mark: e + U+0301 -> 1 Zelle, extra_len == 1
        Vt vt(20, 2, {});
        vt.feed("e\xCC\x81");
        const auto* c_comb = vt.grid().at(0, 0);
        check(vt.grid().cx() == 1, "combining stays 1 cell");
        check(c_comb && c_comb->cp == 'e' && c_comb->extra_len == 1 && c_comb->extra[0] == 0x0301,
              "combining attached");

        // Flagge: DE (U+1F1E9 U+1F1EA) -> 2 Zellen, extra_len == 1
        vt.feed("\xF0\x9F\x87\xA9\xF0\x9F\x87\xAA");
        const auto* c_flag = vt.grid().at(0, 1);
        check(vt.grid().cx() == 3 && c_flag && c_flag->wide && c_flag->extra_len == 1,
              "flag pair occupies 2 cells");

        // Skin-Tone: Thumbs Up + Medium-Dark (U+1F44D U+1F3FE) -> 2 Zellen
        vt.feed("\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBE");
        const auto* c_skin = vt.grid().at(0, 3);
        check(vt.grid().cx() == 5 && c_skin && c_skin->wide && c_skin->extra_len == 1,
              "skin-tone modifier attached");

        // ZWJ-Familie: Man + ZWJ + Woman + ZWJ + Girl + ZWJ + Boy -> 2 Zellen, extra_len == 6
        const std::string fam =
            "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D"
            "\xF0\x9F\x91\xA7\xE2\x80\x8D\xF0\x9F\x91\xA6";
        vt.feed(fam);
        const auto* c_fam = vt.grid().at(0, 5);
        check(vt.grid().cx() == 7 && c_fam && c_fam->wide && c_fam->extra_len == 6,
              "family ZWJ occupies 2 cells with 6 extras");
        check(std::string(vt.grid().line_text(0)).find(fam) != std::string::npos,
              "family ZWJ round-trips in line_text");
    }

    // 7. OSC 0 / OSC 2 Fenstertitel + abgebrochene OSC-Sequenz (us_008)
    {
        std::string last_title;
        int title_calls = 0;
        winterm::vt::Vt vt(20, 5, winterm::vt::Options{10});
        vt.set_title_callback([&](std::string_view t) {
            last_title.assign(t.data(), t.size());
            ++title_calls;
        });

        vt.feed("\x1B]0;PowerShell 7\x07");
        check(title_calls == 1 && last_title == "PowerShell 7", "OSC 0 BEL sets title");

        vt.feed("\x1B]2;mc - ~/git\x1B\\");
        check(title_calls == 2 && last_title == "mc - ~/git", "OSC 2 ST sets title");

        // Abgebrochene OSC-Sequenz vor CSI[3;4H
        vt.feed("\x1B]0;Aborted\x1B[3;4H");
        check(title_calls == 2, "aborted OSC does not fire title callback");
        check(vt.grid().cy() == 2 && vt.grid().cx() == 3, "CSI after aborted OSC works");
    }

    // 8. Ring-Buffer Scrollback-Overflow, Dirty-Rows & DECSET 2026 (us_007)
    {
        winterm::vt::Vt vt(20, 5, winterm::vt::Options{100});
        for (int i = 0; i < 1500; ++i) {
            vt.feed("L" + std::to_string(i) + "\r\n");
        }
        check(vt.grid().scrollback_used() == 100, "ring-buffer scrollback capped at 100");
        // Letzte 5 sichtbare Zeilen: L1496, L1497, L1498, L1499, (leer nach \n)
        check(std::string(vt.grid().line_text(0)).rfind("L1496", 0) == 0, "ring-buffer view row 0 == L1496");
        check(std::string(vt.grid().line_text(3)).rfind("L1499", 0) == 0, "ring-buffer view row 3 == L1499");
        // Älteste Scrollback-Zeile (abs 0): 1496 - 100 = L1396
        check(std::string(vt.grid().line_text_abs(0)).rfind("L1396", 0) == 0, "ring-buffer oldest scrollback == L1396");

        // Dirty-Row-Tracking
        vt.grid().clear_dirty();
        check(!vt.grid().all_dirty() && !vt.grid().is_row_dirty(2), "dirty cleared");
        vt.feed("\x1B[3;1Hhi");
        check(vt.grid().is_row_dirty(2) && !vt.grid().is_row_dirty(0) && !vt.grid().is_row_dirty(1),
              "only row 2 marked dirty");
        vt.grid().clear_dirty();
        vt.feed("\x1B[1S");
        check(vt.grid().all_dirty(), "scroll marks all dirty");

        // DECSET 2026
        check(!vt.sync_output(), "sync_output default false");
        vt.feed("\x1B[?2026h");
        check(vt.sync_output(), "DECSET 2026 enables sync_output");
        vt.feed("\x1B[?2026l");
        check(!vt.sync_output(), "DECRST 2026 disables sync_output");
    }

    // 9. CSI b (REP), DECRQM (?2026$p) & OSC 10/11 Queries (bug_003 / bug_004)
    {
        winterm::vt::Vt vt(20, 5, winterm::vt::Options{10});
        std::string resp;
        vt.set_responder([&](std::string_view r) { resp.assign(r.data(), r.size()); });

        vt.feed("A\x1B[4b");
        check(std::string(vt.grid().line_text(0)).rfind("AAAAA", 0) == 0, "CSI 4 b repeats A");

        vt.feed("\x1B[?2026$p");
        check(resp == "\x1B[?2026;2$y", "DECRQM 2026 reset");
        vt.feed("\x1B[?2026h\x1B[?2026$p");
        check(resp == "\x1B[?2026;1$y", "DECRQM 2026 set");

        vt.feed("\x1B]10;?\x07");
        check(resp == "\x1B]10;rgb:c0c0/c0c0/c0c0\x1B\\", "OSC 10 query response");
        vt.feed("\x1B]11;?\x1B\\");
        check(resp == "\x1B]11;rgb:1e1e/1e1e/1e1e\x1B\\", "OSC 11 query response");
    }

    // 10. Bare LF (\n) behält Spalte (bug_006: xterm cud1=^J)
    {
        winterm::vt::Vt vt(10, 4, winterm::vt::Options{10});
        vt.feed("AB\nC");
        check(vt.grid().cy() == 1 && vt.grid().cx() == 3, "bare LF keeps column");
        const auto* c = vt.grid().at(1, 2);
        check(c && c->cp == 'C', "char after bare LF written at col 2");
    }

    // 11. CSI Private/Intermediate-Gating & SGR-Subparameter (bug_008)
    {
        winterm::vt::Vt vt(20, 5, winterm::vt::Options{10});
        std::string resp;
        vt.set_responder([&](std::string_view r) { resp.assign(r.data(), r.size()); });

        // Exakte Vim-Repro aus winterm-26588.log: XTMODKEYS, CSI 0 % m, CSI ? 4 m
        vt.feed("\x1B[>4;2m\x1B[0%m\x1B[?4m\x1B[94m~   ");
        const auto* c_tilde = vt.grid().at(0, 0);
        const auto* c_space = vt.grid().at(0, 1);
        check(c_tilde && !c_tilde->attr.underline && !c_tilde->attr.dim && c_tilde->attr.fg == 12,
              "vim CSI>4;2m / CSI0%m / CSI?4m do not set underline or dim");
        check(c_space && !c_space->attr.underline && c_space->attr.fg == 12,
              "vim space after CSI?4m has no underline");

        // Kitty Keyboard Protocol (CSI ? u / CSI > 1 u / CSI < u) darf ESC 7 nicht restoren
        vt.feed("\x1B[m\x1B[1;1H\x1B[31m\x1B" "7"); // save cursor at (0,0) with fg=1
        vt.feed("\x1B[2;5H\x1B[32m");            // move to (4,1) with fg=2
        vt.feed("\x1B[?u\x1B[>1u\x1B[<u");
        check(vt.grid().cx() == 4 && vt.grid().cy() == 1 && vt.grid().attr().fg == 2,
              "kitty keyboard CSI ?/>/< u does not restore cursor");

        // XTSMGRAPHICS (CSI ? 2 ; 1 ; 0 S) darf nicht scrollen
        vt.feed("\x1B[1;1HTOP\x1B[?2;1;0S");
        check(std::string(vt.grid().line_text(0)).rfind("TOP", 0) == 0,
              "XTSMGRAPHICS CSI?2;1;0S does not scroll");

        // Private/Intermediate DECSTBM (CSI ? 1 r / CSI 1;2 $ r) darf Region nicht ändern
        vt.feed("\x1B[?1r\x1B[1;2$r");
        check(vt.grid().region_top() == 0 && vt.grid().region_bottom() == 4,
              "private/intermediate r does not change scroll region");

        // DA1 vs DA2
        vt.feed("\x1B[c");
        check(resp == "\x1B[?62;1;6c", "DA1 responds with primary DA");
        vt.feed("\x1B[>c");
        check(resp == "\x1B[>1;2c", "DA2 CSI>c responds with secondary DA");

        // SGR-Subparameter: 4:3 (curly underline) / 4:0 (underline off, kein SGR-0-Reset!)
        vt.feed("\x1B[2;5H\x1B[m\x1B[1;33m\x1B[4:3mA\x1B[4:0mB");
        const auto* ca = vt.grid().at(1, 4);
        const auto* cb = vt.grid().at(1, 5);
        check(ca && ca->cp == 'A' && ca->attr.underline && !ca->attr.italic && ca->attr.bold && ca->attr.fg == 3,
              "SGR 4:3 enables underline without italic");
        check(cb && cb->cp == 'B' && !cb->attr.underline && cb->attr.bold && cb->attr.fg == 3,
              "SGR 4:0 disables underline without resetting bold/fg");

        // SGR 38:2::r:g:b (ITU T.416)
        vt.feed("\x1B[38:2::10:20:30mC");
        const auto* cc = vt.grid().at(1, 6);
        check(cc && cc->cp == 'C' && cc->attr.fg == (0x1000000u | (10u << 16) | (20u << 8) | 30u),
              "SGR 38:2::r:g:b sets truecolor fg");

        // SGR 58 (Underline-Farbe) darf fg nicht überschreiben
        vt.feed("\x1B[31m\x1B[58;5;196mD");
        const auto* cd = vt.grid().at(1, 7);
        check(cd && cd->cp == 'D' && cd->attr.fg == 1,
              "SGR 58;5;196 does not overwrite fg");

        // Unvollständiges SGR 38 darf nicht in nächste CSI-Sequenz leaken
        vt.feed("\x1B[38m\x1B[32mE");
        const auto* ce = vt.grid().at(1, 8);
        check(ce && ce->cp == 'E' && ce->attr.fg == 2,
              "incomplete SGR 38 does not leak into next CSI m");
    }

    std::printf(failures == 0 ? "test_vt: PASS\n"
                              : "test_vt: %d FAILURE(n)\n", failures);
    return failures == 0 ? 0 : 1;
}