# Task 001 — VT-State-Machine + Sequenzen

**Status:** `done` · **US:** [us_003](story.md)

## Ziel
`src/vt/vt.{hpp,cpp}`: State-Machine über den PTY-Byte-Strom (Ground, Escape,
CSI, OSC, DCS). Decodierte Codes ins Zell-Grid.

## Umfang (Vorschlag)
- Cursor: CUU/CUD/CUF/CUB, CUP/HVP, DECSC/DECRC
- Erase: EL, ED
- SGR: Reset, Bold/Italic/Underline/Inverse, 16 + 256 Farben
  (Truecolor wird geparst, Rendering folgt in us_004)
- Scroll-Region: DECSTBM, IL/DL
- Visible-Cursor: DECTCEM
- Wide-Char-Markierung im Grid (Unicode-Width kommt in us_006, aber die
  Struktur muss jetzt schon 2-spaltige Zellen können)

## Akzeptanzkriterien
- [x] State-Machine parst die obigen Sequenzen robust (inkl. unvollständiger Sequenzen im Stream)
- [x] Trace-Log-Hook für jede geparste Sequenz (WSL-Fehlersuche)