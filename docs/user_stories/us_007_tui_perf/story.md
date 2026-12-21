# us_007 — TUI-Performance

**Status:** `done` · **Branch:** `us-007`

## Ziel
Maximale TUI- und Scroll-Performance ohne Tearing:
- **Lock-Entkopplung & Frame-Pacing:** `vt_mutex` nur für `build_frame` halten, `flush` + `present` ohne Lock; `DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT` (`MaxLatency = 1`); Event-basiertes Wakeup (`condition_variable`) + PTY-Burst-Coalescing (~2 ms) statt `Sleep(8)`; 64-KB-PTY-Puffer.
- **Inkrementelles Rendering & O(1) Ring-Buffer:** O(1) Ring-Buffer im `vt::Grid` (kein `erase`/`insert` beim Scrollen), Dirty-Row-Tracking, Zeilen-Vertex-Cache im `GridRenderer` und direkter O(1)-ASCII-Cache in `Text::glyph()`.
- **Synchronized Output (`DECSET 2026`):** `CSI ? 2026 h/l` für flackerfreie TUI-Redraws (`vim`, `mc`, `htop`, `tmux`) mit ~100-ms-Safety-Timeout.
- **Benchmark & Unit-Tests:** Messbare VT-/TUI-Benchmarks (`tests/bench_tui.cpp`) sowie Unit-Tests für Ring-Buffer, Dirty-Rows und `DECSET 2026`.

## Akzeptanzkriterien
- [x] `vt_mutex` blockiert den PTY-Thread während `Present(1, 0)` nicht mehr; Render-Loop läuft event-basiert (`condition_variable`) + `FRAME_LATENCY_WAITABLE_OBJECT`
- [x] `vt::Grid` scrollt in O(1) (Ring-Buffer) und markiert geänderte Zeilen (`dirty_rows_`); `GridRenderer` baut nur geänderte Zeilen neu; `Text::glyph()` nutzt O(1)-ASCII-Cache
- [x] `DECSET 2026` (`?2026h` / `?2026l`) wird unterstützt inkl. Timeout
- [x] `test_vt.exe` (inkl. Ring-Buffer, Dirty-Rows, `DECSET 2026`) und `bench_tui.exe` laufen erfolgreich

## Tasks
- [x] [task_001_frame_pacing_lock.md](task_001_frame_pacing_lock.md) — Lock-Entkopplung, Frame-Pacing, Coalescing & 64-KB-PTY-Puffer
- [x] [task_002_dirty_rows_ringbuffer_ascii.md](task_002_dirty_rows_ringbuffer_ascii.md) — O(1) Ring-Buffer, Dirty-Rows, Zeilen-Vertex-Cache & ASCII-Cache
- [x] [task_003_sync_output_2026.md](task_003_sync_output_2026.md) — Synchronized Output (`DECSET 2026`) & Event-Render-Loop
- [x] [task_004_benchmark_tests.md](task_004_benchmark_tests.md) — Performance-Benchmark (`bench_tui.cpp`) & Unit-Tests
