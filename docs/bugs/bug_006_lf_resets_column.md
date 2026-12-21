# bug_006 — `LF` (`\n`) setzt Cursor-Spalte auf `0` und verschiebt TUI-Dialoge

**Status:** `done` · **Entdeckt:** `v1.0.1` (Midnight Commander Copy-Dialog & `notcurses-demo`)

## Symptom
- Im Midnight Commander (`Copy`-Dialog) rutschen die obere rechte Ecke (`┐`) bzw. Zeilenenden an den linken Rand (`┌─ Copy ───┐` gebrochen), und in `notcurses-demo` entstehen horizontale Versätze.

## Ursache
In `Vt::feed()` (`src/vt/vt.cpp`) hat ein einzelnes `LF` (`\n`) nach `grid_.newline()` zusätzlich `grid_.set_cursor(0, grid_.cy())` ausgeführt. Unter `TERM=xterm-256color` gilt jedoch **`cud1=^J`**: Terminfo/ncurses/notcurses nutzen `\n` gezielt, um den Cursor **genau eine Zeile nach unten bei gleicher Spalte** zu bewegen (`LF` ≠ `CR+LF`).

## Fix
- `src/vt/vt.cpp`: `\n` (sowie `\x0B` VT und `\x0C` FF) ruft nur noch `grid_.newline()` auf und behält `cx`.
- `tests/test_vt.cpp`: CR+LF-Tests auf `\r\n` umgestellt und expliziten Test für `AB\nC` ergänzt.
