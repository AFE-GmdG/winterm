# task_002 — CLI-Shell-Auswahl (`-<id>` / `--shell <id>`)

**Status:** `done` · **US:** [us_008](story.md)

## Ziel
Kommandozeilen-Parser (`src/config/cli.hpp`) und `Config::find_shell()`, sodass Desktop-Shortcuts wie `winterm.exe -cmd`, `winterm.exe -gitbash`, `--shell <id>` oder `--shell=<id>` direkt die passende Shell aus `config.yml` starten.

## Akzeptanzkriterien
- [x] `-cmd`, `-gitbash`, `--shell <id>`, `--shell=<id>` und `-s <id>` wählen die Shell aus `config.yml`
- [x] Unbekannte IDs loggen eine Warnung und fallen sauber auf `default_shell` zurück
- [x] Unit-Tests in `tests/test_input.cpp` decken `parse_cli` ab
