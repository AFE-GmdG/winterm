# us_005 — Input: Tastatur, Maus (Linux & ANSI SGR 1006), IME-Basics

**Status:** `done` · **Branch:** `us-005`

## Ziel
Vollständiger Tastatur- und Maus-Input für `winterm`: i18n-/AltGr-feste
Tastaturbehandlung (`Alt+<Taste>`, `DECCKM`, `Ctrl+Space`, `Shift+Tab`,
Fokus-Events `1004`), Linux-typisches Mausverhalten (Links-Drag-Markieren ohne
Einzelklick-Selektion, Rechtsklick Copy/Paste inkl. Bracketed Paste `2004`),
Scrollback-Navigation, ANSI-Maus-Reporting (`SGR 1006` für `mc` und `tmux` über
SSH/WSL inkl. `Shift`-Override) sowie IME-Grundgerüst.

## Entscheidungen & Vereinbarungen (2026-12-20, Kickoff mit Andreas)

- **User-Gates (2 Stück):**
  - **Gate A** = Task 001 + 002: Tastatur/i18n (`Ctrl+C`/`Ctrl+D`, AltGr
    `@€{}\[]|~`, `Alt+<Taste>`), Links-Drag-Markieren (Einzelklick markiert
    nicht), Rechtsklick Copy/Paste + `Ctrl+Shift+C/V`.
  - **Gate B** = Task 003 + 004 + 005: Scrollback-Navigation (Mausrad +
    `Shift+PgUp/PgDn`), ANSI-Maus `SGR 1006` in `mc` & `tmux` (über SSH/WSL,
    inkl. Pane-Mausrad & `Shift`+Maus-Override), IME-Positionierung +
    Unit-Tests.
- **Linux-Maus-Konvention:**
  - Linke Maustaste: **Drag** markiert; ein **einfacher Klick markiert nicht**
    (hebt lediglich eine bestehende Markierung auf). Doppelklick markiert das
    Wort, Dreifachklick die Zeile.
  - Rechte Maustaste: bei aktiver Markierung → in die Zwischenablage kopieren
    (`CF_UNICODETEXT`) + Markierung aufheben; ohne Markierung → Text aus der
    Zwischenablage einfügen (inkl. Bracketed Paste `2004`).
  - Bei aktivem App-Maus-Reporting (`mc`/`tmux`): **`Shift` + Maus** umgeht das
    App-Reporting und erzwingt lokales Markieren/Copy/Paste.
- **Internationalisierung / Windows-Layouts:**
  - `AltGr` (unter Windows `Ctrl+Alt` bzw. `VK_RMENU`) darf auf DE-/EU-Layouts
    niemals als `Ctrl`- oder `Alt`-Shortcut abgefangen werden; druckbare
    Zeichen und Tottasten (`^`, `´`, `` ` ``) laufen sauber über `WM_CHAR`.

## Akzeptanzkriterien
- [x] Tastatur/i18n: `Ctrl+C`/`Ctrl+D`, `AltGr` (`@€{}\[]|~`), `Alt+<Taste>`,
      `Shift+Tab`, `Ctrl+Space`, `DECCKM`, Fokus-Events (`1004`)
- [x] Linux-Maus: Links-Drag markiert (Einzelklick markiert nicht),
      Doppel-/Dreifachklick; Rechtsklick Copy bzw. Paste (inkl. Bracketed Paste
      `2004`); `Ctrl+Shift+C/V`
- [x] Scrollback-Navigation: Mausrad + `Shift+Bild↑/↓`, Auto-Snap nach unten
      bei Eingabe
- [x] ANSI-Maus (`SGR 1006` + `X10`): `mc` (Klicks, Menüs, Mausrad, `F10`) & `tmux`
      über SSH/WSL; `Shift` + Maus erzwingt lokales Markieren/Copy/Paste
- [x] IME-Basics: Verifikation mit **Japanisch (Microsoft-IME)**
      (Kandidatenfenster an Cursor-Zelle, Commit ohne Doppelzeichen,
      `Esc`-Abbruch, `Win+Leertaste`-Rückwechsel auf DEU) + Unit-Tests
      (`tests/test_input.cpp`)

## Tasks
- [x] [task_001_keyboard_i18n.md](task_001_keyboard_i18n.md) — Tastatur-Feinschliff, i18n & Fokus-Events
- [x] [task_002_mouse_selection_clipboard.md](task_002_mouse_selection_clipboard.md) — Maus-Selektion & Zwischenablage (Linux-Verhalten)
- [x] [task_003_scrollback_navigation.md](task_003_scrollback_navigation.md) — Scrollback-Navigation
- [x] [task_004_ansi_mouse_sgr.md](task_004_ansi_mouse_sgr.md) — ANSI-Maus-Reporting (SGR 1006) für `mc` & `tmux`
- [x] [task_005_ime_tests.md](task_005_ime_tests.md) — IME-Grundgerüst & Unit-Tests
