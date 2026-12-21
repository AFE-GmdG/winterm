# us_004 — DirectWrite-Renderer

**Status:** `done` · **Branch:** `us-004`

## Ziel
Das Konsolenfenster durch ein natives Win32-Fenster ersetzen und das Grid per
**DirectWrite + Direct3D11** rendern: korrekte Positionierung, echte Farben
(inkl. Truecolor aus us_003), keine Gremlins, kein Resize-Spam. Damit wird
der Zwischenschritt "conhost als Renderer" endgültig abgelöst.

## Entscheidungen & Vereinbarungen (2026-12-20, Kickoff mit Andreas)

- **User-Gates (3 Stück):** Andreas ist das "Windows-Auge" und kann C++ nur
  teilweise reviewing — daher physicalische Test-Checkpoints:
  - **Gate A** = Task 001+002: Fenster erscheint, einfarbiger Frame, sauberes Schließen
  - **Gate B** = Task 003+004: Shell-Text, Farben, Cursor via DirectWrite
  - **Gate C** = Task 005: Resize/Shutdown/bug_001
- **Logging-Philosophie:** Jede Ressourcen-Entscheidung und jedes Fallback wird
  geloggt — Andreas soll aus `winterm-*.log` allein Rückschlüsse ziehen können
  können (Beispiel-Kontext: RTX 4090, VRAM/RAM fast voll → Adapter-Enumeration,
  DX11-Feature-Level, WARP-Fallback alle loggen; VRAM-Stand via
  `DXGI_QUERY_VIDEO_MEMORY_INFO`).
- **Font:** Default `Cascadia Mono` (Win 11 bringt sie systemweit mit, ab 22H2;
  wir loggen die *tatsächlich aufgelöste* Familie). Fallback-Kette:
  **Cascadia Mono → Consolas → Courier New** (Consolas = konservativster
  "allerorts"-Kandidat, Courier New = letzte Garantie). Fehlende Zeichen
  (Emoji, CJK …) via **`IDWriteFontFallback`** (System-Font-Fallback von DW,
  kein handgebautes Mapping). Wide-Fallback-Glyphen (z. B. Emoji) respektieren
  das Wide-Flag aus us_003 — sonst kippt die Zellengeometrie.
- **Fira Code / Ligaturen:** Andreas nutzt Fira Code gern (installiert auf
  seinem System). Config-Schalter `font.ligatures` (Default `false`, weil
  Ligaturen in vim/fzf stören können), `DWRITE_FONT_FEATURE`-Tag `'liga'`.
  Umsetzung in Task 003.
- **Fenstergröße:** Default **120×30 Zellen**, konfigurierbar über
  `window.cols`/`window.rows` in config.yml (Umsetzung: Task 001/Config).
  Persistierung von Fenstergröße/-Position bewusst *nicht* in us_004.
- **`src/vt/ansi.cpp` (Konsolen-Renderer):** bleibt bis Gate B als Referenz/
  Diagnose stehen (Vergleich im Log, falls der D3D11-Pfad zickt), wird dann
  in Task 005 **gelöscht** (Git-Historie behält ihn). Kein `--console`-Flag.
- **bug_001:** Resize-Poll-Thread entfällt komplett (WM_SIZE); TRACE-Flut
  (CSI K) über `log.trace`-Schalter in der Config (Default aus) → Task 005.

## Umsetzung

### Task 003+004 — DirectWrite-Text + Grid-Renderer (2026-12-20, Gate B)
- `src/render/text.{hpp,cpp}`: DWrite-Factory, Font-Kette
  (config-Family → Consolas → Courier New, aufgelöste Familie geloggt),
  Zellmaß aus DWRITE_FONT_METRICS + Monospace-Check ('A'/'w'), Glyph-Atlas
  als CPU-Alpha-Texturen in einer BGRA8-D3D11-Textur (1024²→2048² Cap,
  Re-Render bei Wachstum). `IDWriteFontFallback` manuell deklariert
  (mingw-Wiste) + kuratierte Fallback-Liste + Collection-Scan.
  `font.ligatures` in Config (Default aus; Shaping mit us_006).
