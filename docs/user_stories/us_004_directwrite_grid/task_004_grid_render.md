# Task 004 — Grid→Renderer, Farben, Cursor

**Status:** `review` (Gate B ausstehend) · **US:** [us_004](story.md)

## Ziel
`src/render/grid_renderer.{hpp,cpp}`: Grid-Zellen (Codepoint, fg/bg, Bold/
Italic/Underline/Inverse) → DWrite-GlyphRuns; 16/256/Truecolor→D2D1_Color;
Hintergrund-Rechtecke; Cursor (Block, blinkt via DECTCEM-Zustand);
Dirty-Tracking (Full-Repaint ok, Inkremental optional in us_007).

## Umsetzung (2026-12-20)
- `src/render/grid_renderer.{hpp,cpp}` — **Sprite-Batch statt D2D1**:
  Pass-Through-VS + Sampling-PS (vs_5_0/ps_5_0, einmalig bei Init via
  D3DCompile), premultiplied Alpha (ONE/INV_SRC_ALPHA). Dynamic VB/IB,
  Index-Muster 0,1,2/2,3,0, Kapazität vis_Zellen×4 (Wachstum geloggt).
  Solid-Quads (Hintergrund, Cursor-Block, Unterstrich) samplen ein weißes
  Texel bei Atlas (0,0); Glyphen-Quads das Atlas-Rechteck (halbe Texel-
  Inset gegen Filter-Bleeding).
