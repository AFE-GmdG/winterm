# bug_001 — Resize-Poll-Spam im Log

**Status:** `done` · **Entdeckt:** us_003 (Log winterm-24748, winterm-XXXXX)

##SYMPTOM
`winterm-*.log` wächst auch bei ruhendem Fenster auf hundreds of KB: alle
250ms `resize → 120x512` + tausende `CSIK`-TRACE-Zeilen.

## URSACHE (vermutet)
Der Resize-Thread vergleicht `csbi.dwSize` (Puffergröße, hier 9001 Zeilen bei
legacy conhost) gegen geclampte 512 → endloser Trigger. Zusätzlich rendert
der Konsolen-Renderer bei jedem dirty-Frame die volle Grid-Höhe; pwsh sent
`CSI K` pro Zeile → TRACE-Flut.

## PLAN
In us_004 erledigt sich das weitgehend: WM_SIZE ersetzt den Poll-Thread und
DirectWrite rendert zeilen-/glyphengenau. Danach neu bewerten; ggf. TRACE-Level
abschaltbar machen (config `log.trace`).

## Zwischenstand (us_004, Gate A — 2026-12-20)
- **Teil-ERLEDIGT:** `log.trace`-Schalter ist schon implementiert (config
  `log.trace`, Default `false`) — die CSIK-Flut ist ab jetzt stumm,
  unabhängig vom Poll-Thread.
- **Erledigt (Task 005, Gate C, Log 9080):** Resize-Poll-Thread entfällt mit WM_SIZE; Resize-Logs (`wm_size`, `resize`, `swapchain resize`) hinter `log::trace` gelegt.
