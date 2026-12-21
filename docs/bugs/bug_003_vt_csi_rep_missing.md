# bug_003 — Fehlende `CSI b` (`REP`) Sequenz verursacht durchscheinenden Hintergrund

**Status:** `done` · **Entdeckt:** `v1.0.1` (`notcurses-demo`)

## Symptom
In schwebenden Boxen und Dialogen scheint der darunterliegende Text durch (z. B. `1601234561.88s2uniblock`, `320ral wi3.67s ooquick`).

## Ursache
`notcurses` optimiert wiederholte Leerzeichen/Zeichen mit der ECMA-48-Sequenz **`CSI <n> b` (`REP` — Repeat preceding graphic character)**. `case 'b'` fehlt in `Vt::csi_dispatch()` (`src/vt/vt.cpp`), wodurch die wiederholten Leerzeichen nicht ins Grid geschrieben werden und alte Zellen stehen bleiben.

## Plan
- Letztes geschriebenes druckbares Zeichen (`last_graphic_cp_`) in `Vt` merken (bei Steuerzeichen/Cursor-Sprüngen ggf. zurücksetzen).
- `case 'b'` in `Vt::csi_dispatch()` implementieren (`n = clamp(arg(0, 1), 1, cols * rows)`-mal `put_codepoint(last_graphic_cp_)`).
- Unit-Test in `tests/test_vt.cpp` ergänzen.
