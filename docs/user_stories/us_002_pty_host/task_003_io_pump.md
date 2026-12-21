# Task 003 — I/O-Pump

**Status:** `done` · **US:** [us_002](story.md)

## Ziel
Input→PTY (ReadFile-Thread, VT-Input-Mode) und PTY-Output→Callback→Konsole
(ReadFile-Thread, UTF-16). Shutdown via CancelSynchronousIo / Pipe-Broken.

## Akzeptanzkriterien
- [x] Interaktives Echo (typtest) funktioniert
- [x] Sauberer Exit bei Shell-Ende
