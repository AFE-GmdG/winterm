# Task 001 — Toolchain-File für mingw-w64 Cross-Compile

**Status:** `done` · **US:** [us_001](story.md)

## Ziel
CMake-Toolchain-File (`cmake/mingw-w64-x86_64.toolchain.cmake`), das den in
`~/opt/mingw` extrahierten GCC-13.2/mingw-w64-Toolset anspricht (System `Windows`,
Prozessor `x86_64`, Compiler-Pfade als Variablen überschreibbar).

## Akzeptanzkriterien
- [x] `cmake --preset` findet Compiler ohne manuelle Angaben
- [x] Pfade über `MINGW_ROOT`-Cache-Variable override-bar
