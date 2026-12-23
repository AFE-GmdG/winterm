# bug_009 — Fehlendes Negative-Caching, COM-Refcount-Leak & `[INFO]`-Log-Flut im Font-Fallback

**Status:** `done` · **Entdeckt:** `v1.0.2` (`notcurses-demo` / `uniblock`, Log `winterm-19156.log`)

## Symptom
1. Bei Unicode-Stresstests (z. B. `uniblock` in `notcurses-demo`) mit unbelegten Unicode-Codepoints (`U+0530`, `U+0557`, `U+0558` u. a.) wächst das reguläre Log ohne `log.trace` auf **3,5 MB** (43.353 Zeilen, davon 43.294 Zeilen aus `font-fallback:` und `MapCharacters`).
2. In jedem Render-Frame wiederholt der Render-Thread für jede sichtbare unbekannte Zelle die komplette Fallback-Kette (`GetGlyphIndices` → `IDWriteFontFallback::MapCharacters` → 6 kuratierte Fonts → linearer Scan über bis zu 300 System-Font-Familien) inkl. synchroner Log-Ausgabe.
3. Jedes erfolgreich aufgelöste Fallback-`IDWriteFontFace` leakt eine COM-Referenz.

## Ursache
In `src/render/text.cpp`:
1. `Text::fallback_face()` speicherte bei `!found` kein `fb_cache_[cp] = nullptr;`, und `Text::glyph()` gab `nullptr` zurück, ohne einen leeren Sentinel-Eintrag in `cache_`/`entries_` zu hinterlegen.
2. `CreateFontFace(&f)` liefert bereits Refcount `1`; an allen drei Erfolgsstellen in `Text::fallback_face()` wurde zusätzlich `f->AddRef()` aufgerufen, während `Text::shutdown()` nur einmal `Release()` auf `owned_faces_` aufruft.
3. `pack_glyph`, `MapCharacters` und der Per-Codepoint-Fallback-Erfolg loggten auf `[INFO]` statt `[TRACE]`.

## Fix
- `src/render/text.cpp`:
  - Negative-Caching in `Text::fallback_face()` (`fb_cache_[cp] = nullptr;`) und in `Text::glyph()` (leerer Sentinel `e.glyph = {}; e.face = nullptr;` im Cache).
  - Überflüssiges `f->AddRef()` an allen drei Stellen in `Text::fallback_face()` entfernt.
  - Per-Codepoint-Logs (`pack_glyph`, `MapCharacters`, `font-fallback: ... via ...`) auf `log::trace(...)` umgestellt.
