# Winterm — Projekt-Übersicht

> **Startpunkt für jeden neuen Chat.** Diese Datei enthält die wichtigsten Fakten
> über Projekt, Umgebung und Arbeitsweise. Verweise auf Detail-Dokumente unten.

## Was ist Winterm?

Ein natives **Windows-Terminal** in **C++20**, geschrieben weil die vorhandenen
Terminal-Programme unter Windows (conhost, Windowsterminal u. a.) nicht genügen.

**Kern-Stack:**

| Bereich | Technologie |
|---|---|
| Shell-Anbindung | **ConPTY** (`CreatePseudoConsole`) |
| Text-Rendering | **DirectWrite** (Glyph-Atlas, Font-Fallback) |
| Komposition | **Direct3D11** (+ optional DirectComposition) |
| Sprache/Standard | C++20 |
| Build | CMake + Ninja, **Cross-Compile von WSL aus** |
| Zielplattform | **Windows 11 x64, native `.exe`** (keine Linux-Executables) |

**Anforderungen (Priorität in dieser Reihenfolge):**
1. Volle Unicode-Unterstützung (Breite, Combining, Grapheme-Cluster, Shaping)
2. ANSI/VT: Farben, Cursor-Positionierung, Maus, SGR, TUI-Fähigkeit
3. **(Extrem) schnell** — TUI-Apps (vim, htop, fzf …) müssen flüssig laufen

## Umgebung & Toolchain (WSL)

- Arbeitsverzeichnis: `/mnt/s/cpp/winterm` (9P-Mount von `S:\cpp\winterm`)
- Sandbox: bwrap; Bash-Aufrufe brauchen ggf. `unsandboxed`-Retry (besonders bei `/tmp`)
- **Kein sudo/apt** → MinGW wurde per `dpkg -x` entpackt:
  - Compiler: `~/opt/mingw/usr/bin/x86_64-w64-mingw32-g++-win32` (GCC 13.2)
  - mingw-w64 Headers/Libs 11.0.1 (dwrite, d3d11, dxgi, dcomp, d3dcompiler, uuid)
- Zusätzlich vorhanden: clang++ 18, cmake, ninja, make, pkg-config
- **Kein wine** → `.exe`-Ausführung testet der User auf der Windows-Seite

**Wichtige Compile-Flags:**
```
-D_WIN32_WINNT=0x0A00 -DNTDDI_VERSION=0x0A000006   # ConPTY-Deklarationen freischalten
-finput-charset=UTF-8                              # UTF-8-Quellen
-static                                            # statische CRT → nur KERNEL32/msvcrt
```

**Smoke-Tests** (cross-compiliert, verifiziert):
- `tests/hello_unicode.cpp` → Unicode-Konsolenausgabe (äöüß ✓ ─┐┌ █▓▒)
- `tests/probe_conpty_dwrite.cpp` → ConPTY + DirectWrite + D3D11 in einem TU

## Test-Workflow & Logging (wichtig für die Zusammenarbeit)

Der Agent läuft in WSL, die App ist ein Windows-Programm → **kein direkter Testlauf möglich**.

- **User als Windows-Augen:** Agent nennt konkrete Schritte ("starte X, mach Y");
  User kopiert Ausgaben/Dateien zurück (Clipboard oder Datei im Repo/Pfad).
- **Rotierendes PID-Log:** jede Session schreibt `winterm-<pid>.log` nach
  `%USERPROFILE%\.winterm\logs\` (`src/logging/log.cpp`).
  - Ring über **max. 7 Dateien** (älteste werden beim Start gelöscht) → keine Dateiflut
  - Format: `JJJJ-MM-TT hh:mm:ss.mmm [LEVEL] msg` — für den Agenten einfach auswertbar
  - Geloggt werden: Start, geladene Config/Pfad, Shell-Auswahl, Pty-Start/-Exit, Fehler
- **User-Profil auf Windows:** `C:\Users\afe-g` (mit Bindestrich)
- `config.yml.example` → nach `%USERPROFILE%\.winterm\config.yml` kopieren

## Verzeichnislayout

```
winterm/
├── CMakeLists.txt
├── CMakePresets.json
├── cmake/                  # Toolchain-File (mingw-w64-x86_64.toolchain.cmake)
├── src/                    # Programmquellen (plitting folgt mit erster US)
├── build/win32-cross/      # Build-Ausgabe (gitignored)
├── tests/                  # Smoke-Tests, später Unit-Tests
├── docs/
│   ├── intro.md          # ← DIESE Datei (Startpunkt)
│   ├── scrum-board.md    # Board: UserStories, Tasks, Bugs
│   ├── history.md        # Changelog: Version-Bumps, abgeschlossene US
│   ├── user_stories/     # docs/user_stories/<us_xxx>/ (Tasks liegen dort)
│   └── bugs/             # docs/bugs/<bug_xxx>.md
└── SMOKE_TEST.txt        # Erster Cross-Compile-Nachweis
```

## Git-Arbeitsfluss (fest vereinbart)

- Remote **`origin`**: `ssh://andreas@afe-gmdg.de:1022/~/git/winterm.git` (bare, HEAD → `stable`)
- Branches: **`stable`** + **`develop`**
- Jede UserStory lebt in einem Feature-Branch **`us-xxx`**
- Ist `develop` bereits weiter als `us-xxx`, **erst Backmerge `develop` → `us-xxx`**
- **⚠ User-Gate:** Nach Implementierung + Commit auf dem US-Branch pausiere ich.
  Der User prüft (ggf. `winterm.exe` auf der Windows-Seite) und gibt erst dann
  **Go** für den Merge-Flow. Bis dahin wird **nicht** gemerget, **nicht** gepusht
  und **`history.md` nicht berührt** (Board-Status darf bis dahin `review` sein).
- Nach dem Go, in dieser Reihenfolge:
  1. **Squash-Merge `us-xxx` → `develop`**
  2. **`develop` → `stable` per Fast-Forward**
  3. **`history.md` aktualisieren** (Version-Bump, prägnante Zusammenfassung)
  4. **Push von `develop` + `stable`**, US-Branch aufräumen
- Bugs: eigene Branches nach demselben Muster (`bug-xxx`) inkl. User-Gate

## Dokumente

| Datei | Inhalt |
|---|---|
| [scrum-board.md](scrum-board.md) | Aktuelles Board: UserStories, Tasks, Bugs |
| [history.md](history.md) | Eingecheckte Version-Bumps & abgeschlossene UserStories |
| `user_stories/` | Detail-Dokumente je UserStory (inkl. Tasks im Unterordner) |
| `bugs/` | Bug-Dokumente (bei Komplizierten: Unterverzeichnisse) |

## Konventionen

- Markdown-Sprache: **Deutsch**
- UserStory-Format: `docs/user_stories/us_<nr>_<slug>/` mit `story.md` + `task_<nr>_<slug>.md`
- Bug-Format: `docs/bugs/bug_<nr>_<slug>.md`
- Commits: Imperativ, kurz; Scope bei Bedarf (`vt:`, `render:`, `pty:`, `input:`)