# Task 004 — Typtest + Unit-Tests

**Status:** `done` · **US:** [us_003](story.md)

## Ziel
Parser + Grid verifizierbar machen — mit unserem WSL/Windows-Workflow.

## Umfang
- `tests/test_vt.cpp`: Sequenzen rein, Grid-Zustand prüfen (läuft nativ UND
  cross-compiliert, wie test_yaml)
- `tests/test_decode_utf16.cpp`: Decoder-Tests (surrogates, chunked)
- `winterm.exe`-Typtest: pwsh-Farben/Cursor, `vim`/`htop` (TUI), `more`/`less`
  (Alt-Screen), Scrollback-Verhalten

## Akzeptanzkriterien
- [x] test_vt + test_decode_utf16 PASS (nativ, ASan)
- [ ] User-Typtest auf Windows bestanden (offen — User-Gate)