- `src/render/grid_renderer.{hpp,cpp}`: Sprite-Batch (vs_5_0/ps_5_0,
  premultiplied), xterm-16/256/Truecolor, Inverse/Bold/Italic/Underline,
  Wide-Zeichen auf 2 Zellen gestreckt, Block-Cursor (500ms-Blink,
  DECCTCEM via `Vt::cursor_visible()`). Full-Repaint; Inkremental = us_007.
- `D3d`: `clear()`/`present()`/`rtv()`/`device()`/`log_video_memory()`.
- main.cpp: Text-Init → VRAM-Log "nach font-init" → `Window::resize_to()`
  (Schätzung → echte Zellmaße) → Grid-Rendering im Render-Thread unter
  `vt_mutex`. Shutdown-Kette verlängert (grid_renderer → text → d3d).

### Diagnose-Review Gate B (2026-12-20, Log winterm-5112 — Review durch Gemini Neon)
- **Kontext:** Auch der native Windows-Build (`cmake --preset win32-msvc`) zeigt exakt dasselbe Verhalten wie `win32-cross` — ConPTY, VT-Grid und D3D11-Pipeline laufen sauber (160 Bytes PowerShell-Prompt empfangen), das Fenster bleibt aber komplett grau (`kTermBg = 0xFF1E1E1E`), weder Text noch Cursor sind sichtbar.
- **Zwei Hauptursachen** (Code-Details und konkrete Fixes siehe [task_003_dwrite_text.md](task_003_dwrite_text.md) und [task_004_grid_render.md](task_004_grid_render.md)):
  1. **DirectWrite-Rasterisierung schlägt bei jeder Glyphe fehl (`0x80070057` / `E_INVALIDARG`):** `CreateGlyphRunAnalysis` wird mit unzulässigem `DWRITE_RENDERING_MODE_DEFAULT` aufgerufen; zusätzlich existiert `kTextureAlphaMap8 = 2` nicht in `DWRITE_TEXTURE_TYPE`.
  2. **Atlas-Textur wird nach `create_atlas()` nie `Unmap()`-ed:** Eine dauerhaft CPU-gemappte `D3D11_USAGE_DYNAMIC`-Textur liefert beim Sampling im Pixel-Shader `alpha = 0.0` → auch alle Solid-Quads (inkl. Cursor) werden komplett transparent gezeichnet.
- **Weitere gefundene Folgefehler** (ebenfalls in Tasks 002/003/004 dokumentiert): fehlende `dx`/`dy`-Offsets für nicht-leere Glyphen in `pack_glyph`, `D3D_DRIVER_TYPE_UNKNOWN` bei explizitem Adapter in `D3D11CreateDevice`, RGBA-Kanalreihenfolge in `D3d::clear()`, sowie `IDWriteFactory2::GetSystemFontFallback()` statt `QI` auf `IDWriteFactory`.
- *Notiz von Gemini Neon an Qwen4:* Die Pipeline steht komplett — mit diesen zwei Hauptfixes + `dx`/`dy` sollte Gate B direkt grün werden.

