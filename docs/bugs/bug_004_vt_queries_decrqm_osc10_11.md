# bug_004 — `DECRQM` (`?2026$p`) und `OSC 10/11` Farb-Abfragen unbeantwortet

**Status:** `done` · **Entdeckt:** `v1.0.1` (`notcurses-info`)

## Symptom
`notcurses-info` meldet `sum-` (Synchronized Update Mode nicht erkannt) sowie `no known default fg no known default bg`, obwohl `DECSET 2026` bereits unterstützt wird.

## Ursache
- `DECRQM` (`CSI ? <mode> $ p`) wird in `Vt::csi_dispatch()` (`src/vt/vt.cpp`) noch nicht beantwortet.
- `OSC 10 ; ?` (Default Foreground) und `OSC 11 ; ?` (Default Background) werden in `Vt::osc_dispatch()` noch nicht beantwortet.

## Plan
- `DECRQM` (`fin == "$"` und `final_b == 'p'` mit `priv == "?"`) für bekannte private Modes beantworten (u. a. `2026` → `\x1B[?2026;1$y` bzw. `2$y`).
- `OSC 10 ; ?` und `OSC 11 ; ?` (BEL/ST) mit den konfigurierten Standardfarben (`rgb:c0c0/c0c0/c0c0` bzw. `rgb:1e1e/1e1e/1e1e`) beantworten.
- Unit-Tests in `tests/test_vt.cpp` ergänzen.
