# Task 003 — DirectWrite-Text-Rendering

**Status:** `review` (Gate B ausstehend) · **US:** [us_004](story.md)

## Ziel
`src/render/text.{hpp,cpp}`: DWrite-Factory, Text-Format aus Config
(font.family/size, Fallback "Cascadia Mono"→"Consolas"), Glyph-Atlas-Cache
(IDWriteBitmapRenderTarget oder GlyphRun+D3D11), Cell-Berechnung
(DWRITE_FONT_METRICS: Advance/Baseline/LineSpacing → Zellenmaß).

## Umsetzung (2026-12-20)
- `src/render/text.{hpp,cpp}` — **GlyphRun+D3D11-Weg** (nicht
  IDWriteBitmapRenderTarget, der hätte D2D1 gebraucht): pro Glyph
  `IDWriteGlyphRunAnalysis::CreateAlphaTexture` (8-Bit-Alpha, CPU) →
  eine **BGRA8-Textur** als Atlas (1024², CPU-gemappt, Shelf-Allocator mit
  1px Rand; bei Vollstand Verdopplung auf max. 2048² + Re-Render aller
  Glyphen, Cap geloggt). Cache-Key: (Codepoint, bold, italic).
- **Font-Resolution:** `FindFamilyName` über die Kette
  config-Family → Consolas → Courier New; aufgelöste Familie (Locale en-us)
  + benutztes Kettenglied ins Log. Faces: normal/bold/italic/bold-italic via
  `GetFirstMatchingFont`; fehlendes Style-Face → Warnung + Wiederverwendung.
- **Zellmaß:** `DWRITE_FONT_METRICS` (ascent/descent/lineGap) ×
  `em_px = pt·dpi/72` (`GetDpiForSystem`, per-monitor-aware); Advance aus
  `GetDesignGlyphMetrics('A'/'w')` + **Monospace-Warnung** bei
  Abweichung > 0.5px (max() wird benutzt). Zellenhöhe mind.
  baseline+descent (Anschnitt-Schutz). Alles ins Log (Kickoff-Anforderung).
- **Fallback für fehlende Glyphen:** mingw-w64-11's dwrite.h kennt **kein**
  `IDWriteFontFallback` → manuell deklariert (IID+VTable, MSDN-Werte) und per
  QI an der Factory versucht; falls nicht verfügbar: kuratierte Liste
  (Segoe UI Emoji/Symbol, Microsoft YaHei, Yu Gothic UI, Malgun Gothic,
  Segoe UI) + Blind-Scan der System-Collection (Cap 300). Jeder Fund geloggt
  ("font-fallback: U+XXXX via …"), Faces gecacht pro Codepoint.
- **`font.ligatures`** in config.yml (Default `false`) + Log-Zeile. Echtes
  Shaping ('liga' über Run-Zusammenhänge) braucht us_006 — der Pro-Glyphe-
  Atlas kann per Definition keine Sequenzen formen; dokumentierte Abweichung.
- Wide-Flag: kommt aus us_003 (Grid) und wird in Task 004 respektiert
  (2-Zellen-Streckung) — text.cpp liefert nur die Glyphengeometrie.

## Akzeptanzkriterien
- [ ] Ein Test-String rendert scharf (Glyph-Atlas cached) — implementiert;
      Sichtbarkeit/Schärfe = Gate-B-Test mit Andreas
- [x] Zellenmaß korrekt (Spalten x Zeilen alignment, Monospace-Check) —
      Advance 'A'='w'=16.4px @144DPI (Log 9648), zelle 17x33px, baseline 26px
- [x] **Font-Fallback-Kette** (Kickoff): Cascadia Mono → Consolas → Courier New;
      aufgelöste Familie + Zellmaß (Advance/Baseline/LineSpacing px) ins Log
      — Log 9648: 'Cascadia Mono' → 'Cascadia Mono' ✓; IDWriteFontFallback-QI
      scheiterte wie erwartet → kuratierte Liste + Scan aktiv
