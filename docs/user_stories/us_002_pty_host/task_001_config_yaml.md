# Task 001 — config.yml: Suche, Parser, Defaults

**Status:** `done` · **US:** [us_002](story.md)

## Ziel
Eigener YAML-Teilmenge-Parser (Maps, Listen, Skalars, Kommentare, Quotes) ohne
Drittbibliothek. Config-Suche: `%USERPROFILE%\.winterm\config.yml` →
`<exe>\config.yml` → eingebaute Defaults (powershell/cmd/gitbash).
Shell-Auswahl via `default_shell`, args als Liste, Pfade mit `\` oder `/`.

## Akzeptanzkriterien
- [x] Parser deckt das Beispiel-`config.yml.example` vollständig ab
- [x] Suchreihenfolge + Fehlermeldungen implementiert
- [x] Test `tests/test_yaml.cpp` verifiziert Parser + Loader
