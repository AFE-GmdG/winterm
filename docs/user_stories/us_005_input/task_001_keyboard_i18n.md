# Task 001 — Tastatur-Feinschliff, i18n & Fokus-Events

**Status:** `done` (Gate A, Log 25036) · **US:** [us_005](story.md)

## Ziel
Tastaturbehandlung unter Windows vollständig und layout-sicher (DE-QWERTZ,
Tottasten, `AltGr`, `Alt+<Taste>`) machen sowie `DECCKM` (Application Cursor Keys)
und Fokus-Events (`DECSET 1004`) unterstützen.

## Geplante Umsetzung
- **AltGr-Schutz (`src/ui/window.cpp`, `src/ui/keys.cpp`):**
  - Auf europäischen Layouts meldet Windows bei `AltGr` gleichzeitig
    `VK_CONTROL` + `VK_MENU` (`ctrl && alt`). `AltGr`-Eingaben (`@`, `€`, `{`,
    `[`, `]`, `}`, `\`, `|`, `~`, `²`, `³`, `µ`) dürfen nicht als `Alt`- oder
    `Ctrl`-Shortcut verschluckt werden, sondern laufen über `WM_CHAR`.
- **`Alt + <Taste>` (`WM_SYSKEYDOWN` / `WM_SYSCHAR`):**
  - Linkes `Alt + Zeichen` (ohne `AltGr`) sendet `ESC + <Zeichen>` (wichtig für
    `mc`, `bash`, `fzf`, `vim`).
  - `Alt+F4` (Fenster schließen) und `Alt+Space` (Systemmenü) bleiben an
    `DefWindowProcW` durchgereicht.
- **Fehlende Sondertasten (`src/ui/keys.cpp`):**
  - `Shift+Tab` → `ESC[Z`
  - `Ctrl+Space` → `0x00` (NUL, z. B. für Emacs/tmux-Markierung)
  - `DECCKM` (`Vt::app_cursor()`): Pfeiltasten senden im Application-Mode
    `ESC O A..D` statt `ESC [ A..D` (ohne Modifier).
- **Fokus-Events (`DECSET 1004`):**
  - `Vt` merkt sich Mode `1004` (`focus_reporting_`); `WM_SETFOCUS` /
    `WM_KILLFOCUS` in `window.cpp` senden bei aktivem Mode `ESC[I` bzw. `ESC[O`
    an `Pty`.

## Akzeptanzkriterien
- [ ] `Ctrl+C` (Abbruch) und `Ctrl+D` (EOF) funktionieren in PowerShell & SSH/WSL
- [ ] `AltGr`-Zeichen (`@`, `€`, `{`, `[`, `]`, `}`, `\`, `|`, `~`) und
      Tottasten (`^`, `´`) funktionieren fehlerfrei auf DE-QWERTZ
- [ ] `Alt+<Taste>` sendet `ESC+<Taste>`, `Alt+F4` schließt weiterhin das Fenster
- [ ] `Shift+Tab`, `Ctrl+Space` und `DECCKM` (`ESC O A..D`) funktionieren
- [ ] Fokus-Events (`1004`) senden `ESC[I` / `ESC[O` bei Fokuswechsel
