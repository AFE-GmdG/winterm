# Task 003 — Dekodierung + Pipeline

**Status:** `done` · **US:** [us_003](story.md)

## Ziel
PTY liefert UTF-16 (ConPTY-Konvention) → Decoder → VT-Parser. Pipeline in
main.cpp verdrahten.

## Umfang
- Inkrementeller UTF-16→UTF-8-Decoder (surrogate-pair-aware; keine
  Block-Grenzen-Probleme)
- Verdrahtung: Pty-Output-Callback → Decoder → Vt::feed()
- Logging-Hooks (TRACE für geparste Sequenzen, INFO für Lifecycle)

## Akzeptanzkriterien
- [x] Emojis/Surrogates überleben die Pipeline (Test)
- [x] Chunked-Input (beliebige ReadFile-Grenzen) dekodiert korrekt