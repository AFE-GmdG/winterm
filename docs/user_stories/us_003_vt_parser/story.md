# us_003 — VT/ANSI-Parser

**Status:** `done` · **Branch:** `us-003`

## Ziel
Stream-Parser (State-Machine) über den PTY-Ausgabestrom; Decode UTF-16→UTF-8;
Grid mit konfigurierbarer Scrollback; Konsolen-Ausgabe (bis us_004 DirectWrite).
Truecolor wird geparst, aber bewusst in us_004 gerendert.

## Umsetzung (2026-12-19)
- `src/decode/utf16.{hpp,cpp}` — inkrementeller UTF-16→UTF-8-Decoder
  (surrogate-aware, überlebt Chunk-Grenzen)
- `src/vt/vt.{hpp,cpp}` — `Vt::feed()`/`resize()`; Ground/Escape/CSI/OSC/DCS
  - Cursor: CUU/CUD/CUF/CUB/CUP/HVP + DECSC/DECRC, Erase: EL/ED, SLE/ICH/DCH/IL/DL
  - SGR: Reset/Bold/Dim/Italic/Underline/Blink/Inverse + 16/256/Truecolor
    (Farbschema: 0..15 Index, 16..255 Index, 0x1000000|RRGGBB Truecolor)
  - DECSTBM-Scroll-Region, DECTCEM, Origin-Mode, HTS/HT, OSC/DCS (Consumed)
  - UTF-8-inkrementell ins Grid, Wide-Char-Markierung (vereinfachte Width-Tabelle,
    vollständige folgt in us_006)
  - Scrollback: Puffer [scrollback][view], `scrollback_lines` aus Config;
    Alt-Screen via Buffer-Swap (DECALTSCR/DECALTN)
  - Hooks: `on_sequence` (TRACE-Log), `on_resize`
- `src/vt/ansi.{hpp,cpp}` — `Ansi::render`: Grid→Konsole via WriteConsoleW +
  VT-Sequenzen (SGR/Cursor), Dirty-Flag-gesteuerter Render-Thread
- `src/main.cpp` — Pipeline Pty→Decode→Vt→Render-Thread, Resize→Vt::resize
- `config.yml.example` — `scrollback.lines` (Default 1000)

## Akzeptanzkriterien
- [x] PTY-Bytes → Grid (Cursor, SGR, Erase, Scroll-Region, Wide-Char)
- [x] UTF-16→UTF-8-Decoder (inkrementell, surrogate-aware)
- [x] Grid-Volumen + Scrollback konfigurierbar (config.yml)
- [x] Konsolen-Ausgabe für Typtest (us_004 ersetzt sie durch DirectWrite)
- [x] User-Verifikation auf Windows (Prompt + Echo sichtbar, Pipes ok)

## Tasks
- [x] [task_001_vt_parser.md](task_001_vt_parser.md) — State-Machine + Sequenzen
- [x] [task_002_grid.md](task_002_grid.md) — Grid + Scrollback (config)
- [x] [task_003_pipeline.md](task_003_pipeline.md) — Dekodierung + Pipeline
- [x] [task_004_test.md](task_004_test.md) — Typtest + Unit-Tests