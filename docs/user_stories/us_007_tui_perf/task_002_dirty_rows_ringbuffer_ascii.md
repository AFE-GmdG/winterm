# task_002 — O(1) Ring-Buffer, Dirty-Rows, Zeilen-Vertex-Cache & ASCII-Cache

**Status:** `done` · **US:** [us_007](story.md)

## Ziel
- `vt::Grid` nutzt `ring_head_` für O(1)-Scrollback ohne `erase`/`insert` sowie `dirty_rows_` für zeilenweises Inkremental-Tracking.
- `GridRenderer` cached Vertices pro Zeile (`row_cache_`) und kopiert unveränderte Zeilen per `memcpy`.
- `Text::glyph()` nutzt einen direkten `ascii_cache_[4][128]` für O(1)-ASCII-Lookups.
