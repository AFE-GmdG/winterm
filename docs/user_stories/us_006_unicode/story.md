# us_006 — Volle Unicode-Unterstützung

**Status:** `done` · **Branch:** `us-006`

## Ziel
Vollständige Unicode-Unterstützung für `winterm`: exakte
East-Asian-Width-Tabelle (UAX #11), proportionale Wide-Glyphen ohne
horizontale Verzerrung, Combining Marks & Graphem-Cluster (UAX #29:
Akzente, Variation Selectors, Hautfarben-Modifier, Flaggen, ZWJ-Emojis),
DirectWrite Cluster-Shaping & Farb-Emojis (COLR/CPAL), optionale
Font-Ligaturen (`font.ligatures: true`, z. B. Fira Code) sowie eine
umfassende Unicode-Testsuite.

## Entscheidungen & Vereinbarungen (2026-12-20, Kickoff mit Andreas)

- **User-Gates (2 Stück):**
  - **Gate A** = Task 001 + 002: Exakte UAX-#11-Breitentabelle, proportionale
    zentrierte Wide-Glyphen (`こんいちは`, `日本語`), Zero-Allocation
    Graphem-Cluster-Speicherung im `Grid` inkl. Copy-Paste (`é`, `🇩🇪`,
    `👍🏾`, `👨‍👩‍👧‍👦`).
  - **Gate B** = Task 003 + 004 + 005: DirectWrite Cluster-Shaping &
    Farb-Emojis (COLR/CPAL), Font-Ligaturen (`font.ligatures: true`) und
    Unicode-Testsuite (`tests/test_unicode.cpp`).

## Akzeptanzkriterien
- [x] Proportionale Wide-Glyphen (CJK, Hiragana/Katakana, Emojis zentriert in
      2 Zellen, nicht auf `2 * cw` gestreckt) + exakte UAX-#11-Breitentabelle
- [x] Graphem-Cluster (UAX #29): Combining Marks (`é`), VS15/VS16 (`☀️`),
      Skin-Tone-Modifier (`👍🏾`), Flaggen (`🇩🇪`), ZWJ-Emojis (`👨‍👩‍👧‍👦`) belegen
      exakt 1 bzw. 2 Zellen und bleiben bei Selektion/Copy-Paste erhalten
- [x] Farb-Emojis (COLR/CPAL / RGBA-Atlas) & Multi-Codepoint-Cluster-Shaping
- [x] Font-Ligaturen (`font.ligatures: true`, z. B. Fira Code `->`, `!=`, `===`)
- [x] Unit-Tests (`tests/test_unicode.cpp`) & Verifikation auf Windows

## Tasks
- [x] [task_001_wide_eaw.md](task_001_wide_eaw.md) — Wide-Glyph-Proportionen & East-Asian-Width (UAX #11)
- [x] [task_002_grapheme_clusters.md](task_002_grapheme_clusters.md) — Combining Marks & Graphem-Cluster (UAX #29)
- [x] [task_003_dwrite_shaping_color_emoji.md](task_003_dwrite_shaping_color_emoji.md) — DirectWrite Cluster-Shaping & Farb-Emojis (COLR/CPAL)
- [x] [task_004_font_ligatures.md](task_004_font_ligatures.md) — Font-Ligaturen (`font.ligatures: true`, z. B. Fira Code)
- [x] [task_005_unicode_tests.md](task_005_unicode_tests.md) — Unicode-Testsuite (`tests/test_unicode.cpp`) & Windows-Verifikation