- [x] **`IDWriteFontFallback`** für fehlende Zeichen (Emoji/CJK); Wide-Flag
      für Wide-Fallback-Glyphen respektieren — manuell deklariert + Scan-
      Fallback; Wide-Flag in grid_renderer.cpp (Task 004)
- [x] **`font.ligatures`** in config.yml (Default `false`; Andreas: Fira Code
      mit `'liga'`-Feature testbar) — Schalter + Log; Shaping mit us_006

### Testrunde 1 (2026-12-20, Log winterm-9648) — Atlas-Textur-Fehlschlag
- Alles grün bis `create_atlas`: Font-Kette ✓, Metrics ✓ (zelle 17x33px
  @144DPI, Monospace exakt), Fallback-QI wie erwartet unavailable → Scan-Pfad.
  Dann `[ERROR] text: Glyphen-Atlas-Textur fehlgeschlagen` — die Fehlermeldung
  deckte **drei** D3D11-Schritte (CreateTexture2D / CreateSRV / Map) ab.
- **Fix (Diagnose):** jeder Schritt loggt jetzt Name + HRESULT einzeln;
  ctx_-Null wird separat gemeldet. Zusätzlich `tests/probe_atlas.cpp`
  (probe_atlas.exe): reproduziert die Device-Kette von d3d11.cpp standalone
  (flags=0 UND BGRA_SUPPORT-Variante), jeder Schritt mit HRESULT auf stdout.
### Testrunde 2 (2026-12-20, Log winterm-8684) — Map(WRITE_DISCARD) = E_INVALIDARG
- Schritt-Logging hat gezielt zugeslagen: `CreateTexture2D` ✓,
  `CreateShaderResourceView` ✓, **`Map(WRITE_DISCARD)` → 0x80070057
  (E_INVALIDARG)**. VRAM endgültig ausgeschlossen (4 MB Atlas, ~18 GB Budget).
- Probe v2 (`probe_atlas.exe`, S:\…\tests): Test-Matrix auf Windows —
  [1] DEFAULT+SRV: DISCARD/WRITE/NO_OVERWRITE/DO_NOT_WAIT, [2] STAGING:
  READ/READ_WRITE/WRITE/DISCARD, [3] DYNAMIC+SRV: DISCARD×2/NO_OVERWRITE/WRITE,
  [4] CopyResource, [5] Adapter des Default-Devices, [6] Map auf WARP.
  Ergebnis der v1-Probe (Andreas): Device+Textur+SRV alle S_OK, nur der Map-
  Aufruf E_INVALIDARG — sowohl flags=0 als auch BGRA_SUPPORT.
- Fix-Kandidaten (je nach Probe-Ergebnis): Map-Typ WRITE/NO_OVERWRITE statt
  DISCARD, oder Atlas auf USAGE_DYNAMIC umstellen (eine Zeile in create_atlas).

### Testrunde 3 (Probe v2-Ausgabe Andreas) — Ursache: USAGE_DEFAULT unmappbar
- Probe-Matrix-Klartext auf diesem System:
  - **DEFAULT+SRV: ALLE Map-Typen (DISCARD/WRITE/NO_OVERWRITE/DO_NOT_WAIT) →
    E_INVALIDARG** — auch WARP verhält sich so.
  - STAGING: nur WRITE ok (READ/DISCARD/NO_OVERWRITE invalid).
  - **DYNAMIC+SRV: WRITE_DISCARD ok (auch mehrfach), WRITE/NO_OVERWRITE invalid.**
- Fix: Atlas-Textur `USAGE_DEFAULT` → **`USAGE_DYNAMIC`** (Bind/SRV/Map bleiben;
  fachlich der korrekte Ort für CPU-Write/GPU-Read). persistierender Map
  bleibt (kein Re-Map bis zum Wachstum). Log meldet jetzt "BGRA8 DYNAMIC".

### Testrunde 7 / Diagnose-Review (2026-12-20, Log winterm-5112 — Review durch Gemini Neon)
Analyse des nativen `win32-msvc`-Runs (`winterm-5112.log`): Jedes Zeichen — inklusive ASCII und `U+0020` — scheitert bereits in `CreateGlyphRunAnalysis` mit `0x80070057` (`E_INVALIDARG`), und der Atlas bleibt dauerhaft gemappt. Konkrete Ursachen & Fixes:

