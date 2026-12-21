# Task 003 — Scrollback-Navigation

**Status:** `done` (Gate B) · **US:** [us_005](story.md)

## Ziel
Durch den vorhandenen Scrollback-Puffer (`Grid::scrollback_used()`) per Mausrad
und Tastatur blättern können, solange kein Alt-Screen / App-Maus-Reporting aktiv
ist.

## Geplante Umsetzung
- **Scroll-Offset (`src/vt/vt.{hpp,cpp}`, `src/render/grid_renderer.cpp`):**
  - `view_offset` (`0` = aktueller unterer Rand, `> 0` = Zeilen nach oben in den
    Scrollback verschoben, geclampt auf `[0, grid.scrollback_used()]`).
  - `GridRenderer::render()` liest die sichtbaren Zeilen relativ zu
    `view_top - view_offset`; Cursor wird nur gezeichnet, wenn `view_offset == 0`.
  - Aktive Maus-Selektion berücksichtigt `view_offset` korrekt (absolute
    Pufferzeile statt nur View-Zeile).
- **Eingabe-Trigger (`src/ui/window.cpp`, `src/main.cpp`):**
  - `WM_MOUSEWHEEL` (wenn App-Maus-Reporting *nicht* aktiv bzw. `Shift`
    gedrückt): blättert um z. B. 3 Zeilen pro Raster (`WHEEL_DELTA`).
  - `Shift+Bild↑` / `Shift+Bild↓`: blättert seitenweise (`rows - 1`) bzw.
    `Shift+Pos1`/`Shift+Ende` an Anfang/Ende.
  - Bei normaler Tastatureingabe an die Shell springt `view_offset` automatisch
    auf `0` zurück.

## Akzeptanzkriterien
- [ ] Mausrad scrollt flüssig in den Scrollback und zurück (in normaler Shell)
- [ ] `Shift+Bild↑` / `Shift+Bild↓` blättern seitenweise
- [ ] Tastatureingabe springt automatisch an den aktuellen Prompt (`view_offset = 0`)
- [ ] Alt-Screen (`vim`, `mc`, `tmux`) bleibt vom lokalen Scrollback unberührt
