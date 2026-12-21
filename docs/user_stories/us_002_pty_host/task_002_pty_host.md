# Task 002 — ConPTY-Host

**Status:** `done` · **US:** [us_002](story.md)

## Ziel
`src/pty/`: CreatePseudoConsole + CreateProcess via PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,
Shell-Kommandozeile aus Config (inkl. Quote-Handling), Resize-Polling.

## Akzeptanzkriterien
- [x] Shell startet in ConPTY, Exit wird erkannt
- [x] ResizePseudoConsole bei Größenänderung
