# Task 002 — Combining Marks & Graphem-Cluster (UAX #29)

**Status:** `done` (Gate A) · **US:** [us_006](story.md)

## Ziel
Mehrere Codepoints desselben Graphem-Clusters (Combining Marks, Variation
Selectors `VS15`/`VS16`, Hautfarben-Modifier, Regional-Indicator-Flaggen,
ZWJ-Sequenzen wie `👨‍👩‍👧‍👦`) in **einer** Grid-Zelle speichern, ohne
Heap-Allokation für normale 1-Codepoint-Zellen.

## Umsetzung (2026-12-20)
- `src/vt/vt.hpp`: `Cell` erweitert um `bool wide_cont`, `uint8_t extra_len`,
  `uint32_t extra[6]` (Zero-Allocation-Fastpath).
- `src/vt/vt.cpp`: `Vt::put_codepoint()` hängt Combining Marks, `VS15`/`VS16`
  (inkl. Upgrade von schmal auf Wide bei `VS16`), Fitzpatrick Skin-Tones,
  2. Regional Indicator (Flaggen-Paar) und `ZWJ`-Folgen an `(last_cy_, last_cx_)`
  an. `Grid::line_text_abs()` und `extract_selection_utf8()` in `main.cpp`
  überspringen `wide_cont` und geben alle Cluster-Codepoints als UTF-8 aus.

## Akzeptanzkriterien
- [x] Combining Marks (`é`), `VS16`, Skin-Tone (`👍🏾`), Flagge (`🇩🇪`) und
      ZWJ-Familie (`👨‍👩‍👧‍👦`) belegen im Grid exakt 1 bzw. 2 Zellen
- [ ] Selektion + Copy-Paste erhält den vollständigen Graphem-Cluster
      (Gate-A-Verifikation)
