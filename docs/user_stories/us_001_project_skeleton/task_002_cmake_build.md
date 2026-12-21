# Task 002 — CMake-Build mit src/-Layout und Smoke-Tests

**Status:** `done` · **US:** [us_001](story.md)

## Ziel
Top-CMakeLists (Projekt `winterm`, C++20), `src/main.cpp` als lauffähiges
Skelett (Banner mit Version + Unicode), Tests als CMake-Ziele.

## Akzeptanzkriterien
- [x] `ninja`-Build aus WSL erzeugt `winterm.exe` (PE32+ x64, statisch)
- [x] Flags `_WIN32_WINNT`/`NTDDI_VERSION` (ConPTY) zentral gesetzt
- [x] `tests/` kompiliert als separate Ziele
