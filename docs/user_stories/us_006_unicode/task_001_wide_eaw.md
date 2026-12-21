# Task 001 — Wide-Glyph-Proportionen & East-Asian-Width (UAX #11)

**Status:** `done` (Gate A) · **US:** [us_006](story.md)

## Ziel
Die grobe Wide-Heuristik in `vt.cpp` durch eine exakte UAX-#11-Breitentabelle
(inkl. Fullwidth, Wide und Emoji-Presentation) ersetzen und Wide-Glyphen im
`GridRenderer` proportional in ihrer 2-Zellen-Box zentrieren statt sie auf
`2 * cw` zu strecken.

## Umsetzung (2026-12-20)
- `src/unicode/unicode.{hpp,cpp}`: Sortierte `Range{lo, hi}`-Tabellen mit
  Binärsuche für `char_width(uint32_t cp)` (`0` = Control/Combining/Format/VS,
  `2` = UAX #11 Wide/Fullwidth + Emoji Presentation, `1` = Standard).
- `src/render/grid_renderer.cpp`: Wide-Glyphen werden mit ihrer echten
  Glyphenbreite `gw = min(g->w, 2 * cw)` horizontal in der 2-Zellen-Box
  zentriert (`x + (2 * cw - gw) * 0.5f`); `wide_cont`-Zellen zeichnen
  Hintergrund/Selektion/Unterstrich normal, aber keine zweite Glyphe.

## Akzeptanzkriterien
- [x] `unicode::char_width()` deckt UAX #11 (CJK, Hangul, Fullwidth, Emoji)
      sowie Zero-Width-Kategorien exakt ab
- [ ] `こんいちは` / `日本語` und Emojis werden proportional (nicht
      horizontal verzerrt) in 2 Zellen dargestellt (Gate-A-Verifikation)
