// Winterm-Logging: rotierendes, PID-Datei-Log in %USERPROFILE%\.winterm\logs\.
//
// Zielgruppe ist WSL-seitige Fehlersuche: Ich (Agent) kann Windows-Logs aus
//lesen, ohne die App interaktiv laufen zu sehen. Deshalb:
//  - rotierendes Ring-Log (fixe Dateianzahl, keine Million-Kleinstdateien)
//  - jede winterm.exe bekommt eine eigene Datei (PID-getrennt)
//  - Log wird NIE zum Konsolen-Handle geschrieben (sonst StörZeichen im TUI)
//  - Shutdown meldet sich mit Reason → Nachvollziehbarkeit, wie eine Session endete
#pragma once

#include <string>
#include <string_view>

namespace winterm::log {

// Initialisiert Logging: %USERPROFILE%\.winterm\logs\winterm-<pid>.log
// (Fallback auf ./.winterm/logs wenn USERPROFILE fehlt).
// Idempotent; bei Fehlschlag ist Logging deaktiviert, App läuft weiter.
void init();

// Schließt die Datei (ruft shutdown() auf).
void shutdown();

void trace(std::string_view msg);
void info(std::string_view msg);
void warn(std::string_view msg);
void error(std::string_view msg);

// TRACE-Aktivierung (config `log.trace`, Default aus). Die CSIK-Flut aus
// bug_001 (~12k Zeilen/6s) lässt sich so abschalten, ohne den Code anzufassen.
void set_trace(bool enabled);
bool trace_enabled();

} // namespace winterm::log