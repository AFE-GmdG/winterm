# History

Chronologisches Log:eingecheckte **Version-Bumps** und **abgeschlossene UserStories**,
kurz und prägnant. Neueste Einträge oben.

Format:

```
## vX.Y.Z — YYYY-MM-DD
- **US-xxx — Titel** (Squash-Merge nach `develop`, Branch gelöscht): 1–2 Sätze Ergebnis
- Bugfixes: …
```

---

## v1.0.4 — 2026-12-23 — Bugfix-Release (bug_009 – bug_010)

- **Font-Fallback Negative-Caching, COM-Leak & `[TRACE]`-Logging (`bug_009`):** Fehlende Unicode-Codepoints werden in `Text::fallback_face()` (`nullptr`) und `Text::glyph()` (leerer Sentinel) gecacht statt in jedem Render-Frame neu gesucht; überflüssiges `AddRef()` nach `CreateFontFace()` in allen drei Fallback-Pfaden entfernt; Per-Codepoint-Fallback-Logs auf `[TRACE]` verschoben.
- **`U+`-Hex-Format & `IDWriteRenderingParams` (`bug_010`):** `pack_glyph` und `MapCharacters` formatieren Codepoints konsistent als `U+%04X` statt dezimal; `Text::init()` übergibt `IDWriteRenderingParams` an `GetRecommendedRenderingMode` (ohne `0x80070057`-Startwarnung).

---

## v1.0.3 — 2026-12-23 — Bugfix-Release (bug_008)

- **CSI Private-/Intermediate-Gating & SGR-Subparameter (`bug_008`):** Führende Private-Prefixe (`<`, `=`, `>`, `?`) und Intermediate-Bytes werden in `Vt::csi_dispatch()` sauber getrennt; ungültige CSI-Sequenzen verworfen und Standard-CSI-Befehle inkl. SGR (`m`) strikt gegatet. Verhindert unterstrichene Leerzeichen in Vim/TUIs durch `\x1B[?4m`, `\x1B[>4;2m` und `\x1B[0%m`, korrigiert DA2 (`CSI > c`), unterstützt SGR-Subparameter (`4:0`..`4:5`, `38:2::r:g:b`) ohne Sequenz-Leaks und ignoriert SGR `58`.

---

## v1.0.2 — 2026-12-21 — Bugfix-Release (bug_002 – bug_007)

- **Glyphen-Atlas-Eviction (`bug_002`):** Kontrollierter Reset + `atlas_generation` bei vollem `2048×2048`-Atlas (`src/render/text.cpp`, `grid_renderer.cpp`), sodass nach tausenden seltenen Unicode-Glyphen keine Zeichen/Emojis mehr fehlen.
- **`CSI b` (`REP`, `bug_003`):** Wiederholung des letzten druckbaren Zeichens (`last_graphic_cp_`) verhindert durchscheinende Hintergründe in `notcurses`-Boxen.
- **`DECRQM` & `OSC 10/11` (`bug_004`):** Antworten auf `CSI ? <mode> $ p` sowie `OSC 10;?` / `OSC 11;?` im VT-Parser ergänzt.
- **Backspace-Mapping (`bug_005`):** Normales `Backspace` sendet `0x7F` (`DEL`), `Ctrl+Backspace` sendet `0x08` (`BS`), `Alt+Backspace` sendet `\x1B\x7F` (`Ctrl+H` bleibt `0x08`).
- **`LF`-Spalten-Fix (`bug_006`):** Einzelnes `\n` (`cud1=^J`) behält die aktuelle Spalte `cx` bei — behebt verschobene Dialoge im Midnight Commander (`Copy`) und in `notcurses-demo`.
- **Mausrad-Markierung (`bug_007`):** `Selection` nutzt absolute Buffer-Zeilen (`Grid::at_abs`); Markieren bei gedrückter linker Maustaste + gleichzeitigem Mausrad-Scrollen erweitert die Selektion nahtlos über den Scrollback.

---

## v1.0.1 — 2026-12-21 — Truecolor-Fix, Resize-HUD & GitHub Actions Release

- **Truecolor RGB-Fix:** 24-Bit-Truecolor (`38;2;r;g;b` / `48;2;r;g;b`) in `src/vt/vt.cpp` korrigiert (`0x1000000 | (r << 16) | (g << 8) | b` statt BGR) inkl. Unit-Test in `tests/test_vt.cpp`.
- **Resize-HUD:** Kompaktes `<cols> x <rows>`-Overlay unten rechts bei Fenster-Resize und Live-Zoom (`GridRenderer::build_frame`, 900 ms Auto-Hide ohne Cache-Invalidierung).
- **GitHub Actions & Release-Pipeline:** `.github/workflows/build-release.yml` für automatischen MSVC-x64-Build, CTest, `bench_tui` sowie ZIP-/EXE-Release bei `v*`-Tags.
- **README:** Screenshot (`docs/assets/screenshot.png`), Benchmark-Tabelle und Status-Badges ergänzt.

---

## v1.0.0 — 2026-12-21 — TUI-Performance & Erstes Release (us_007)

