# Task 001 — Fenster + wWinMain + Message-Loop

**Status:** `review` · **US:** [us_004](story.md)

## Ziel
`src/ui/window.{hpp,cpp}`: Win32-Fensterklasse ("winterm"), RegisterClass/
CreateWindow, Message-Loop, DPI-Awareness (SetProcessDpiAwarenessContext
PER_MONITOR_AWARE_V2), WM_CLOSE/WM_DESTROY-Pfad. wWinMain ersetzt wmain;
CMake-Link-Option /SUBSYSTEM:WINDOWS + -municode.

## Umsetzung (2026-12-20)
- `src/ui/window.{hpp,cpp}` — Fensterklasse "winterm", `CreateWindowExW` +
  `AdjustWindowRect` (Client-Fläche = cols×cell_w / rows×cell_h px);
  Message-Loop in `wWinMain` (Haupt-Thread). WM_CHAR → `on_text`,
  WM_KEYDOWN/UP → `on_key`, WM_SIZE → `on_resize` (Dedupe gegen identische
  Folgen), WM_CLOSE→WM_DESTROY→`PostQuitMessage`, WM_ERASEBKGND unterdrückt
  (Flip-Swapchain präsentiert drüber). Fenstergröße/DPI ins Log.
- `src/ui/keys.{hpp,cpp}` — Tasten→VT-Sequenzen: Pfeile, Home/End, Einfü/Entf,
  Bild ±, F1–F12 mit xterm-Modifikatorcodes (1+alt+2·shift+4·ctrl). Brücke
  bis us_005; Tab/Enter/Backspace/Esc/Druckzeichen kommen als WM_CHAR durch.
  Achtung mingw: `u""` ist char16_t[], `to_wstring()` wchar_t[] → Zahlen
  zeichenweise anhängen (`append_num`).
- `src/main.cpp` — `wWinMain` statt `wmain`: DPI PER_MONITOR_AWARE_V2 **vor**
  Fenster-Erstellung; Zellmaß-**Schätzung** (Advance≈0.55em, Zeile≈1.3em;
  Task 003 ersetzt sie durch DWRITE_FONT_METRICS + DPI); Konsolen-Pfade
  (Banner/WriteConsole/Resize-Poll-Thread) raus; Shell-Ende → Watcher-Thread
  → `request_close()`; X-Klick bei laufender Shell → `Pty::stop()`.
  Shutdown-Reihenfolge: alive=false → pty.stop → watcher (2s-Timeout,
  sonst detach+Warn) → render.join → d3d.shutdown → log.shutdown.
- `src/pty/pty.{hpp,cpp}` — `Pty::stop()`: PseudoConsole + Input-Pipe schließen,
  **ohne** auf die Shell zu warten (Reader kommt via EOF aus ReadFile).
- CMake: `-mwindows` (GUI-Subsystem, kein Konsolenfenster), Quellen
  ui/window+ui/keys+render/d3d11, Link d3d11+dxgi. Verifiziert: PE32+ GUI,
  Imports nur d3d11/dxgi/USER32/KERNEL32/msvcrt (statisches CRT).

### Testrunde 1 (2026-12-20, Log winterm-23188) — Befunde + Fixes
- **BUG (fixet):** Fenster wurde erzeugt, aber nie gezeigt — `ShowWindow`
  fehlte → unsichtbar, Message-Loop lief ins Leere, Prozess lief weiter
  (Andreas: "kein Fenster aufpoppen", Beendigung unklar). Fix:
  `ShowWindow(SW_SHOW)`+`UpdateWindow`+`SetForegroundWindow` nach Create.
- **Befund:** `wm_size`-Logzeile fehlte komplett (WM_SIZE beim Erstellen
  hitting uns nicht) → px_w/px_h werden jetzt in main.cpp nach Create aus
  `GetClientRect` geseeed; WM_SIZE bleibt der Resize-Pfad.
- **Feature (Wunsch Andreas):** globaler Errorhandler
  (`SetUnhandledExceptionFilter`) loggt Exception-Code+Adresse.
- Testrunde 2: Bestätigung — Fenster sichtbar, `wm_size` im Log, X-Klick
  → `fenster destroy` + komplette Shutdown-Kette (Log winterm-31656).
- DPI-Befund: Fenster meldet 144 DPI (150 %-Skalierung) — Zellmaß-Schätzung
  (10x24 px) ist damit zu klein; echte Skalierung kommt mit Task 003.

## Akzeptanzkriterien
- [x] Fenster erscheint (Titel "winterm", Klasse registriert, Icon optional) —
      Testrunde 2: sichtbar, dunkelgrau
- [x] Doppelklick startet, X/Ctrl+C-behavior sauber (WM_DESTROY → Shutdown) —
      Testrunde 2: X-Klick → komplette Shutdown-Kette im Log
- [x] Log verzeichnet Fenster-Erstellung + Destroy
- [x] Fenstergröße = `window.cols`×`window.rows` aus Config (Default 120×30);
      Zellmaß noch geschätzt, wird in Task 003 durch `DWRITE_FONT_METRICS` ersetzt
- [x] **Gate A** (gemeinsam mit Task 002): Andreas prüft Fenster + einfarbiger
      Frame per Doppelklick; Log genügt für Diagnosen — bestanden (Log 31656)
