# task_001 — App-Icon & Windows-Ressourcen (`VS_VERSION_INFO`)

**Status:** `done` · **US:** [us_008](story.md)

## Ziel
Multiresolution-Icon (`resources/winterm.ico`) und `VS_VERSION_INFO`-Metadaten (inkl. `LegalCopyright: "Copyright ©2026 Andreas Friedel / Gemini Neon"` und automatischer Version aus `CMakeLists.txt`) über `resources/winterm.rc.in` in `winterm.exe` einbetten sowie im Win32-Fenster (`WNDCLASSEXW::hIcon`/`hIconSm`) laden.

## Akzeptanzkriterien
- [x] `winterm.exe` zeigt das Icon im Explorer, auf Desktop-Shortcuts, in der Taskleiste und in der Titelleiste
- [x] Explorer → Eigenschaften → Details zeigt `ProductName`, `FileDescription`, `FileVersion`, `ProductVersion` und `LegalCopyright`