- **Lock-Entkopplung & Frame-Pacing:** `vt_mutex` wird nur noch für `GridRenderer::build_frame()` gehalten (`present_frame()` inkl. `Present(1, 0)` läuft ohne Lock); `DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT` (`MaxLatency = 1`); event-basierter Render-Loop (`std::condition_variable`) mit ~2-ms-PTY-Burst-Coalescing und 64-KB-PTY-Reader-Puffer.
- **Inkrementelles Rendering & O(1) Ring-Buffer:** O(1) Ring-Buffer im `vt::Grid` (`ring_head_`), Dirty-Row-Tracking (`dirty_rows_`), zeilenweiser Vertex-Cache (`row_cache_`) im `GridRenderer` sowie O(1)-ASCII-Cache (`ascii_cache_[4][128]`) in `Text::glyph()`.
- **Synchronized Output (`DECSET 2026`):** `CSI ? 2026 h/l` für flackerfreie TUI-Redraws mit 100-ms-Safety-Timeout.
- **Benchmarks & CTest:** Eigenständiges Benchmark-Target `tests/bench_tui.cpp` (`bench_scrollback` ~73.8 MB/s, `bench_tui_redraw` ~28k FPS / p50=33.7 µs) sowie CTest-Integration aller 5 Unit-Tests.
- **Repository-Bereinigung & Dokumentation:** Obsolete Smoke-/Probe-Dateien (`SMOKE_TEST.txt`, `hello_unicode.cpp`, `probe_atlas.cpp`, `probe_conpty_dwrite.cpp`) entfernt; `LICENSE` (MIT) und `README.md` ergänzt.

---

## v0.0.7 — 2026-12-20 — Quality of Life (us_008)

