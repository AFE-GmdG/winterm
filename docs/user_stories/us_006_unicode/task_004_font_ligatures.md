# Task 004 — Font-Ligaturen (`font.ligatures: true`, z. B. Fira Code)

**Status:** `done` (Gate B) · **US:** [us_006](story.md)

## Ziel
Programmier-Ligaturen (`->`, `!=`, `===`, `=>`, `<=`) unterstützen, wenn
`font.ligatures: true` in `config.yml` aktiviert ist — ohne Zellgeometrie
oder Cursor-Positionierung zu stören.

## Geplante Umsetzung
- `src/render/text.{hpp,cpp}` / `src/render/grid_renderer.cpp`: Zeilenweises
  Run-Shaping mit `DWRITE_FONT_FEATURE_TAG_STANDARD_LIGATURES` (`'liga'`) /
  `'calt'` über aufeinanderfolgende Zellen gleicher Attribute, sobald
  `font.ligatures` aktiv ist.

## Akzeptanzkriterien
- [x] Mit `font.ligatures: true` (z. B. Fira Code) rendern `->`, `!=`, `===`
      als Ligaturen; mit `false` bleiben Einzelglyphen aktiv
