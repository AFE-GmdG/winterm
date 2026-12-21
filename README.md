# winterm

[![Build & Release](https://github.com/AFE-GmdG/winterm/actions/workflows/build-release.yml/badge.svg?branch=stable)](https://github.com/AFE-GmdG/winterm/actions/workflows/build-release.yml)
[![Release](https://img.shields.io/github/v/release/AFE-GmdG/winterm?label=release)](https://github.com/AFE-GmdG/winterm/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%20x64-0078D6)

**Natives Windows-Terminal auf Basis von ConPTY, DirectWrite und Direct3D 11** — entwickelt in reinem C++20 ohne externe UI- oder Parser-Frameworks.

![winterm Screenshot](docs/assets/screenshot.png)

## Features

- **ConPTY-Host:** Direkte Anbindung an Windows Pseudo Console (`PowerShell 7`, `cmd`, `Git Bash`, `WSL`, `ssh` etc.) mit 64-KB-Reader-Puffer und Auto-Detect für UTF-8 / UTF-16LE.
- **Direct3D 11 & DirectWrite:** Hardware-beschleunigtes Grid-Rendering (`FLIP_DISCARD`), dynamischer BGRA8-Glyphen-Atlas mit CPU-Shadow, DPI-bewusste Font-Metrik und `WM_DPICHANGED`-Unterstützung beim Monitorwechsel.
- **Volle Unicode-Unterstützung:**
  - UAX #11 East-Asian-Width (Wide-Glyphen zentriert über 2 Zellen)
  - UAX #29 Graphem-Cluster (Combining Marks, VS15/VS16, Skin-Tone-Modifier, Regional-Indicator-Flaggen, ZWJ-Emojis)
  - Farb-Emojis (`COLR`/`CPAL`) via DirectWrite `TranslateColorGlyphRun`
  - Optionale Font-Ligaturen (`font.ligatures: true`, z. B. Fira Code `->`, `=>`, `<=>`, `>=`, `<=`)
- **Tastatur, Maus & IME:**
  - Volle i18n-/AltGr-Unterstützung, `Ctrl+Shift+C/V`, Microsoft IME (inkl. Kandidatenfenster-Positionierung am Cursor)
  - Linux-Mausverhalten: Links-Drag markiert (Einzelklick markiert nicht), Doppel-/Dreifachklick markiert Wort/Zeile, Rechtsklick kopiert bei aktiver Selektion bzw. fügt sonst aus der Zwischenablage ein
  - SGR-1006- & X10-Maus-Reporting + `DECSET 1004`/`2004` für TUI-Apps (`mc`, `tmux`, `vim`, `htop`); `Shift + Maus` erzwingt lokale Selektion/Scrollback
- **Quality of Life & Performance:**
  - CLI-Shell-Auswahl für Desktop-Shortcuts (`winterm.exe -cmd`, `-gitbash`, `--shell <id>`)
  - Fenstertitel-Updates via `OSC 0` / `OSC 2`
  - Live-Zoom (`Ctrl + +`, `Ctrl + -`, `Ctrl + Num 0`, `Ctrl + Mausrad`)
  - O(1) Ring-Buffer-Scrollback, Dirty-Row-Tracking mit Zeilen-Vertex-Cache, O(1)-ASCII-Cache, `DECSET 2026` (Synchronized Output) und DXGI `FRAME_LATENCY_WAITABLE_OBJECT` (`MaxLatency = 1`)

## Kommandozeilenparameter

```powershell
winterm.exe                  # startet default_shell aus config.yml
winterm.exe -cmd             # startet Shell mit id: cmd
winterm.exe -gitbash         # startet Shell mit id: gitbash
winterm.exe --shell pwsh     # alternativ: --shell=<id> oder -s <id>
```

## Tastatur- & Mauskürzel

| Aktion | Kürzel |
|---|---|
| Markieren | Linke Maustaste ziehen (Doppelklick: Wort, Dreifachklick: Zeile) |
| Kopieren | Rechte Maustaste (bei aktiver Markierung) oder `Ctrl + Shift + C` |
| Einfügen | Rechte Maustaste (ohne Markierung) oder `Ctrl + Shift + V` |
| Scrollback | Mausrad oder `Shift + PgUp` / `PgDn` / `Home` / `End` |
| Lokale Maus in TUI-Apps | `Shift + Maus` (umgeht SGR-1006-Reporting) |
| Schriftgröße (Live-Zoom) | `Ctrl + +` / `Ctrl + -` / `Ctrl + Num 0` (Reset) oder `Ctrl + Mausrad` |

## Konfiguration

`winterm` sucht beim Start in folgender Reihenfolge nach einer Konfiguration:

1. `%USERPROFILE%\.winterm\config.yml`
2. `config.yml` im Verzeichnis neben `winterm.exe`
3. Eingebaute Defaults

Eine dokumentierte Vorlage liegt unter [`config.yml.example`](config.yml.example).

## Performance (Benchmark)

Gemessen mit [`tests/bench_tui.cpp`](tests/bench_tui.cpp) (MSVC Release x64):

| Benchmark | Ergebnis | Details |
|---|---|---|
| **Bulk-Scrollback** (20 MB, 1000 Zeilen Ring-Buffer) | **73,8 MB/s** | 19,94 MB in 270,4 ms |
| **TUI-Redraw** (500 Frames, 120×30 farbig + `DECSET 2026`) | **28.166 FPS** | 17,8 ms gesamt · `p50 = 33,7 µs` · `p95 = 57,6 µs` · `p99 = 62,2 µs` |

## Build & Tests

Voraussetzungen unter Windows: **CMake >= 3.24**, **Visual Studio 2022** (MSVC + Windows 10/11 SDK).

```powershell
cmake --preset win32-msvc
cmake --build --preset win32-msvc
ctest --test-dir build/win32-msvc -C Release --output-on-failure
```

Optionaler Performance-Benchmark (Bulk-Scrollback-Durchsatz & 120×30 TUI-Redraw-Latenz):

```powershell
.\build\win32-msvc\tests\Release\bench_tui.exe
```

*(Für Cross-Compile unter Linux/WSL existiert zusätzlich das Preset `win32-cross` in [`CMakePresets.json`](CMakePresets.json).)*

## Lizenz

Veröffentlicht unter der [MIT-Lizenz](LICENSE).
