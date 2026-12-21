# task_003 — Fenstertitel (`OSC 0` / `OSC 2`)

**Status:** `done` · **US:** [us_008](story.md)

## Ziel
`OSC 0;<title>` und `OSC 2;<title>` (sowohl BEL `0x07` als auch ST `ESC \`) im VT-Parser auswerten und thread-sicher über `Window::set_title` an `SetWindowTextW` weiterreichen.

## Akzeptanzkriterien
- [x] `OSC 0` und `OSC 2` aktualisieren die Win32-Titelleiste (z. B. PowerShell, `mc`, `vim`, `ssh`)
- [x] Abgebrochene OSC-Sequenzen (`ESC` gefolgt von anderem Zeichen als `\`) setzen `State::Escape` sauber fort
- [x] Unit-Tests in `tests/test_vt.cpp` prüfen `OSC 0`, `OSC 2` (ST) und abgebrochene OSC-Sequenzen
