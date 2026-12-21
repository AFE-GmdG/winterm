# bug_002 — Glyphen-Atlas-Überlauf bei vielen Unicode-Zeichen

**Status:** `done` · **Entdeckt:** `v1.0.1` (`notcurses-demo`: `uniblock` → `mojibake`)

## Symptom
Nachdem viele verschiedene Unicode-Glyphen (z. B. Äthiopisch, Cherokee, CJK in `notcurses-demo` `uniblock`) gerendert wurden, fehlen in nachfolgenden Ansichten einzelne fette Buchstaben (`D`, `N`, `j`, `,`) sowie Emojis (leere Rahmen in `mojibake`).

## Ursache
Der Glyphen-Atlas in `src/render/text.cpp` wächst bis `kAtlasMax = 2048` (`2048×2048` BGRA8). Sobald der Atlas voll ist, schlagen alle weiteren `alloc_atlas_rect()`-Aufrufe fehl; neue Glyphen und Cluster können nicht mehr gepackt werden.

## Plan
- Bei vollem Atlas (`2048×2048`) eine kontrollierte **Atlas-Eviction** (Atlas + `entries_`/`cache_`/`cluster_cache_`/`ascii_cache_` zurücksetzen) durchführen.
- Einen `atlas_generation`-Zähler in `Text` einführen und im `GridRenderer` prüfen, sodass bei Generation-Wechsel `row_cache_` invalidiert wird und nur die aktuell sichtbaren Glyphen neu in den frischen Atlas gepackt werden.
