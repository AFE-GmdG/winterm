# task_005 — Dynamischer DPI-Wechsel (`WM_DPICHANGED`)

**Status:** `done` · **US:** [us_008](story.md)

## Ziel
Bei `WM_DPICHANGED` (Verschieben zwischen Monitoren unterschiedlicher Skalierung) das vorgeschlagene Fenster-Rechteck übernehmen, `Text` mit der neuen Monitor-DPI neu initialisieren und `AdjustWindowRectExForDpi` beim Erstellen/Resizen nutzen.

## Akzeptanzkriterien
- [x] `WM_DPICHANGED` übernimmt `suggested`-RECT und skaliert Font-Metrik + Glyphen-Atlas auf die neue DPI
- [x] Beim Schließen/Neuaufbau entstehen keine COM-Refcount-Leaks (`faces_[s]` AddRef bei Fallback)
