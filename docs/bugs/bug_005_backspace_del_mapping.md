# bug_005 — Backspace sendet `0x08` (`BS`) statt `0x7F` (`DEL`) und löscht ganzes Wort

**Status:** `done` · **Entdeckt:** `v1.0.1` (Log `winterm-24732.log`)

## Symptom
Einmaliges Drücken von `Backspace` in PowerShell (PSReadLine) löscht ein ganzes Wort statt eines einzelnen Zeichens.

## Ursache
`WM_CHAR` liefert für `Backspace` das Byte `0x08` (`BS`), das `winterm` direkt an ConPTY weiterreicht. PSReadLine und moderne VT-/xterm-Terminals erwarten für normales `Backspace` jedoch `0x7F` (`DEL`), während `0x08` (`BS`) für `Ctrl + Backspace` (`BackwardKillWord`) steht.

## Plan
- In `src/ui/keys.cpp` (`key_to_vt`): `VK_BACK` → `0x7F` (`DEL`), `Ctrl + Backspace` → `0x08` (`BS`), `Alt + Backspace` → `\x1B\x7F`.
- In `src/ui/window.cpp` (`WM_CHAR`): `WM_CHAR` mit `0x08`/`0x7F` vom `VK_BACK`-Scancode unterdrücken, damit `Ctrl+H` weiterhin `0x08` sendet.
- Unit-Tests in `tests/test_input.cpp` ergänzen.
