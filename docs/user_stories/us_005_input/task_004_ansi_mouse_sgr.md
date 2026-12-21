# Task 004 — ANSI-Maus-Reporting (SGR 1006) für `mc` & `tmux`

**Status:** `done` (Gate B) · **US:** [us_005](story.md)

## Ziel
Mausereignisse (Klick, Release, Drag, Mausrad) im SGR-1006-Format an TUI-Apps
weiterleiten, sodass insbesondere **Midnight Commander (`mc`)** und **`tmux`**
über SSH oder WSL voll per Maus bedienbar sind — inklusive `Shift`-Override für
lokales Markieren/Copy/Paste.

## Geplante Umsetzung
- **VT-Maus-Modes (`src/vt/vt.{hpp,cpp}`):**
  - `DECSET`/`DECRST` für `1000` (Normal/Click), `1002` (Button-Motion/Drag),
    `1003` (Any-Motion) und `1006` (SGR-Extended-Coordinates) in `Vt` parsen und
    per Accessor abfragbar machen.
- **SGR-1006-Encoding (`src/ui/keys.{hpp,cpp}` oder `src/ui/mouse.{hpp,cpp}`):**
  - Koordinaten 1-basiert (`col + 1`, `row + 1`) aus Pixelposition minus
    `margin_x`/`margin_y`.
  - Button-Codes: Links=`0`, Mitte=`1`, Rechts=`2`, WheelUp=`64`,
    WheelDown=`65`; Motion-Bit `+32` bei Drag/Move; Modifier-Bits (`Shift +4`,
    `Alt +8`, `Ctrl +16`).
  - Format: `ESC[<btn;col;rowM` bei Press/Wheel/Motion, `ESC[<btn;col;rowm` bei
    Release.
- **Routing & `Shift`-Override (`src/main.cpp`):**
  - Ist App-Maus-Reporting aktiv (`1000`/`1002`/`1003`) **und** `Shift` *nicht*
    gedrückt: Mausklicks, Drag (`1002`/`1003`) und Mausrad (`64`/`65` mit
    Zell-Koordinaten `(col, row)` für `tmux`-Pane-Scrollback!) gehen als
    SGR-1006-Sequenz an `Pty`.
  - Ist `Shift` gedrückt (oder kein Maus-Reporting aktiv): lokales Linux-Verhalten
    (Markieren/Copy/Paste/Scrollback) greift.

## Akzeptanzkriterien
- [ ] **Midnight Commander (`mc`)** über SSH/WSL: Mausklicks auf Dateien,
      Menüleiste und Buttons sowie Mausrad in Dateilisten funktionieren
- [ ] **`tmux`** (`set -g mouse on`) über SSH/WSL: Pane-Fokus per Klick,
      Trennlinien per Drag verschieben, Mausrad scrollt genau das Pane unter dem
      Mauszeiger
- [ ] **`Shift` + Maus** erzwingt auch in `mc`/`tmux` jederzeit lokales
      Markieren, Kopieren (Rechtsklick) und Einfügen
