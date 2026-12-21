# Task 005 — WM_SIZE, Cleanup, bug_001

**Status:** `done` (Gate C, Log 9080) · **US:** [us_004](story.md)

## Ziel
Resize-Kette: WM_SIZE → Zellenmaß-Neuberechnung → Vt::resize + Pty::resize
(Resize-Poll-Thread entfällt → bug_001 erledigt). Shutdown-Reihenfolge:
Threads joinen, Swapchain/Device/DWrite freigeben, Log schließt.

## Umsetzung (2026-12-20, Gemini Neon)
- **Resize-Kette (`src/main.cpp`, `src/vt/vt.cpp`, `src/render/grid_renderer.cpp`):**
  - Render-Thread reagiert auf `WM_SIZE` (`px_w`/`px_h` + `dirty`), überspringt `0x0` (Minimiert-Guard) ohne `d3d.resize`/`vt.resize`/`pty.resize`, berechnet `new_cols = max(1, w / cell_w)` und `new_rows = max(1, h / cell_h)` und ruft bei Änderung `vt.resize(new_cols, new_rows)` (unter `vt_mutex`) + `pty.resize({new_cols, new_rows})` auf.
  - **Zentrierter Margin für nicht-zellgenaue Fenstergrößen:** `GridRenderer::render()` verteilt Restpixel (`d3d.width_px() - vis_cols * cw`, `d3d.height_px() - vis_rows * ch`) halbiert als `margin_x`/`margin_y`, sodass bei Maximize, Snap-Layouts (1/2, 1/3, 1/4) oder vertikalem Doppelklick keine halben Zellen angeschnitten werden.
  - **`Grid::resize()` gehärtet (`src/vt/vt.cpp`):** Zeilenkopie auf `min(old_rows_total, new_rows_total)` begrenzt (kein Vektor-Überlauf beim Verkleinern), `alt_lines_` beim Resize sauber erhalten, `view_top_` auf `[0, scrollback]` geclampt und Vollbild-Scrollregion (`region_bottom_ == rows_ - 1`) mitwachsend gemacht.
- **ConPTY-`exit`-Lifecycle (`src/pty/pty.{hpp,cpp}`, `src/ui/window.cpp`):**
  - `Pty::wait()` ruft nach `WaitForSingleObject(process_, INFINITE)` jetzt `close_console()` (`ClosePseudoConsole` + `input_write_` schließen) auf, *bevor* `reader_.join()` wartet — dadurch erhält `ReadFile` im Reader sofort EOF und `exit` schließt das Fenster ohne Hänger.
  - `Pty::write` / `Pty::resize` / `close_console` über `write_mutex_` thread-sicher serialisiert; `WM_DESTROY` setzt `hwnd_ = nullptr`.
- **Aufräumen:**
  - `src/vt/ansi.{hpp,cpp}` sowie ungenutztes `src/console/io.{hpp,cpp}` aus `CMakeLists.txt` und Repo entfernt.
  - Temporäre Gate-B-Diagnosesonden (`pty-chunk`, `pty-write`, `glyph-pack`, `grid-dump`) wieder entfernt.

## Akzeptanzkriterien
- [x] Resize ohne Artefakte/Crash (auch Maximize, Snap, Minimieren/Restore, schnell gezogen) — verifiziert in Log 9080; Resize-Logs (`wm_size`, `resize`, `swapchain resize`) danach hinter `log::trace` gelegt
- [x] Log bleibt klein (kein Poll-Spam) — Resize-Poll-Thread existiert in us_004 nicht mehr; temporäre Sonden entfernt; Resize-Logs hinter `log::trace`
- [x] Bug 001 → `done` (kein Poll-Thread mehr, `log.trace` Default `false`)
- [x] `src/vt/ansi.cpp` (+ `ansi.hpp`) **gelöscht** (inkl. ungenutztem `src/console/io.{hpp,cpp}`)
- [x] `log.trace`-Schalter in config.yml (Default `false`) → beendet die
      11.776-zeilige CSIK-Flut aus bug_001
- [x] **Gate C**: Resize/Maximize/Snap/Minimize + `exit` (34 ms bis Log-Ende) + sauberes Log-Ende in Log 9080 bestätigt
