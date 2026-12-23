# Scrum Board

Dateibasiertes DevOps-Board. **Pflege-Regeln:**

- Neue UserStory → Branch `us-xxx` anlegen, Ordner `docs/user_stories/us_<nr>_<slug>/` mit `story.md`
- Tasks einer US → `task_<nr>_<slug>.md` **im Ordner der jeweiligen US**
- Bugs → `docs/bugs/bug_<nr>_<slug>.md` (komplizierte Bugs: eigenes Unterverzeichnis)
- Status-Werte: `planned` · `in_progress` · `blocked` · `review` · `done`
- `done` = squash-merge nach `develop` (siehe [intro.md](intro.md#git-arbeitsfluss-fest-vereinbart))

---

## UserStories

| ID | Titel | Branch | Status |
|---|---|---|---|
| [us_001](user_stories/us_001_project_skeleton/story.md) | Projekt-Skelett: CMake + Cross-Compile + CI-fähiger Build | `us-001` | `done` |
| [us_002](user_stories/us_002_pty_host/story.md) | ConPTY-Host: Shell starten, I/O-Pump (+ config.yml) | `us-002` | `done` |
| [us_003](user_stories/us_003_vt_parser/story.md) | VT/ANSI-Parser (Cursor, SGR, Erase) | `us-003` | `done` |
| [us_004](user_stories/us_004_directwrite_grid/story.md) | DirectWrite-Renderer (Fenster, Farben, Cursor) | `us-004` | `done` |
| [us_005](user_stories/us_005_input/story.md) | Input: Tastatur, Maus (ANSI),IME-Basics | `us-005` | `done` |
| [us_006](user_stories/us_006_unicode/story.md) | Volle Unicode-Unterstützung: Graphem-Cluster, Breite, Shaping | `us-006` | `done` |
| [us_007](user_stories/us_007_tui_perf/story.md) | TUI-Performance: Inkrementelles Rendering, Dirty-Rects | `us-007` | `done` |
| [us_008](user_stories/us_008_qol/story.md) | Quality of Life: Fenstertitel, DPI, Zoom, CLI-Shell, Icon | `us-008` | `done` |

## Tasks

| Task | US | Titel | Status |
|---|---|---|---|
| [task_001](user_stories/us_001_project_skeleton/task_001_toolchain_file.md) | us_001 | Toolchain-File mingw-w64 | `done` |
| [task_002](user_stories/us_001_project_skeleton/task_002_cmake_build.md) | us_001 | CMake-Build + src/-Layout | `done` |
| [task_003](user_stories/us_001_project_skeleton/task_003_presets_docs.md) | us_001 | CMake-Presets + Doku-Update | `done` |
| [task_001](user_stories/us_002_pty_host/task_001_config_yaml.md) | us_002 | config.yml: Suche, Parser, Defaults | `done` |
| [task_002](user_stories/us_002_pty_host/task_002_pty_host.md) | us_002 | ConPTY-Host | `done` |
| [task_003](user_stories/us_002_pty_host/task_003_io_pump.md) | us_002 | I/O-Pump | `done` |
| [task_004](user_stories/us_002_pty_host/task_004_smoke.md) | us_002 | Smoke: interaktive Shell | `done` |
| [task_001](user_stories/us_003_vt_parser/task_001_vt_parser.md) | us_003 | VT-State-Machine + Sequenzen | `done` |
| [task_002](user_stories/us_003_vt_parser/task_002_grid.md) | us_003 | Grid + Scrollback (config.yml) | `done` |
| [task_003](user_stories/us_003_vt_parser/task_003_pipeline.md) | us_003 | Dekodierung + Pipeline | `done` |
| [task_004](user_stories/us_003_vt_parser/task_004_test.md) | us_003 | Typtest + Unit-Tests | `done` |
| [task_001](user_stories/us_004_directwrite_grid/task_001_window_win32.md) | us_004 | Fenster + wWinMain + Message-Loop | `done` (Gate A, Log 31656) |
| [task_002](user_stories/us_004_directwrite_grid/task_002_d3d11_swapchain.md) | us_004 | D3D11-Device + Swapchain | `done` (Gate A, Log 31656; Drag-Resize-Test → Task 005) |
| [task_003](user_stories/us_004_directwrite_grid/task_003_dwrite_text.md) | us_004 | DirectWrite-Text-Rendering (Glyph-Atlas) | `done` (Gate B, Log 23572) |
| [task_004](user_stories/us_004_directwrite_grid/task_004_grid_render.md) | us_004 | Grid→Renderer, Farben, Cursor | `done` (Gate B, Log 23572) |
| [task_005](user_stories/us_004_directwrite_grid/task_005_resize_lifecycle.md) | us_004 | WM_SIZE, Cleanup, bug_001 | `done` (Gate C, Log 9080) |
| [task_001](user_stories/us_005_input/task_001_keyboard_i18n.md) | us_005 | Tastatur-Feinschliff, i18n & Fokus-Events | `done` (Gate A, Log 25036) |
| [task_002](user_stories/us_005_input/task_002_mouse_selection_clipboard.md) | us_005 | Maus-Selektion & Zwischenablage (Linux) | `done` (Gate A, Log 25036) |
| [task_003](user_stories/us_005_input/task_003_scrollback_navigation.md) | us_005 | Scrollback-Navigation | `done` (Gate B) |
| [task_004](user_stories/us_005_input/task_004_ansi_mouse_sgr.md) | us_005 | ANSI-Maus-Reporting (SGR 1006) für mc/tmux | `done` (Gate B) |
| [task_005](user_stories/us_005_input/task_005_ime_tests.md) | us_005 | IME-Grundgerüst & Unit-Tests | `done` (Gate B) |
| [task_001](user_stories/us_006_unicode/task_001_wide_eaw.md) | us_006 | Wide-Glyph-Proportionen & East-Asian-Width | `done` (Gate A) |
| [task_002](user_stories/us_006_unicode/task_002_grapheme_clusters.md) | us_006 | Combining Marks & Graphem-Cluster | `done` (Gate A) |
| [task_003](user_stories/us_006_unicode/task_003_dwrite_shaping_color_emoji.md) | us_006 | DirectWrite Cluster-Shaping & Farb-Emojis | `done` (Gate B) |
| [task_004](user_stories/us_006_unicode/task_004_font_ligatures.md) | us_006 | Font-Ligaturen (font.ligatures) | `done` (Gate B) |
| [task_005](user_stories/us_006_unicode/task_005_unicode_tests.md) | us_006 | Unicode-Testsuite & Windows-Verifikation | `done` (Gate B) |
| [task_001](user_stories/us_008_qol/task_001_icon_versioninfo.md) | us_008 | App-Icon & Windows-Ressourcen (`VS_VERSION_INFO`) | `done` |
| [task_002](user_stories/us_008_qol/task_002_cli_shell.md) | us_008 | CLI-Shell-Auswahl (`-<id>` / `--shell <id>`) | `done` |
| [task_003](user_stories/us_008_qol/task_003_window_title_osc.md) | us_008 | Fenstertitel (`OSC 0` / `OSC 2`) | `done` |
| [task_004](user_stories/us_008_qol/task_004_live_zoom.md) | us_008 | Live-Zoom (`Ctrl + +/-/0` & `Ctrl + Mausrad`) | `done` |
| [task_005](user_stories/us_008_qol/task_005_dpi_changed.md) | us_008 | Dynamischer DPI-Wechsel (`WM_DPICHANGED`) | `done` |
| [task_001](user_stories/us_007_tui_perf/task_001_frame_pacing_lock.md) | us_007 | Lock-Entkopplung, Frame-Pacing & 64-KB-PTY-Puffer | `done` |
| [task_002](user_stories/us_007_tui_perf/task_002_dirty_rows_ringbuffer_ascii.md) | us_007 | O(1) Ring-Buffer, Dirty-Rows & ASCII-Cache | `done` |
| [task_003](user_stories/us_007_tui_perf/task_003_sync_output_2026.md) | us_007 | Synchronized Output (`DECSET 2026`) & Event-Loop | `done` |
| [task_004](user_stories/us_007_tui_perf/task_004_benchmark_tests.md) | us_007 | Performance-Benchmark (`bench_tui.cpp`) & Tests | `done` |

## Bugs

| ID | Titel | Branch | Status |
|---|---|---|---|
| [bug_001](bugs/bug_001_resize_poll_spam.md) | Resize-Poll-Spam im Log (250ms-Welle, CSIK-Flut) | — | `done` (us_004 Task 005, Log 9080) |
| [bug_002](bugs/bug_002_glyph_atlas_overflow.md) | Glyphen-Atlas-Überlauf bei vielen Unicode-Zeichen | `bugfixes-002-005` | `done` (v1.0.2) |
| [bug_003](bugs/bug_003_vt_csi_rep_missing.md) | Fehlende `CSI b` (`REP`) Sequenz (durchscheinender Hintergrund) | `bugfixes-002-005` | `done` (v1.0.2) |
| [bug_004](bugs/bug_004_vt_queries_decrqm_osc10_11.md) | `DECRQM` (`?2026$p`) und `OSC 10/11` Farb-Abfragen unbeantwortet | `bugfixes-002-005` | `done` (v1.0.2) |
| [bug_005](bugs/bug_005_backspace_del_mapping.md) | Backspace sendet `0x08` (`BS`) statt `0x7F` (`DEL`) | `bugfixes-002-005` | `done` (v1.0.2) |
| [bug_006](bugs/bug_006_lf_resets_column.md) | `LF` (`\n`) setzt Cursor-Spalte auf `0` (`cud1=^J`) | `bugfixes-002-005` | `done` (v1.0.2) |
| [bug_007](bugs/bug_007_selection_with_wheel_scroll.md) | Markieren + gleichzeitiges Mausrad-Scrollen | `bugfixes-002-005` | `done` (v1.0.2) |
| [bug_008](bugs/bug_008_csi_private_intermediate_sgr.md) | Unterstrichene Leerzeichen in Vim/TUIs (`CSI ? 4 m` / Private-CSI-Gating) | `bug-008` | `done` (v1.0.3) |
| [bug_009](bugs/bug_009_font_fallback_negative_cache_leak_logging.md) | Negative-Caching, COM-Leak & `[TRACE]`-Log im Font-Fallback | `bug-009-010` | `done` (v1.0.4) |
| [bug_010](bugs/bug_010_dwrite_hex_format_rendering_params.md) | `U+`-Hex-Format & `IDWriteRenderingParams` beim Start | `bug-009-010` | `done` (v1.0.4) |