# us_008 — Quality of Life (Fenstertitel, DPI-Wechsel, Live-Zoom, CLI-Shell & App-Icon)

**Status:** `done` · **Branch:** `us-008`

## Ziel
Komfort-Erweiterungen für den täglichen Einsatz:
- **Fenstertitel (`OSC 0`/`OSC 2`):** Shell- und TUI-Titel (PowerShell, `mc`, `vim`, `ssh`) per `SetWindowTextW` in der Titelleiste anzeigen.
- **Dynamischer DPI-Wechsel (`WM_DPICHANGED`):** Beim Ziehen zwischen Monitoren mit unterschiedlicher Skalierung Font-Metrik und Glyphen-Atlas neu aufbauen sowie Fenster/Grid sauber anpassen.
- **Live-Zoom:** Schriftgröße zur Laufzeit per `Ctrl + +`, `Ctrl + -`, `Ctrl + Num 0` (Reset, Nummernblock) sowie `Ctrl + Mausrad` skalieren.
- **CLI-Shell-Auswahl (`-<id>` / `--shell <id>`):** Shell direkt per `id` aus `config.yml` starten (z. B. `winterm.exe -cmd`, `winterm.exe -gitbash`, optional auch `--shell <id>`), ideal für Windows-Desktop-Shortcuts.
- **App-Icon & Windows-Ressourcen (`.rc`):** Multiresolution-Icon (`resources/winterm.ico`, `16×16` bis `256×256`) für Explorer/Desktop-Shortcuts, Taskleiste, Alt+Tab und Titelleiste sowie `VS_VERSION_INFO`-Metadaten (`FileVersion`/`ProductVersion` automatisch aus `CMakeLists.txt`, `FileDescription`, `ProductName`, `OriginalFilename` und `LegalCopyright`: `"Copyright ©2026 Andreas Friedel / Gemini Neon"`).

## Akzeptanzkriterien
- [x] Multiresolution-App-Icon (`resources/winterm.ico`) + `VS_VERSION_INFO` (inkl. `LegalCopyright: "Copyright ©2026 Andreas Friedel / Gemini Neon"`) in `winterm.exe` eingebettet (Explorer/Taskleiste/Titelleiste)
- [x] CLI-Shell-Auswahl (`winterm.exe -cmd`, `-gitbash`, `--shell <id>`, `--shell=<id>`) mit Fallback auf `default_shell`
- [x] Fenstertitel-Updates via `OSC 0` / `OSC 2` (BEL und ST `ESC \`) thread-sicher über `SetWindowTextW`
- [x] Live-Zoom (`Ctrl + +`, `Ctrl + -`, `Ctrl + Num 0`, `Ctrl + Mausrad`) inkl. Neuaufbau von Font-Metrik, Glyphen-Atlas und PTY/VT-Grid
- [x] Dynamischer DPI-Wechsel (`WM_DPICHANGED`) beim Verschieben zwischen Monitoren mit unterschiedlicher Skalierung

## Tasks
- [x] [task_001_icon_versioninfo.md](task_001_icon_versioninfo.md) — App-Icon & Windows-Ressourcen (`VS_VERSION_INFO`)
- [x] [task_002_cli_shell.md](task_002_cli_shell.md) — CLI-Shell-Auswahl (`-<id>` / `--shell <id>`)
- [x] [task_003_window_title_osc.md](task_003_window_title_osc.md) — Fenstertitel (`OSC 0` / `OSC 2`)
- [x] [task_004_live_zoom.md](task_004_live_zoom.md) — Live-Zoom (`Ctrl + +/-/0` & `Ctrl + Mausrad`)
- [x] [task_005_dpi_changed.md](task_005_dpi_changed.md) — Dynamischer DPI-Wechsel (`WM_DPICHANGED`)