### Diagnose-Fixes umgesetzt (2026-12-20, Qwen4)
Alle Befunde aus dem Gemini-Review sind implementiert (Details in den Task-
Dokumenten 002/003/004): konkreter Render-Mode statt `DEFAULT`,
`CLEARTYPE_3x1` statt nicht-existentem `AlphaMap8`, CPU-Shadow + `flush_atlas()`
(Upload + Unmap) vor dem Zeichnen, `dx`/`dy` aus den Bounds,
`GetSystemFontFallback` via `IDWriteFactory2` (steckt in mingw's `dwrite_2.h`),
`D3D_DRIVER_TYPE_UNKNOWN` für explizite Adapter, RGBA-Reihenfolge in
`D3d::clear()`. Cross-Build (`win32-cross`) kompiliert warnungsfrei.

### Testrunde 8 / Gate B (2026-12-20, Logs winterm-7728 + winterm-20356)
**Ergebnis: großer Fortschritt** — Fenster, PowerShell-Banner, blinkender
Cursor. Alle Fixes aus dem Gemini-Review sind im Log bestätigt:
- `d3d11 device: adapter[0] (DriverType=UNKNOWN), Feature-Level 11_1` —
  **erster erfolgreicher expliziter Adapter** (RTX 4090; vorher immer
  E_INVALIDARG → Default-GPU-Fallback).
- `dwrite: rendering mode NATURAL_SYMMETRIC → Atlas-Textur CLEARTYPE_3x1`
  (Anmerkung: `GetRecommendedRenderingMode` selbst lieferte 0x80070057 →
  Fallback NATURAL_SYMMETRIC, wie designed; harmlos, aber dokumentiert).
- `font-fallback: IDWriteFontFallback via IDWriteFactory2::GetSystemFontFallback`.
- `glyph-atlas: … CPU-Shadow …` + `CPU-Shadow → Textur hochgeladen + Unmap`.
- **Keine** `pack_glyph`-Fehlerzeilen, kein Universal-Fallback-Eintrag mehr.

**Restbefunde (Input-Seite):**
1. Anführungszeichen werden **zwischen die getippten Zeichen** geschoben —
   Befehl lässt sich nicht absetzen.
2. Ein Backspace-Druck "gibt" den Text
   `"C:\Program Files\Google\Chrome\Application\chome.exe" --remote-debugging-port=9222 https://localhost:2100`
   aus — Verdacht von Andreas: uninitialisierter Speicher. Diese Zeile steht
   **nirgends auf der Platte** (config.yml, Environment/Registry,
   Desktop-.lnks, pwsh-Profil/History — alles geprüft) → vermutlich Laufzeit.
3. Wichtig: Der **Input-Pfad war noch nie verifiziert** — us_002-Smoke = nur
   Start, us_003-Typtest = „offen“. WM_CHAR→PTY ist die erste echte
   Tipprunde (eigentlich us_005-Gelände — kommt hier früh).

**Sonden für Testrunde 9** (diese Commit-Änderungen):
- `commandline:` — GetCommandLineW() beim Start.
- `pty-write[n]:` — die ersten 60 Input-Schreibvorgänge (Hex + Lesart).
- `pty-chunk[n]:` — die ersten 20 Output-Chunks der Shell (Rohe Bytes,
 escaped; zeigt ob Echo/Fremdzeilen).
- `glyph-pack[n]:` — die ersten 40 Glyph-Packungen (cp, gi, Atlas-Rect,
  dx/dy) — klärt „falsches Glyphen-Rect vs. fremde cp im Grid“.
- `grid[r]:` — Grid-Dump (bis 40 Zeilen) **beim Fenster schließen**.

Ablauf: starten, ~10 Zeichen tippen, 1× Backspace, ggf. Enter, Fenster
schließen, Log schicken.

### Testrunde 9 / Log winterm-8124 — Auswertung (2026-12-20, Qwen4)
**Die Sonden haben geliefert — und der Befund ist nicht wir:**

- **Input-Pfad byte-sauber:** `pty-write[1..5]: 6400 = d`, `6900 = i`,
  `7200 = r`, `0800 = \b`, `0D00 = \r` — exakt die gedrückten Tasten, kein
  Müll, keine Quotes. → **Kein uninitialisierter Speicher** (Andreas'
  Sicherheits-Verdacht ist vom Tisch).
- **Glyphen-Geometrie korrekt:** `glyph-pack: U+0050 ('P') rect=(1,1) 15x19
  d=(1,7)` bei `baseline 26` → 26 − 19 = **7** ✓. `dx`/`dy` sitzen exakt auf
  der Baseline (Gemini-Bug 3 ist damit verifiziert, nicht nur umgesetzt).
- **Anführungszeichen + Chrome-Zeile kommen aus pwsh/PSReadLine**, nicht aus
  uns: Beweis ist die PSReadLine-Historie
  `%APPDATA%\Microsoft\Windows\PowerShell\PSReadLine\ConsoleHost_history.txt`
  — dort steht Zeile 5400 exakt
  `"C:\Program Files\Google\Chrome\Application\chome.exe" --remote-debugging-port=9222 https://localhost:2100`
  und am Ende der Datei die eigenen Testzeilen `d"i"r"`, `"e"x"i"t"`, `"l"s"`.
  Die Quotes sind also **Ghost-/Prediction-Text aus der Historie**, und die
  Historie bekommt sie wieder zurück (Feedback-Loop) — styling-mäßig im Log
  eindeutig als `ESC[97m ESC[2m ESC[3m` (hell/dim/italic) erkennbar, genau so
  kommt die Chrome-Zeile herein.

**Daraus abgeleitet (dieser Commit):**
- **DSR/CPR + DA beantworten:** `ESC[6n` → `ESC[<zeile>;<spalte>R`,
  `ESC[c` → `ESC[?62;1;6c`, `ESC[>c` → `ESC[>1;2c` (neuer `Vt::set_responder`,
  main leitet es in den Pty-Input). PSReadLine/vim fragen die Cursor-Position
  ab; ohne Antwort tracken sie den Caret falsch — häufigster Kandidat für
  Caret-/Redraw-Spieleien. Nebbefund: `CSI c` war fälschlich auf
  `Grid::clear()` gemappt (RIS ist `ESC c`, nicht `CSI c`) → jetzt DA.
- **Sonden verbessert:** Chunk-Log 64 → 240 Byte und 20 → 60 Chunks
  (abgerissene Chunks verbargen die entscheidenden Bytes),
  `glyph-pack` loggt Codepoints jetzt hex (`U+0050` statt `U+80`).
- `test_vt`, `test_decode_utf16`, `test_yaml`: **PASS**.

**Offen für Testrunde 10 (Fragen an Andreas):**
1. `Get-PSReadLineOption PredictionSource, PredictionViewStyle` in winterm
   ausgeben — und dann `Set-PSReadLineOption -PredictionSource None` + erneut
   tippen: verschwinden die Quotes?
2. Dasselbe pwsh in **Windows Terminal**: gleiche Quotes? (Wenn da auch →
   pwsh-seitig, wenn sauber → wir.)
3. Optional: `config.yml` auf `cmd` umstellen (kein PSReadLine) — muss sauber
   sein, wenn die Diagnose stimmt.

### Testrunde 9 / Diagnose & Fix (2026-12-20, Log winterm-7160 — Gemini Neon)
- **Ursache gefunden:** `Pty::write()` sendete rohe UTF-16LE-Bytes (`64 00` für `d`, `0D 00` für `\r`) an ConPTY statt **UTF-8**. Die nachlaufenden `0x00`-Bytes wurden von ConPTY als `"` interpretiert (`d"i"r"` + nach `\r` ein `"` auf dem neuen Prompt → löste PSReadLine-History-Ghosttext aus).
- **Fixes umgesetzt** (Details in [task_004_grid_render.md](task_004_grid_render.md)):
  - `Pty::write(std::string_view)` sendet UTF-8 (mit `write_mutex_`); `Pty::write(std::u16string_view)` konvertiert per `WideCharToMultiByte(CP_UTF8, ...)`.
  - `vt.set_responder` sendet UTF-8 direkt; `ev.on_text` puffert UTF-16 Surrogate-Paare.
  - `GridRenderer::render()` wertet `c->attr.dim` (`SGR 2`, ~55 % Alpha) aus, damit PSReadLine-Ghosttext sichtbar abgedunkelt dargestellt wird.

## Akzeptanzkriterien
- [x] Eigenes Fenster (`wWinMain`, kein Konsolenfenster mehr), DPI-bewusst
- [x] Grid-Inhalt via DirectWrite gerendert (Zellenposition exakt)
- [x] Farben: 16/256/Truecolor (Parser-Seite von us_003 existiert bereits)
- [x] Cursor sichtbar (DECCTCEM respektiert)
- [x] Resize (WM_SIZE) → PseudoConsole + Grid, kein Poll-Spam (bug_001)
- [x] Shell bleibt interaktiv (Pty/Threads unverändert weitergenutzt)
- [x] User-Verifikation auf Windows (Gates A, B, C — Log 31656, 23572, 9080)

## Tasks
- [x] [task_001_window_win32.md](task_001_window_win32.md) — Fenster + wWinMain + Message-Loop
- [x] [task_002_d3d11_swapchain.md](task_002_d3d11_swapchain.md) — D3D11-Device + Swapchain
- [x] [task_003_dwrite_text.md](task_003_dwrite_text.md) — DirectWrite-Text-Rendering (Glyph-Atlas)
- [x] [task_004_grid_render.md](task_004_grid_render.md) — Grid→Renderer, Farben, Cursor
- [x] [task_005_resize_lifecycle.md](task_005_resize_lifecycle.md) — WM_SIZE, Cleanup, bug_001