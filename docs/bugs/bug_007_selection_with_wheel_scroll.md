# bug_007 — Markieren bei gedrückter Maustaste + gleichzeitigem Mausrad-Scrollen

**Status:** `done` · **Entdeckt:** `v1.0.1` (`notcurses-demo`-Ausgabe kopieren)

## Symptom
Beim Gedrückthalten der linken Maustaste (Markieren) und gleichzeitigem Scrollen mit dem Mausrad wächst die Markierung nicht über den Scrollback mit; die Selektion bleibt an Viewport-Zeilen (`0..rows-1`) kleben.

## Ursache
1. `Selection::start_row` / `end_row` speicherten Viewport-relative Zeilen statt absoluter Buffer-Zeilen (`view_top_ - scroll_offset + row`).
2. `ev.on_mouse_wheel` hat bei aktivem `mouse_down` `sel.end_row` / `sel.end_col` nach dem Aktualisieren von `scroll_offset` nicht nachgezogen.
3. `extract_selection_utf8` las über `at_view(r, c, scroll_offset)` statt über `at_abs(r, c)`.

## Fix
- `Grid::at_abs(int row, int col) const` in `src/vt/vt.hpp` / `vt.cpp` öffentlich gemacht.
- `Selection` arbeitet mit absoluten Buffer-Zeilen (`view_to_abs_row`); `GridRenderer::build_row` und `mark_sel` rechnen auf `abs_row` um.
- `ev.on_mouse_wheel` aktualisiert bei `mouse_down` die Selektion mit dem neuen `scroll_offset`.
- `extract_selection_utf8` liest den gesamten markierten Bereich über `g.at_abs(r, c)` aus.
