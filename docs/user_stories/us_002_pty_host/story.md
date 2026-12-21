# us_002 — ConPTY-Host

**Status:** `done` · **Branch:** `us-002`

## Ziel
Shell konfigurierbar machen (config.yml) und sie in einer PseudoConsole
starten; I/O bidirektional pumpen. Ergebnis: interaktive Shell im
Konsolenfenster (Typtest), Resize wirkt.

## Akzeptanzkriterien
- [x] `config.yml` in `%USERPROFILE%\.winterm\` bzw. neben der exe wird gefunden
- [x] Eigener YAML-Teilmenge-Parser (keine Drittbibliothek), getestet
- [x] Shell (pwsh/cmd/git-bash) startet in ConPTY, Exit wird erkannt
- [x] Tastatur→Shell und Shell→Anzeige funktionieren (Echo/Typer)
- [x] ResizePseudoConsole bei Größenänderung

## Umsetzung
- `src/config/yaml.{hpp,cpp}` — Parser (Maps, Listen, Flow-Listen, Escapes, Kommentare)
- `src/config/config.{hpp,cpp}` — Pfadsuche, Defaults, Shell-Auflösung
- `src/pty/pty.{hpp,cpp}` — CreatePseudoConsole + PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,
  Reader-Thread, thread-sicheres write(), resize(), wait()
- `src/main.cpp` — Banner, Raw-Input-Mode, Input-/Resize-Threads, CancelSynchronousIo-Shutdown
- `config.yml.example` — Beispielkonfiguration
- `tests/test_yaml.cpp` — Parser-Test (läuft nativ UND cross-compiliert)

## Tasks
- [x] [task_001_config_yaml.md](task_001_config_yaml.md) — config.yml: Suche, Parser, Defaults
- [x] [task_002_pty_host.md](task_002_pty_host.md) — ConPTY-Host
- [x] [task_003_io_pump.md](task_003_io_pump.md) — I/O-Pump
- [x] [task_004_smoke.md](task_004_smoke.md) — Smoke: interaktive Shell