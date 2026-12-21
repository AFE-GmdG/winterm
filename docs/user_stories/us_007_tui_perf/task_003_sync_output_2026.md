# task_003 — Synchronized Output (`DECSET 2026`) & Event-Render-Loop

**Status:** `done` · **US:** [us_007](story.md)

## Ziel
- `Vt` wertet `CSI ? 2026 h` / `CSI ? 2026 l` aus (`sync_output()`).
- Render-Thread nutzt `std::condition_variable` statt `Sleep(8)`, führt ~2 ms PTY-Burst-Coalescing aus (bei User-Input sofortiges `urgent`-Wakeup) und wartet bei aktivem `sync_output()` bis `?2026l` (max. 100 ms Timeout).
