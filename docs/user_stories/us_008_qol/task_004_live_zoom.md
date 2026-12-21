# task_004 — Live-Zoom (`Ctrl + +/-/Num 0` & `Ctrl + Mausrad`)

**Status:** `done` · **US:** [us_008](story.md)

## Ziel
Schriftgröße zur Laufzeit zwischen `6pt` und `48pt` per `Ctrl + +`, `Ctrl + -`, `Ctrl + Num 0` (Nummernblock-Reset auf Config-Größe; `Ctrl+0..9` über den Buchstaben bleiben für Programme frei) und `Ctrl + Mausrad` skalieren, inkl. Neuaufbau von `Text`-Metrik/Atlas und automatischem PTY-/VT-Resize.

## Akzeptanzkriterien
- [x] `Ctrl + +` / `Ctrl + -` / `Ctrl + Num 0` / `Ctrl + Mausrad` ändern die Schriftgröße sofort und ruckelfrei
- [x] Zellanzahl (`cols × rows`) wird bei unveränderter Fenstergröße automatisch an die neue Zellgröße angepasst
