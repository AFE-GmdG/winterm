# Task 003 — DirectWrite Cluster-Shaping & Farb-Emojis (COLR/CPAL)

**Status:** `done` (Gate B) · **US:** [us_006](story.md)

## Ziel
Multi-Codepoint-Cluster (`é`, `👍🏾`, `🇩🇪`, `👨‍👩‍👧‍👦`) über DirectWrite
shapingfähig machen und Farb-Emojis (COLR/CPAL) als echtes RGBA im BGRA8-Atlas
darstellen.

## Geplante Umsetzung
- `src/render/text.{hpp,cpp}`: Cluster-Lookup (`cluster_key` / Hash über
  `cp + extra`), Shaping über `IDWriteTextAnalyzer` / `IDWriteTextLayout` +
  `IDWriteFactory2::TranslateColorGlyphRun` für COLR/CPAL-Farblayer.
- `src/render/grid_renderer.cpp`: Pixel-Shader unterscheidet zwischen
  Monochrom-Alpha-Glyphen (mit `fg` eingefärbt) und vor-eingefärbten
  RGBA-Farb-Glyphen.

## Akzeptanzkriterien
- [x] `é` (NFD) rendert als `e` mit Akzent; `🚀`, `☀️`, `👍🏾`, `🇩🇪`, `👨‍👩‍👧‍👦`
      erscheinen farbig und zusammengesetzt