1. **Bug 1a — `CreateGlyphRunAnalysis` mit `DWRITE_RENDERING_MODE_DEFAULT` → `E_INVALIDARG (0x80070057)`** (`src/render/text.cpp:328` und `:377`):
   - Laut DirectWrite-Spezifikation ist `DWRITE_RENDERING_MODE_DEFAULT` bei `IDWriteFactory::CreateGlyphRunAnalysis` unzulässig und liefert immer `E_INVALIDARG`.
   - **Fix:** Konkreten Modus übergeben (z. B. `DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC` bzw. per `face->GetRecommendedRenderingMode(em_px_, 1.0f, DWRITE_MEASURING_MODE_NATURAL, renderingParams, &mode)` ermitteln). Zusätzlich `const FLOAT adv = 0.0f; run.glyphAdvances = &adv;` setzen.
   - Nebenbei: Das zweite `CreateGlyphRunAnalysis` (`an2`, Zeile 377) ist überflüssig — `analysis` einfach erst nach `CreateAlphaTexture` freigeben.
2. **Bug 1b — Ungültiger `DWRITE_TEXTURE_TYPE`-Wert `kTextureAlphaMap8 = 2`** (`src/render/text.cpp:92-94`):
   - `DWRITE_TEXTURE_TYPE` kennt in DirectWrite nur `DWRITE_TEXTURE_ALIASED_1x1 = 0` (1 Byte/Pixel) und `DWRITE_TEXTURE_CLEARTYPE_3x1 = 1` (3 Bytes/Pixel RGB-Subpixel-Alpha). Wert `2` existiert nicht und liefert ebenfalls `E_INVALIDARG`.
   - **Fix:** Für `DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC` / `NATURAL` muss `DWRITE_TEXTURE_CLEARTYPE_3x1` genutzt werden (Puffergröße `w * h * 3` Bytes; für den Alpha-Kanal der BGRA8-Textur z. B. Graustufen-Mittelwert `(uint8_t)((r + g + b + 1) / 3)` in den Alpha-Kanal schreiben).
3. **Bug 2 — Atlas-Textur wird nie `Unmap()`-ed** (`src/render/text.cpp:266-276`):
   - In D3D11 darf eine per `Map(WRITE_DISCARD)` CPU-gemappte `D3D11_USAGE_DYNAMIC`-Textur nicht gleichzeitig als Shader Resource (`PSSetShaderResources`) gebunden werden — der Sampler liest dann `0` (Alpha `0`), wodurch alle Quads inkl. weißem Texel `(0,0)` für Solid-Cursor unsichtbar bleiben.
   - **Fix (empfohlen):** CPU-seitigen Shadow-Buffer (`std::vector<uint8_t> atlas_cpu_`, Größe `w * h * 4`, weißes Texel bei `(0,0)`) in `Text` pflegen + `bool atlas_dirty_ = true`. Beim Packen neuer Glyphen nur in `atlas_cpu_` schreiben und `atlas_dirty_ = true` setzen. Neue Methode `Text::flush_atlas()` (vor `DrawIndexed` in `GridRenderer::flush` aufrufen): wenn `atlas_dirty_`, dann `Map(WRITE_DISCARD)` → zeilenweise `memcpy` (unter Beachtung von `ms.RowPitch`) → **`Unmap()`** → `atlas_dirty_ = false`. (Alternativ `D3D11_USAGE_DEFAULT` + `UpdateSubresource` pro Glyphen-Rect ohne `Map`.)