- **Farben:** `Text::color()` — xterm-Palette 16, 6x6x6-Würfel (256),
  Graustufen (232–255), Truecolor. Default-Konvention wie ansi.cpp:
  `fg==7`/`bg==0` = "nicht gesetzt" → Terminal-Fg (#C0C0C0) / Terminal-Bg
  (#1E1E1E, Gate-A-Farbe). Inverse vertauscht Farben.
- **Zellen-Features:** Bold/Italic → Face-Wahl über `Text::glyph(cp,bold,
  italic)`; Unterstrich = 1px-Quad in Fg-Farbe; Wide-Zeichen (us_003's
  wide-Flag + Fortsetzungszelle mit gleichem cp) → 2-Zellen-Stretch,
  Fortsetzungszelle wird übersprungen.
- **Cursor:** Block in Fg-Farbe, Glyph in Bg-Farbe, 500ms-Blink
  (`GetTickCount64`), DECCTCEM via neuem `Vt::cursor_visible()`-Accessor.
- **Viewport/RTV:** `D3d` bekommt `clear()`/`present()`/`rtv()`/
  `width_px()`/`height_px()`/`device()` + `log_video_memory(tag)`;
  `render_solid()` bleibt als clear+present ( Gate-A-Testfeld).
- **main.cpp:** Text-Init nach D3D-Init; danach
  `d3d.log_video_memory("nach font-init")` (Kickoff: VRAM-Stand nach
  Font-Init erneut) und `Window::resize_to()` — Fenster wird von der
  Zellmaß-**Schätzung** auf die echten DWRITE-Maße angeglichen (löst
  WM_SIZE → Swapchain-Resize aus). Render-Thread rendert das Grid unter
  `vt_mutex` (wie in us_003). Full-Repaint pro dirty-Frame; Inkremental
  bleibt us_007.

### Testrunden 3+4 (Logs 19988, 14944) — Atlas ok, dann InputLayout
- Runde 3: `USAGE_DYNAMIC` hat durchschlagend — `glyph-atlas: 1024x1024
  BGRA8 DYNAMIC` ✓, `vram [nach font-init]: 9 MB genutzt` ✓, Fenster-
  resize auf echte Zellmaße (2040x990) ✓.
- Runde 4 (Log 14944): `GridRenderer::init` → `CreateInputLayout
  fehlgeschlagen`. **Bug:** VS-Bytecode wurde vor `CreateInputLayout`
  freigegeben und `nullptr/0` übergeben (Signatur-Parst braucht den Blob) →
  Fix: Blob bis nach CreateInputLayout halten, HRESULT in Fehlermeldung.

### Testrunde 5 (Log 24104) — Sampler: Zero-Desc war invalid
- `CreateSamplerState fehlgeschlagen`. **Ursache:** mein `{}`-Desc ließ
  `ComparisonFunc = 0` — aber die Enumeration beginnt bei
  `D3D11_COMPARISON_NEVER = 1`; 0 ist kein gültiger Wert → E_INVALIDARG.
  (Dieses System ist bei Validierung konsequent stricter.)
- Fix: alle Felder explizit (Filter LINEAR, CLAMP, NEVER, MinLOD 0,
  MaxLOD MAX, Anisotropie 1, BorderColor weiß) + Warn-Log und
  `CD3D11_SAMPLER_DESC(D3D11_DEFAULT)`-Fallback, falls explizit trotzdem
  scheitert. HRESULT in der Fehlermeldung.

### Testrunde 6 (Log 2636) — Pipeline läuft, Fenster bleibt grau
- Erster erfolgreicher Voll-Durchlauf: `glyph-atlas: 1024x1024 BGRA8
  DYNAMIC` ✓, `vram [nach font-init]: 9 MB` ✓, Resize-Kette ✓,
  `grid-render: erster Frame — 30x120 Zellen` ✓, 12 Frames, sauberer
  Shutdown ✓. Prompt wurde gelesen (153 bytes) — aber **keine Sichtbarkeit**.
- **Bug 1 (Sichtbarkeit):** `push_quad` schrieb **Pixel-Koordinaten** in
  `SV_Position`, das ist aber **NDC** [-1,1] → jedes Quad lag außerhalb und
  wurde weggeclippt. Fix: Pixel→NDC in push_quad (y invertiert: Screen zeigt
  nach unten, NDC nach oben); `vp_w_/vp_h_` aus render() gesetzt.
- **Bug 2 (Input-Layout):** `SV_Position` war als R32G32B32A32 deklariert →
  las (x,y,u,v) als float4-Position, clip.w = v ≈ 0.001 → Perspective-
  Division schickte alles hinter die Kamera. Fix: R32G32 (z=0/w=1 Default).
- **Bug 3 (Cursor-Blink):** Blink-Phase setzte nie dirty → Cursor "fror" in
  einer Phase ein, Repaints gab es nur bei Shell-Output. Fix: Phase-Wechsel
  (500ms) setzt dirty, wenn DECCTCEM aktiv.
- **Mystery (Diagnose eingezogen):** JEDE Glyphe — auch Space/ASCII — fiel
  auf `Segoe UI Emoji` zurück, obwohl `GetGlyphIndices` auf dem Base-Face
  im Init lief. pack_glyph loggt jetzt die ersten 6 Fehlschläge mit
  Schritt + HRESULT (GetGlyphIndices / CreateGlyphRunAnalysis /
  GetAlphaTextureBounds / CreateAlphaTexture).

### Testrunde 7 / Diagnose-Review (2026-12-20, Log winterm-5112 — Review durch Gemini Neon)
Auch nach den NDC-/InputLayout-Fixes aus Testrunde 6 (und im nativen `win32-msvc`-Build) bleibt das Fenster komplett grau, obwohl `grid-render: erster Frame — 30x120 Zellen sichtbar, 1 Quads, ... Cursor 0,0 (sichtbar)` geloggt wird:
- **Kein Text:** Alle Glyphen scheitern in `Text::pack_glyph()` an `CreateGlyphRunAnalysis(DWRITE_RENDERING_MODE_DEFAULT)` + `kTextureAlphaMap8 = 2` (Details + Fix in [task_003_dwrite_text.md](task_003_dwrite_text.md)).
- **Kein Cursor / keine Solid-Quads:** Obwohl 1 Cursor-Quad gezeichnet wird, bleibt `atlas_` in `Text` dauerhaft gemappt (kein `Unmap()`). Dadurch liefert `atlas.Sample(samp, i.uv).a` im Pixel-Shader `0.0`, und jedes Quad (auch Solid-Quads über Texel `(0,0)`) wird komplett transparent gerendert.
- **Konkrete Änderung in `GridRenderer::flush()`** (`src/render/grid_renderer.cpp:240-262`):
  - Vor `PSSetShaderResources` / `DrawIndexed` muss `text_->flush_atlas()` (Upload des CPU-Shadow-Buffers + `Unmap()` bei `atlas_dirty_`) aufgerufen werden, damit die Atlas-Textur für die GPU lesbar ist.
- **Verweis auf `d3d11.cpp`:** Siehe [task_002_d3d11_swapchain.md](task_002_d3d11_swapchain.md) für `ClearRenderTargetView` RGBA-Reihenfolge und `D3D_DRIVER_TYPE_UNKNOWN`.

### Diagnose-Fix umgesetzt (2026-12-20, Qwen4)
`GridRenderer::flush()` ruft jetzt **vor** `PSSetShaderResources`/`DrawIndexed`
`text_->flush_atlas()` auf (CPU-Shadow → Atlas-Textur + `Unmap`) — ohne das
samplet der PS eine (halb)leere Textur mit `alpha = 0` → jedes Quad (auch der
Cursor über Texel (0,0)) blieb komplett transparent. Die Text-seitigen Fixes
(Render-Mode, `CLEARTYPE_3x1`, `dx`/`dy`, `GetSystemFontFallback`) stehen in
[task_003_dwrite_text.md](task_003_dwrite_text.md).

### Testrunde 9 / Diagnose & Fix (2026-12-20, Log winterm-7160 — Gemini Neon)
- **Ursache für `d"i"r"` und scheinbar „spontanen“ Ghosttext:** `Pty::write()` (`src/pty/pty.cpp`) schrieb `std::u16string_view` roh als UTF-16LE (`64 00` für `d`, `0D 00` für `\r`) in die ConPTY-Input-Pipe. ConPTY erwartet jedoch **UTF-8**; jedes nachlaufende `0x00` (`Ctrl+2`) wurde über das deutsche Layout (`Shift+2`) zu `"`! Das nach `\r` folgende `0x00` landete als `"` auf dem neuen Prompt und löste PSReadLines History-Ghosttext aus.
- **Fix Input-Pipeline:**
  - `Pty::write(std::string_view utf8)` (mit `write_mutex_` zur Serialisierung von UI-Thread und Reader-Responder) schreibt echte UTF-8-Bytes; `Pty::write(std::u16string_view)` konvertiert per `WideCharToMultiByte(CP_UTF8, ...)` nach UTF-8.
  - `vt.set_responder` in `src/main.cpp` übergibt UTF-8 direkt an `pty.write(resp)`.
  - `ev.on_text` in `src/main.cpp` puffert UTF-16 High-Surrogates (`0xD800..0xDBFF`) bis zum Low-Surrogate, damit auch Nicht-BMP-Zeichen sauber als 4-Byte-UTF-8 gesendet werden.
- **Fix `SGR 2` (`dim`):** `GridRenderer::render()` wertet jetzt `c->attr.dim` aus und skaliert den Alpha-Kanal der Vordergrundfarbe (`* 140 / 255`, ~55 %), sodass PSReadLine-Ghosttext (`\x1B[97m\x1B[2m\x1B[3m`) sichtbar abgedunkelt erscheint.

## Akzeptanzkriterien
- [ ] Grid visible: Prompt, Farben (ls --color), Wide-Chinese ok —
      implementiert; Verifikation = Gate B (Andreas, Windows)
- [ ] Cursor an richtiger Zelle, blinkt/dimmt je nach Terminal-State —
      implementiert (Blink 500ms, DECCTCEM); Verifikation = Gate B
- [ ] **Gate B** (mit Task 003): Andreas prüft auf Windows; danach Vergleich
      alt (ansi.cpp/Console) vs. neu — erst dann wird ansi.cpp verworfen