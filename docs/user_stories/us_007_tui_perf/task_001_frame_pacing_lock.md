# task_001 — Lock-Entkopplung, Frame-Pacing, Coalescing & 64-KB-PTY-Puffer

**Status:** `done` · **US:** [us_007](story.md)

## Ziel
- `vt_mutex` nur noch für `GridRenderer::build_frame()` halten; `present_frame()` (inkl. `Present(1, 0)`) läuft ohne Lock.
- `DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT` mit `SetMaximumFrameLatency(1)` (inkl. Fallback ohne Flag) in `D3d`.
- `Pty`-Reader-Puffer auf 64 KB erhöhen und Trace-Hex-Formatierung mit `log::trace_enabled()` überspringen.
