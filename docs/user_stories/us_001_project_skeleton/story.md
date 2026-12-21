# us_001 — Projekt-Skelett

**Status:** `review` · **Branch:** `us-001`

## Ziel
CMake-Projekt (Toolchain-File für mingw-Cross-Compile, Presets), src/-Layout,
Build läuft reproduzierbar aus WSL → lauffähige winterm.exe.

## Akzeptanzkriterien
- [x] `cmake --preset` baut ohne Fehler auf Windows x64
- [x] Smoke-Tests in tests/ bleiben integraler Build-Teil

## Tasks
- [x] [task_001_toolchain_file.md](task_001_toolchain_file.md) — Toolchain-File
- [x] [task_002_cmake_build.md](task_002_cmake_build.md) — CMake-Build + src/-Layout
- [x] [task_003_presets_docs.md](task_003_presets_docs.md) — Presets + Doku
