# Task 002 — D3D11-Device + Swapchain

**Status:** `review` · **US:** [us_004](story.md)

## Ziel
`src/render/d3d11.{hpp,cpp}`: Device (HARDWARE, Fallback WARP), DXGI-Swapchain
(FLIP_DISCARD, BGRA8), Resize-Handling (ResizeBuffers bei WM_SIZE/DPI),
Render-Ziel-RTV/DSV. RenderInThread bleibt; Fenster-Thread triggert via dirty.

## Umsetzung (2026-12-20)
- `src/render/d3d11.{hpp,cpp}` — `CreateDXGIFactory1`; Adapter-Enumeration
  **vollständig** geloggt (Name/Vendor/Device-Id + VRAM-Budget/-Nutzung via
  `IDXGIAdapter3::QueryVideoMemoryInfo` — Kickoff-Anforderung wegen knappen
  VRAM/RAM auf Andreas' 4090-System). Device: erst **jeder** Adapter
  HARDWARE (Feature-Level 11_1/11_0 angefragt, bekommenes geloggt), sonst
  **WARP**-Fallback mit HRESULT + Begründung im Log. Swapchain
  FLIP_DISCARD/BGRA8/×2 Buffer, `MakeWindowAssociation(NO_ALT_ENTER)`;
  `resize()` = ResizeBuffers + RTV-Neuerstellung (läuft im Render-Thread,
  Log: alt→neu). `render_solid()` = ClearRenderTargetView + Present(1,0)
  (vsync) — Gate-A-Testfeld, Task 004 ersetzt es durchs Grid.
  mingw-Falle: `ClearRenderTargetView` hat hier nur den 2-Arg-Overload.
- Render-Thread (main.cpp): `dirty.exchange` → `d3d.resize` + einfarbiger
  Frame (0xFF1E1E1E); "erster frame präsentiert" wird geloggt.

### Testrunde 1 (2026-12-20, Log winterm-23188) — Befunde + Fixes
- **4 Adapter enumeriert:** RTX 4090 (0x10DE/0x2684), AMD Radeon Graphics
  (0x1002/0x164E), **RTX 4090 erneut**, Microsoft Basic Render Driver.
  Doppelt-4090-Klärung: LUID + DESC-Totalitäten (ded-VRAM/ded-RAM/shared)
  werden jetzt geloggt → Task-Manager-Zahlen (21,8/24 GB, 36,6/47,1 GB)
  sind zugeordnet.
- **"0 MB VRAM genutzt":** `CurrentUsage` ist Segment-Nutzung zum Abfrage-
  zeitpunkt (vor aller Allokation; bei WARP gar keine). Jetzt werden beide
  Segmente (local + shared) plus DESC-Totalitäten geloggt.
- **E_INVALIDARG (0x80070057) bei JEDEM expliziten Adapter** — auch der
  4090. Fix: Zusatzstufe in der Device-Kette
  `pro Adapter HARDWARE → pAdapter=nullptr+HARDWARE (Default-GPU) → WARP`,
  jede Stufe geloggt.

### Testrunde 2 (2026-12-20, Log winterm-31656) — Gate A bestanden ✅
- **Fenster sichtbar + X-Klick sauber:** destroy → message-loop rc=0 →
  render-thread beendet → pty-reader Ende → shell beendet → d3d freigegeben
  → log Ende. Komplette Shutdown-Kette verifiziert.
- **Doppelt-4090 geklärt:** unterschiedliche LUIDs (14AB5:0000 vs. 1CACF:0000),
  identische DESC-Totalitäten (24138 MB ded-VRAM) → **eine physische Karte,
  zwei Adapter-Instanzen** im Enum (Andreas besitzt nur eine 4090).
- **Default-GPU-Stufe zündet:** alle expliziten Adapter blieben bei
  E_INVALIDARG, `pAdapter=nullptr+HARDWARE` lieferte Feature-Level 11_1 →
  echtes Hardware-Device (nicht mehr WARP); Swapchain ohne WARP-Marker.
- **"0 MB genutzt" bleibt korrekt:** CurrentUsage wird vor der ersten
  Allokation abgefragt (und das Testfeld braucht fast keins). Ab Task 004
  (DirectWrite-Atlas) ändert sich das; Task 003 loggt den Stand nach der
  Font-Initialisierung erneut.
- Alt-Adapter-Budget-Befund (nur Doku): ded-VRAM 24138 MB ↔ local-Budget
  17347 MB, ded 485 MB ↔ local-Budget 47978 MB — Budget ≠ Totalität, die
  Zuordnung wirkt vertauscht (evtl. Shared-GPU-Delegation im System);
  für uns harmlos.

### Hinweis aus Diagnose-Review (2026-12-20, Log winterm-5112 — Review durch Gemini Neon)
- **`E_INVALIDARG (0x80070057)` bei expliziten Adaptern geklärt** (`src/render/d3d11.cpp:96-98`): Laut D3D11-Spec muss `DriverType` zwingend `D3D_DRIVER_TYPE_UNKNOWN` sein, sobald `pAdapter != nullptr` übergeben wird. Mit `D3D_DRIVER_TYPE_HARDWARE` + explizitem Adapter liefert `D3D11CreateDevice` immer `E_INVALIDARG` (der Fallback `pAdapter = nullptr` + `D3D_DRIVER_TYPE_HARDWARE` fängt das aktuell nur ab).
- **`D3d::clear()` Farbkanal-Reihenfolge** (`src/render/d3d11.cpp:194-202`): `ClearRenderTargetView` erwartet in D3D11 immer `(R, G, B, A)` — die GPU/Runtime swizzelt für `DXGI_FORMAT_B8G8R8A8_UNORM` automatisch. Aktuell sind R und B vertauscht (fällt beim grauen `#1E1E1E`-Hintergrund nur nicht auf).

## Akzeptanzkriterien
- [ ] Swapchain resized ohne Crash bei Fenster-Resize — (Teil-Check Gate A:
      WM_SIZE+Seed geloggt; Drag-Resize-Test folgt mit Task 005/C)
- [x] Leerer Frame wird präsentiert (Viewport-Test: einfarbig) — Testrunde 2:
      dunkelgraues Fenster sichtbar, "erster frame präsentiert" im Log
- [x] **Logging (Kickoff-Entscheidung):** Adapter-Enumeration (alle Adapter mit
      Name/VendorId/LUID/Totalitäten), gewählter Adapter, VRAM-Stand via
      `DXGI_QUERY_VIDEO_MEMORY_INFO`, WARP-Fallback mit Begründung;
      jedes `ResizeBuffers` mit alt→neu — bestanden (Log 31656): Doppelt-
      4090 + E_INVALIDARG + Default-GPU-Fallback vollständig nachvollziehbar
