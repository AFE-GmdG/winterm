# bug_008 — Unterstrichene Leerzeichen in Vim/TUIs durch fehlinterpretierte CSI-Sequenzen (`\x1B[?4m`, `\x1B[>4;2m`, `\x1B[0%m`)

**Status:** `done` · **Entdeckt:** `v1.0.2` (`vim` in WSL, Log `winterm-26588.log`)

## Symptom
Beim Starten von `vim` (oder anderen TUIs) erscheinen im oberen Bereich blaue unterstrichene Leerzeichen über die gesamte Zeilenbreite. Markieren oder Überfahren mit der Maus ändert nichts; erst ein Terminal-Resize (bzw. ein vollständiges Neuzeichnen) lässt sie verschwinden.

## Ursache
In `Vt::csi_dispatch()` (`src/vt/vt.cpp`) wurden CSI-Private-Prefixe (`?`, `>`, `<`, `=`) und Intermediate-Bytes (`%`, `$`, …) bei SGR (`CSI ... m`) und den meisten anderen CSI-Befehlen nicht geprüft:
1. `vim` sendet beim Start u. a. `\x1B[>4;2m` (XTMODKEYS), `\x1B[0%m` und `\x1B[?4m` (XTQMODKEYS, im Trace-Log `winterm-26588.log` in `pty-chunk[21]`).
2. `Vt::csi_dispatch()` übersprang das `?` beim Parameter-Parsen und reichte `4` an `Grid::apply_sgr(4)` weiter → `attr_.underline = true`.
3. Alle direkt danach gezeichneten `~`-Zeilen und `ECH`-/`EL`-Leerzeichen (`CSI 50 X`, `CSI K`) erhielten `underline = true`, bis später ein `\x1B[m` das Attribut wieder zurücksetzte.
4. Analog fehlte das Prefix-/Intermediate-Gating bei weiteren CSI-Sequenzen (z. B. `CSI ? u` / `CSI > 1 u` vs. `CSI u`, `CSI ? ... S` vs. `CSI S`, `CSI > c` für DA2) sowie die saubere Trennung von SGR-Subparametern (`4:3`, `38:2::r:g:b`) und SGR `58` (Underline-Farbe, die fälschlich `fg` überschrieb).

## Fix
- `src/vt/vt.hpp` / `src/vt/vt.cpp`:
  - Führende Private-Prefixe (`<`, `=`, `>`, `?`) und Intermediate-Bytes in `Vt::csi_dispatch()` sauber trennen; ungültige CSI-Sequenzen (Parameter nach Intermediate oder Private-Byte mitten in Parametern) verwerfen.
  - SGR (`'m'`) und Standard-CSI-Befehle (`A`–`H`, `f`, `L`, `M`, `P`, `S`, `T`, `X`, `b`, `d`, `r`, `s`, `u`) strikt auf Standard-CSI ohne Private-Prefix/Intermediate gaten (DECSED/DECSEL `CSI ? J/K`, DECSET/DECRST `CSI ? h/l`, DECRQM `CSI ? $ p`, DSR/DECXCPR `n` und DA1/DA2 `c` bleiben gezielt erlaubt).
  - `pending_sgr_`/`pending_parts_` entfernt (kein Leak über CSI-Grenzen hinweg); SGR-Subparameter (`4:0`..`4:5`, `38:5:n`, `38:2::r:g:b`) lokal verarbeitet und SGR `58` ignoriert statt `fg` zu überschreiben.
- `tests/test_vt.cpp`: Unit-Tests für die Vim-Repro (`\x1B[>4;2m\x1B[0%m\x1B[?4m`), Private-/Intermediate-Gating, DA2 und SGR-Subparameter ergänzt.
