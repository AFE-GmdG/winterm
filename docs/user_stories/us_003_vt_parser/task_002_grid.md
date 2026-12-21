# Task 002 — Grid + Scrollback (config.yml)

**Status:** `done` · **US:** [us_003](story.md)

## Ziel
Zell-Grid (Zeilen × Spalten, Zelle = Codepoint + Attribute + Wide-Flag) mit
konfigurierbarem Scrollback-Puffer.

## Umfang
- Zellen-Datenmodell (Cache-freundlich, SoA/SoA-light)
- `scrollback_lines` in config.yml (Default z. B. 1000; kleinere Werte für
  schnelle TUIs — Begründung: TUIs scrollen selten "nach oben")
- Resize-Handling (Pty-Resize-Callback → Grid-Resize, Zeilen-Inhalt erhalten)
- Alt-Screen-Modus (DECALTSCR/DECALTN) als getrennter Puffer

## Akzeptanzkriterien
- [x] Grid-Resize ohne Content-Verlust der sichtbaren Region
- [x] Scrollback-Limit greift (älteste Zeilen verfallen)