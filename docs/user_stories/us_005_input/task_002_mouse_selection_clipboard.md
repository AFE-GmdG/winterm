# Task 002 — Maus-Selektion & Zwischenablage (Linux-Verhalten)

**Status:** `done` (Gate A, Log 25036) · **US:** [us_005](story.md)

## Ziel
Linux-typisches Markieren, Kopieren und Einfügen per Maus sowie per
Tastatur (`Ctrl+Shift+C` / `Ctrl+Shift+V`) inkl. Bracketed Paste (`DECSET 2004`).

## Geplante Umsetzung
- **Pixel → Zelle (`src/ui/window.cpp`, `src/main.cpp`):**
  - Client-Mauskoordinaten `(x, y)` unter Berücksichtigung von `margin_x` /
    `margin_y` (zentrierter Margin aus us_004) und `cell_w` / `cell_h` auf
    `(col, row)` im sichtbaren Grid abbilden (geclampt auf `[0, cols-1]` /
    `[0, rows-1]`).
- **Links-Drag-Selektion:**
  - `WM_LBUTTONDOWN`: Startpunkt merken (`SetCapture`), **noch keine**
    Markierung aktivieren (Einzelklick hebt nur eine bestehende Markierung auf).
  - `WM_MOUSEMOVE` (bei gedrückter linker Taste): erst sobald sich der
    Mauszeiger über die Drag-Schwelle bzw. in eine andere Zelle bewegt, wird die
    Selektion aktiv (`active = true`).
  - `WM_LBUTTONUP`: `ReleaseCapture()`.
  - `WM_LBUTTONDBLCLK` (`CS_DBLCLKS`): Wort unter dem Cursor markieren;
    Dreifachklick: gesamte Zeile markieren.
- **Darstellung im `GridRenderer` (`src/render/grid_renderer.cpp`):**
  - Markierte Zellen werden optisch hervorgehoben (z. B. invertiert oder
    eigene Selektions-Hintergrundfarbe).
- **Rechtsklick (Copy / Paste) & Zwischenablage:**
  - **Wenn Markierung aktiv:** markierten Text (zeilenweise, ohne trailing
    Spaces, Wide-Fortsetzungszellen übersprungen) als `CF_UNICODETEXT` in die
    Windows-Zwischenablage kopieren und Markierung aufheben.
  - **Wenn nichts markiert:** Text (`CF_UNICODETEXT`) aus der Zwischenablage
    lesen, `\r\n` → `\r` normalisieren, nach UTF-8 konvertieren und an `Pty`
    senden.
  - **Bracketed Paste (`DECSET 2004`):** `Vt` trackt Mode `2004`; ist er aktiv,
    wird eingefügter Text in `\x1b[200~` ... `\x1b[201~` geklammert (auch
    mehrzeilige Pastes lösen in bash/pwsh/vim dann nicht sofort Enter aus).
- **Tastatur-Shortcuts:**
  - `Ctrl+Shift+C` (kopiert aktive Markierung) und `Ctrl+Shift+V` (fügt ein).

## Akzeptanzkriterien
- [ ] Einfacher Linksklick markiert **keine** einzelne Zelle (hebt bestehende
      Markierung auf)
- [ ] Links-Drag markiert exakt entlang der Zellen (inkl. zentriertem Margin);
      Doppelklick markiert Wort, Dreifachklick markiert Zeile
- [ ] Rechtsklick bei aktiver Markierung kopiert in die Zwischenablage und hebt
      die Markierung auf
- [ ] Rechtsklick ohne Markierung fügt Text aus der Zwischenablage ein (inkl.
      Bracketed Paste `2004`, falls aktiv)
- [ ] `Ctrl+Shift+C` / `Ctrl+Shift+V` funktionieren analog (Gate A mit Task 001)
