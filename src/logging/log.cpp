// Logging-Implementierung (siehe log.hpp).
#include "logging/log.hpp"

#include <windows.h>
#include <io.h>    // _open_osfhandle
#include <fcntl.h> // _O_WRONLY, _O_APPEND

#include <atomic>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>

namespace winterm::log {
namespace {

constexpr int kMaxFiles = 7; // Ring-Größe (älteste werden gelöscht)

std::FILE* file = nullptr;
std::wstring path;
std::once_flag init_once;
std::atomic<bool> active{false};
std::atomic<bool> trace_on{false};

std::wstring logs_directory() {
    const wchar_t* profile = _wgetenv(L"USERPROFILE");
    std::wstring base = profile ? std::wstring(profile) : L".";
    return base + L"\\.winterm\\logs";
}

void write_line(const char* level, std::string_view msg) {
    if (!file || !active.load(std::memory_order_relaxed)) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    std::fprintf(file, "%04d-%02d-%02d %02d:%02d:%02d.%03d [%s] %.*s\n",
                 st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
                 st.wMilliseconds, level, (int)msg.size(), msg.data());
    std::fflush(file);
}

// Älteste winterm-*.log löschen, bis höchstens kMaxFiles existieren.
// Rückgabe: Anzahl fehlgeschlagener Löschungen (für den Caller zum Loggen).
int prune_old_logs() {
    WIN32_FIND_DATAW fd{};
    HANDLE find = FindFirstFileW((logs_directory() + L"\\winterm-*.log").c_str(), &fd);
    if (find == INVALID_HANDLE_VALUE) return 0;

    struct Entry { long long mtime; std::wstring name; };
    std::vector<Entry> entries;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        LARGE_INTEGER li;
        li.HighPart = fd.ftLastWriteTime.dwHighDateTime;
        li.LowPart = fd.ftLastWriteTime.dwLowDateTime;
        entries.push_back(Entry{li.QuadPart, fd.cFileName});
    } while (FindNextFileW(find, &fd));
    FindClose(find);

    if (entries.size() <= (size_t)kMaxFiles) return 0;
    std::sort(entries.begin(), entries.end(),
              [](const Entry& a, const Entry& b) { return a.mtime < b.mtime; });
    int failures = 0;
    for (size_t i = 0; i + kMaxFiles < entries.size(); ++i) {
        if (!DeleteFileW((logs_directory() + L"\\" + entries[i].name).c_str()))
            ++failures; // meist: Log einer laufenden Session; nächster Start erneut
    }
    return failures;
}

} // namespace

void init() {
    std::call_once(init_once, [] {
        CreateDirectoryW(logs_directory().c_str(), nullptr); // ok wenn vorhanden
        const DWORD pid = GetCurrentProcessId();
        path = logs_directory() + L"\\winterm-" + std::to_wstring(pid) + L".log";

        // Öffnen MIT FILE_SHARE_DELETE: dann kann prune_old_logs auch Logs
        // noch laufender Sessions löschen (Delete-Pending), ohne sie zu stören.
        // fopen kann dieses Sharing nicht expressen → CreateFileW + _fdopen.
        HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            const int fd = _open_osfhandle((intptr_t)h, _O_WRONLY | _O_APPEND);
            if (fd != -1) file = _fdopen(fd, "a");
            else CloseHandle(h);
        }
        if (!file) {
            // Rettung: neben die exe (ebenfalls mit Delete-Sharing).
            HANDLE h2 = CreateFileW(L".winterm-fallback.log", GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (h2 != INVALID_HANDLE_VALUE) {
                const int fd = _open_osfhandle((intptr_t)h2, _O_WRONLY | _O_APPEND);
                if (fd != -1) { file = _fdopen(fd, "a"); path = L".winterm-fallback.log"; }
                else CloseHandle(h2);
            }
        }
        if (!file) return; // Logging deaktiviert, App läuft weiter

        active.store(true, std::memory_order_relaxed);
        write_line("INFO", "=== winterm logging start (pid " + std::to_string(pid) + ") ===");

        // Prune NACH dem Öffnen, damit Failure-WARNs ins eigene Log können.
        if (int failures = prune_old_logs(); failures > 0)
            write_line("WARN", "log prune: " + std::to_string(failures) +
                                   " Datei(en) gesperrt/unklar — nächster Start erneut");
    });
}

void shutdown() {
    if (!file) return;
    write_line("INFO", "=== winterm logging end ===");
    std::fclose(file); // schließt auch das fd-Handle
    file = nullptr;
    active.store(false, std::memory_order_relaxed);
}

void trace(std::string_view msg) {
    if (trace_on.load(std::memory_order_relaxed)) write_line("TRACE", msg);
}
void set_trace(bool enabled) { trace_on.store(enabled, std::memory_order_relaxed); }
bool trace_enabled() { return trace_on.load(std::memory_order_relaxed); }
void info(std::string_view msg)  { write_line("INFO", msg); }
void warn(std::string_view msg)  { write_line("WARN", msg); }
void error(std::string_view msg) { write_line("ERROR", msg); }

} // namespace winterm::log