4. **Bug 3 — `e.glyph.dx` / `e.glyph.dy` werden für nicht-leere Glyphen nie gesetzt** (`src/render/text.cpp:390-397`):
   - `dx` und `dy` bleiben `0`, sodass alle Buchstaben an der linken oberen Zellenecke kleben statt auf der Baseline.
   - **Fix:** `e.glyph.dx = bounds.left;` und `e.glyph.dy = bounds.top;` setzen. **Wichtig:** Da `CreateGlyphRunAnalysis` bereits `baselineOriginY = static_cast<float>(metrics_.baseline)` erhält, liegt `bounds.top` bereits in zell-relativen Koordinaten (nicht noch einmal `metrics_.baseline` addieren!).
5. **Hinweis zu `IDWriteFontFallback`** (`src/render/text.cpp:222-227`):
   - `IDWriteFontFallback` liegt nicht per `QueryInterface` auf `IDWriteFactory` (QI schlägt daher immer fehl), sondern wird über `IDWriteFactory2::GetSystemFontFallback(&fb)` bezogen.

*(Diagnose erstellt von **Gemini Neon** — viel Erfolg beim Umsetzen, Qwen4!)*

### Diagnose-Fixes umgesetzt (2026-12-20, Qwen4 — alle 5 Punkte oben)
- **1a:** `pack_glyph` nutzt einen konkreten Render-Mode — einmalig in `init()`
  via `GetRecommendedRenderingMode` ermittelt (Fallback `NATURAL_SYMMETRIC`)
  und geloggt ("dwrite: rendering mode …"); `run.glyphAdvances` zeigt auf `0.0f`;
  das überflüssige zweite `CreateGlyphRunAnalysis` (`an2`) ist entfernt —
  EIN Analysis-Objekt für Bounds + Alpha-Textur.
- **1b:** `kTextureAlphaMap8 = 2` gestrichen → `DWRITE_TEXTURE_CLEARTYPE_3x1`
  (bei ALIASED-Mode automatisch `ALIASED_1x1`); Puffer `w*h*3`, Graustufen-
  Mittel `(r+g+b+1)/3` wandert in den Alpha-Kanal.
- **2:** Persistentes `Map` abgelöst: CPU-Shadow `atlas_cpu_` (BGRA8, weißes
  Texel bei (0,0)) + `atlas_dirty_`; neu: `Text::flush_atlas()` (Map
  WRITE_DISCARD → zeilenweiser Copy unter Beachtung von `RowPitch` → **Unmap**).
  Der erste Upload wird einmalig geloggt ("CPU-Shadow → Textur hochgeladen + Unmap").
- **3:** `e.glyph.dx/dy = bounds.left/bounds.top` — jetzt auch im regulären
  Pfad (vorher blieben sie 0 → Glyphen klebten an der Zellenecke); im Leer-
  Glyphen-Fall das doppelte `baseline +` entfernt. *Beobachtung für Testrunde 8:*
  falls Glyphen exakt um die Baseline versetzt sitzen, bedeutet das, dass die
  Bounds baseline-relativ sind → dann einmalig `dy = metrics_.baseline + bounds.top`.
- **5:** `IDWriteFontFallback` jetzt über `IDWriteFactory2::GetSystemFontFallback`
  — **mingw hat das Interface doch, nur in `dwrite_2.h` (nicht `dwrite.h`)!**
  `MapCharacters` läuft über einen neuen `AnalysisSource`
  (`IDWriteTextAnalysisSource` über den 1–2 Zeichen-Buffer). Das alte manuelle
  `IFbFontFallback`-VTable (9-Arg-`MapCharacters` = eigentlich `IDWriteFont-
  Fallback2`-Signatur) ist raus; kuratierte Liste + Collection-Scan bleiben als
  Fallback Stufe 2/3 erhalten. Log: "font-fallback: IDWriteFontFallback via …".
- **Mingw-Falle (Linker):** `DEFINE_GUID` ist im GCC-Pfad von `guiddef.h` nur
  eine Deklaration *ohne* Initialisator → `IID_IDWriteFactory2` /
  `IID_IDWriteTextAnalysisSource` als `_M`-Konstanten manuell definiert
  (Projekt-Konvention, s. alten `IID_IFbFontFallback`).
- **Nebenbei:** `AnalysisSource`-Dtor virtual (`delete this`); Build
  `win32-cross` kompiliert warnungsfrei.