- **App-Icon & Windows-Ressourcen:** Multiresolution-Icon (`resources/winterm.ico`) und `VS_VERSION_INFO` (`resources/winterm.rc.in`) inkl. automatischer CMake-Version und `LegalCopyright: "Copyright ©2026 Andreas Friedel / Gemini Neon"` sowie Win32-Fenster-Icon (`hIcon`/`hIconSm`).
- **CLI-Shell-Auswahl:** Direkter Start konfigurierter Shells über `-<id>` / `--shell <id>` / `--shell=<id>` / `-s <id>` (`src/config/cli.hpp`, `Config::find_shell`) für Desktop-Shortcuts; Git Bash nutzt `C:\Program Files\Git\bin\bash.exe -i -l` direkt im ConPTY statt separatem MinTTY-Fenster.
- **Fenstertitel (`OSC 0` / `OSC 2`):** Auswertung von `OSC 0;<title>` und `OSC 2;<title>` (BEL `0x07` & ST `ESC \`) im VT-Parser mit thread-sicherer Weiterleitung an `SetWindowTextW`.
- **Live-Zoom:** Laufzeit-Skalierung (`6pt..48pt`) per `Ctrl + +`, `Ctrl + -`, `Ctrl + Num 0` (Nummernblock-Reset) und `Ctrl + Mausrad` inkl. Atlas-Neuaufbau und automatischem PTY-/VT-Resize.
- **Dynamischer DPI-Wechsel (`WM_DPICHANGED`):** Übernahme des vorgeschlagenen Fenster-Rechtecks, DPI-genaue Fensterrahmen (`AdjustWindowRectExForDpi`) und Neuaufbau von Font-Metrik + Glyphen-Atlas bei Monitorwechsel.

---

## v0.0.6 — 2026-12-20 — Volle Unicode-Unterstützung (us_006)

- **UAX #11 Wide-Glyphen & Proportionen:** Zentriertes Rendering für Wide-Glyphen (CJK, Hiragana/Katakana, Emojis) über 2 Zellen ohne Verzerrung sowie exakte UAX-#11-Breitentabelle in `src/unicode/unicode.cpp`.
- **UAX #29 Graphem-Cluster:** Zero-Allocation-Cluster-Speicher im VT-Grid (`wide_cont`, `extra_len`, `extra[6]`) für Combining Marks, Variation Selectors (VS15/VS16), Skin-Tone-Modifier, Regional-Indicator-Flaggen und ZWJ-Emojis inkl. Erhalt bei Selektion/Copy-Paste.
- **DirectWrite Cluster-Shaping & Farb-Emojis:** `IDWriteTextAnalyzer` / `AnalyzeScript` (`ScriptSink`) und COLR/CPAL-Farb-Emojis über `IDWriteFactory2::TranslateColorGlyphRun` mit vereinheitlichtem premultiplied-RGBA-Atlas.
- **Font-Ligaturen:** Unterstützung für `font.ligatures: true` (z. B. Fira Code `calt`/`liga` für `<=>`, `=>`, `->`, `>=`, `<=`).
- **Tests & Backlog:** Neue Testsuite `tests/test_unicode.cpp` (alle 5 Unit-Tests bestehen); `docs/user_stories/us_008_qol/story.md` für Quality-of-Life-Features angelegt.

---

## v0.0.5 — 2026-12-20 — Input: Tastatur, Maus & IME (us_005)

- **US-005 — Input** (`us-005` → squash nach `develop`, Branch gelöscht):
  AltGr-feste i18n-Tastaturbehandlung (`Alt+<Taste>`, `Shift+Tab`, `Ctrl+Space`,
  `DECCKM`, korrigierte xterm-Modifier, `F10` via `WM_SYSKEYDOWN`, Fokus-Events
  `1004`); Linux-Maus-Selektion (Links-Drag, kein Einzelklick-Markieren,
  Doppel-/Dreifachklick) + Rechtsklick Copy/Paste (`CF_UNICODETEXT`, Bracketed
  Paste `2004`) + `Ctrl+Shift+C/V`; Scrollback-Navigation (Mausrad +
  `Shift+Bild↑/↓`); ANSI-Maus-Reporting (`SGR 1006` + `X10`-Fallback) für
  `mc`/`tmux` inkl. `Shift`-Override; Japanisch Microsoft-IME
  (`ImmSetCompositionWindow`/`ImmSetCandidateWindow` an Cursor-Zelle,
  `GCS_RESULTSTR` ohne Doppelzeichen); Unit-Tests (`test_input.cpp`).
- Bugfixes (aus `mc`/WSL-Verifikation): BCE (Background Color Erase für
  `EL`/`ECH`/`DCH`/Scroll + `SGR 100..107`), Alt-Screen
  `view_top_`/Cursor/Attr-Restore (`47`/`1047`/`1049`), VT100 Deferred Wrap
  (`pending_wrap_`), opt-in `log::trace`-Sonden in `Pty`.

## v0.0.4 — 2026-12-20 — DirectWrite-Renderer (us_004)

- **US-004 — DirectWrite-Renderer** (`us-004` → squash nach `develop`, Branch gelöscht):
  Natives Win32-Fenster (`wWinMain`, Per-Monitor-DPI V2), D3D11-Swapchain
  (`FLIP_DISCARD`, `D3D_DRIVER_TYPE_UNKNOWN`), DirectWrite-Text-Rendering
  (`CLEARTYPE_3x1` Glyph-Atlas mit CPU-Shadow + `IDWriteFontFallback` via
  `IDWriteFactory2`), Sprite-Batch-Grid-Renderer (16/256/Truecolor, `SGR 2` dim,
  Blink-Cursor/DECCTCEM, zentrierter Margin bei nicht-zellgenauen Fenstergrößen),
  `WM_SIZE`-Resize-Kette inkl. Minimieren-Guard, UTF-8 ConPTY-Input & sauberer
  `exit`-Shutdown, sowie natives Windows-MSVC-Preset (`win32-msvc`).
- Bugfixes: `bug_001` (Resize-Poll-Spam + CSIK-TRACE-Flut) geschlossen;
  Konsolen-Zwischenrenderer (`src/vt/ansi.{hpp,cpp}`, `src/console/io.{hpp,cpp}`)
  entfernt.

## v0.0.3 — 2026-12-19 — VT/ANSI-Parser (us_003)

- **US-003 — VT/ANSI-Parser** (`us-003` → squash nach `develop`, Branch gelöscht):
  State-Machine (Ground/Escape/CSI/OSC/DCS) mit Cursor, SGR (16/256/Truecolor),
  Erase, Scroll-Region, Alt-Screen; Zell-Grid mit konfigurierbarem Scrollback;
  UTF-16→UTF-8-Decoder (chunk-robust); Konsolen-Zwischenrenderer.
  Praxis-Funde aus User-Logs: ConPTY-Pipe lieferte hier 8-Bit-Bytes →
  Auto-Detect; Resize-Poll-Spam; Grid-Mutex gegen Render/Resize-Race.
  Restthema (bewusst vertagt): Konsolen-Renderer ist nur bis us_004 ok —
  DirectWrite rendert pixelgenau.

## v0.0.2 — 2026-12-19 — ConPTY-Host (us_002)

- **US-002 — ConPTY-Host** (`us-002` → squash nach `develop`, Branch gelöscht):
  Konfigurierbare Shell via `%USERPROFILE%\.winterm\config.yml` (eigener
  YAML-Teilmenge-Parser ohne Dependencies), Start in PseudoConsole,
  I/O-Pump, Resize-Erkennung, PID-Logging mit Ring-Cleanup
  (`%USERPROFILE%\.winterm\logs\`). Verifiziert: interaktive PowerShell 7.

## v0.0.1 — 2026-12-19 — Projekt-Skelett (us_001)

- **US-001 — Projekt-Skelett** (`us-001` → squash nach `develop`):
  CMake-Build mit mingw-w64-Toolchain-File, Preset `win32-cross`,
  `src/main.cpp` als Konsolen-Skelett (Unicode-Banner), Tests als CMake-Ziele.

## v0.0.0 — 2026-12-19 — Projektgründung

- Verzeichnis angelegt, Toolchain verworfen (MinGW-w64 13.2 in `~/opt/mingw`)
- Smoke-Tests `hello_unicode.cpp` und `probe_conpty_dwrite.cpp` cross-compiliert
  → ConPTY + DirectWrite + D3D11 + DXGI + DComp verlinkt, statisches PE32+
- `docs/`-Struktur (intro, scrum-board, history) angelegt