# Task 005 — IME-Grundgerüst & Unit-Tests

**Status:** `done` (Gate B) · **US:** [us_005](story.md)

## Ziel
Windows-IME-Kandidatenfenster an der Terminal-Cursor-Position verankern
(`WM_IME_STARTCOMPOSITION` / `WM_IME_COMPOSITION`) und automatisierte Unit-Tests
für die Input-Logik anlegen.

## Geplante Umsetzung
- **IME-Basics (`src/ui/window.cpp`, `CMakeLists.txt`):**
  - `imm32` gegen `winterm` linken.
  - `WM_IME_STARTCOMPOSITION`: über `ImmGetContext` / `ImmSetCompositionWindow`
    (`CFS_POINT`) und `ImmSetCandidateWindow` (`CFS_CANDIDATEPOS` /
    `CFS_EXCLUDE`) die Pixel-Position der aktuellen Cursor-Zelle (inkl.
    `margin_x`/`margin_y`) setzen, damit Emoji-Panel (`Win+.`) und japanische
    Kanji-Kandidatenliste direkt an der Cursor-Zelle erscheinen.
  - `WM_IME_COMPOSITION`: bei `GCS_RESULTSTR` den fertigen UTF-16-String via
    `ImmGetCompositionStringW` auslesen, als UTF-8 an `Pty` senden und `0`
    zurückgeben (damit `DefWindowProcW` keine doppelten `WM_CHAR`-Events
    erzeugt).
- **Unit-Tests (`tests/test_input.cpp`, `tests/CMakeLists.txt`):**
  - `key_to_vt`: Normal-Pfeile vs. `DECCKM`, `Alt+Taste`, `Shift+Tab`,
    `Ctrl+Space`, F1–F12 mit/ohne Modifier.
  - SGR-1006-Maus-Encoding: Press, Release, Drag (`+32`), Mausrad (`64`/`65`),
    Modifier-Bits, 1-basierte Koordinaten.
  - Bracketed-Paste-Wrapping (`2004` an/aus) & `Vt`-Mode-Parsing
    (`1000`/`1002`/`1003`/`1004`/`1006`/`2004`).
  - IME UTF-16→UTF-8 Commit-Konvertierung (`こんにちは`, `日本語`,
    Surrogate-Paar Emoji `🚀`).

## Manuelle IME-Testfälle (Japanisch Microsoft-IME)
1. **Layout-Wechsel (`Win+Leertaste`):** DEU → Japanisch (Microsoft-IME,
   Hiragana `あ`).
2. **Komposition & Kandidatenfenster-Position:** `nihongo` tippen →
   `Leertaste` drücken → Kandidatenliste erscheint direkt unter/an der
   aktuellen Cursor-Zelle (nicht bei `(0,0)`).
3. **Commit ohne Doppelzeichen:** `Enter` bestätigt `日本語` → erscheint
   genau einmal als Wide-Zeichen im Terminal (keine doppelte Ausgabe über
   `WM_CHAR`).
4. **Abbruch mit `Esc`:** `konnichiwa` tippen → `Esc` bricht Komposition sauber
   ab, es wird nichts an die Shell gesendet.
5. **Rückwechsel auf DEU (`Win+Leertaste`):** `AltGr`-Zeichen (`@`, `€`, `\`,
   `|`) und Umlaute (`äöüß`) funktionieren sofort wieder normal.
6. **Emoji-Panel (`Win+.`):** Emoji einfügen → Surrogate-Paar wird sauber als
   4-Byte-UTF-8 gesendet.

## Akzeptanzkriterien
- [ ] Alle 6 manuellen Testfälle mit **Japanisch (Microsoft-IME)** &
      Emoji-Panel (`Win+.`) bestanden (Position am Cursor, kein Doppelzeichen,
      `Esc`-Abbruch, `Win+Leertaste`-Rückwechsel)
- [ ] `test_input.exe` kompiliert und besteht alle Testfälle (`PASS`)
- [ ] **Gate B** (mit Task 003 + 004): Scrollback, `mc` + `tmux` (SSH/WSL),
      IME & Unit-Tests auf Windows verifiziert
