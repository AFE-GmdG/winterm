// winterm-Konfiguration (config.yml, YAML-Teilmenge via src/config/yaml).
//
// Suchreihenfolge (erste Datei gewinnt):
//   1. %USERPROFILE%\.winterm\config.yml
//   2. <Verzeichnis der winterm.exe>\config.yml
//   3. Eingebaute Defaults (siehe config.cpp)
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace winterm {

struct ShellEntry {
    std::string id;      // Referenz über default_shell
    std::string label;   // Anzeige
    std::string command; // Programm (Pfad; \ oder / ok)
    std::vector<std::string> args;
};

struct FontEntry {
    std::string family = "Cascadia Mono";
    int size = 14;
    // 'liga'-Feature (Fira Code & Co.). Default aus: Ligaturen stören in
    // vim/fzf. Echtes Shaping folgt mit us_006; ab Task 003 nur geloggt.
    bool ligatures = false;
};

struct ScrollbackEntry {
    // Visible-Zeilen, die beim Hochscrollen erhalten bleiben.
    int lines = 1000;
    // Eigener Scrollback für Alt-Screen-Apps (vim/less). Default: aus,
    // da TUIs den vollen Bildschirm nutzen und Scrollback sonst spekulativ ist.
    bool alt_screen = false;
};

struct WindowEntry {
    // Initiale Terminalgröße in Zellen (us_004: natives Fenster statt Konsole).
    // Pixelgröße = Zellen × Zellmaß (Schätzung bis Task 003: DWRITE-Metrics).
    int cols = 120;
    int rows = 30;
};

struct LogEntry {
    // VT-Sequenz-TRACE ins Log (bug_001: CSIK-Flut). Default: aus.
    bool trace = false;
};

struct Config {
    std::string default_shell = "powershell";
    std::vector<ShellEntry> shells;
    FontEntry font;
    ScrollbackEntry scrollback;
    WindowEntry window;
    LogEntry log;

    // Geladene Datei (leer = Defaults). Für Banner/Fehlermeldungen.
    std::string source;

    // Lädt Config; bei Lesefehler wird *error gesetzt (Pfad + Grund), Defaults
    // bleiben dann gültig. Bei erfolgreichem Load: source gesetzt.
    static Config load(std::string* error = nullptr);

    // Gewählte Shell (default_shell); Fallback: erste Shell. nullptr wenn leer.
    const ShellEntry* shell() const;

    // Shell per id (exakt oder case-insensitiv ASCII) suchen; nullptr wenn unbekannt.
    const ShellEntry* find_shell(std::string_view id) const;
};

} // namespace winterm