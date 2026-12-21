# Task 005 — Unicode-Testsuite (`tests/test_unicode.cpp`) & Windows-Verifikation

**Status:** `done` (Gate B) · **US:** [us_006](story.md)

## Ziel
Dedizierte Unit-Test-Suite `tests/test_unicode.cpp` für UAX-#11-Breiten,
Graphem-Cluster-Regeln, Cluster-Copy/Paste und abschließende Windows-Verifikation
(**Gate B**).

## Geplante Umsetzung
- `tests/test_unicode.cpp` + `tests/CMakeLists.txt`: Umfassende Testfälle für
  `char_width()`, NFD/NFC, Combining Marks, Variation Selectors, Regional
  Indicators, Skin-Tone-Modifier, ZWJ-Sequenzen und Zeilen-Truncation.
- Windows-Verifikation (Gate B): `こんいちは`/`日本語`, NFD-Akzente,
  Farb-Emojis (`🚀 ☀️ 🇩🇪 👍🏾 👨‍👩‍👧‍👦`), Box-Drawing (`┌─┐│└─┘`) und Ligaturen.

## Akzeptanzkriterien
- [x] `test_unicode.exe` kompiliert und besteht alle Testfälle (`PASS`)
- [x] **Gate B**: Windows-Verifikation (Cluster-Shaping, Farb-Emojis,
      Ligaturen, Box-Drawing) bestanden
