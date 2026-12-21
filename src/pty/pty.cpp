// ConPTY-Host-Implementierung (siehe pty.hpp).
#include "pty/pty.hpp"

#include "decode/utf16.hpp"
#include "logging/log.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <cstring>
#include <vector>

namespace winterm {
namespace {

std::wstring quote_arg(const std::wstring& s) {
    if (s.find_first_of(L" \t\"") == std::wstring::npos) return s;
    std::wstring out = L"\"";
    for (size_t i = 0; i < s.size(); ++i) {
        size_t backslashes = 0;
        while (i < s.size() && s[i] == L'\\') { ++i; ++backslashes; }
        if (i == s.size()) { out.append(backslashes * 2, L'\\'); break; }
        if (s[i] == L'"') out.append(backslashes * 2 + 1, L'\\');
        else out.append(backslashes, L'\\');
        out += s[i];
    }
    out += L'"';
    return out;
}

std::wstring build_command_line(const std::wstring& command,
                                const std::vector<std::wstring>& args) {
    std::wstring cmdline = quote_arg(command);
    for (const auto& a : args) {
        cmdline += L' ';
        cmdline += quote_arg(a);
    }
    return cmdline;
}

} // namespace

Pty::~Pty() {
    if (reader_.joinable()) reader_.join();
    if (pty_) ClosePseudoConsole(pty_);
    if (process_) CloseHandle(process_);
    if (input_write_ != INVALID_HANDLE_VALUE) CloseHandle(input_write_);
    if (output_read_ != INVALID_HANDLE_VALUE) CloseHandle(output_read_);
}

bool Pty::start(const Options& opts, OutputCallback on_output) {
    on_output_ = std::move(on_output);

    HANDLE input_read = INVALID_HANDLE_VALUE, input_write = INVALID_HANDLE_VALUE;
    HANDLE output_read = INVALID_HANDLE_VALUE, output_write = INVALID_HANDLE_VALUE;
    if (!CreatePipe(&input_read, &input_write, nullptr, 0)) return false;
    if (!CreatePipe(&output_read, &output_write, nullptr, 0)) {
        CloseHandle(input_read); CloseHandle(input_write);
        return false;
    }

    // WICHTIG: Die PseudoConsole bekommt das READ-End des Input-Pipes und
    // das WRITE-End des Output-Pipes (PCon schreibt Shellausgabe hinein,
    // wir lesen vom Read-End). Der Client behält input_write + output_read.
    if (CreatePseudoConsole(opts.size, input_read, output_write, 0, &pty_) != S_OK) {
        CloseHandle(input_read); CloseHandle(input_write);
        CloseHandle(output_read); CloseHandle(output_write);
        return false;
    }
    // Pty-Seiten der Pipes gehören zur PseudoConsole; Client behält nur
    // input_write_ (schreiben) und output_read_ (lesen).
    CloseHandle(input_read);
    CloseHandle(output_write);
    input_write_ = input_write;
    output_read_ = output_read;

    // Prozess über PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE starten.
    SIZE_T attr_size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attr_size);
    std::vector<unsigned char> attr_storage(attr_size);
    LPPROC_THREAD_ATTRIBUTE_LIST attr =
        reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attr_storage.data());
    if (!InitializeProcThreadAttributeList(attr, 1, 0, &attr_size)) {
        ClosePseudoConsole(pty_); pty_ = nullptr;
        CloseHandle(input_write_); input_write_ = INVALID_HANDLE_VALUE;
        CloseHandle(output_read_); output_read_ = INVALID_HANDLE_VALUE;
        return false;
    }
    UpdateProcThreadAttribute(attr, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,
                              pty_, sizeof(pty_), nullptr, nullptr);

    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof(si);
    si.lpAttributeList = attr;

    const std::wstring cmdline = build_command_line(opts.command, opts.args);
    std::vector<wchar_t> cmdline_mut(cmdline.begin(), cmdline.end());
    cmdline_mut.push_back(L'\0');

    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(
        nullptr, cmdline_mut.data(), nullptr, nullptr, FALSE,
        EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr,
        &si.StartupInfo, &pi);
    if (ok) {
        process_ = pi.hProcess;
        CloseHandle(pi.hThread);
    }

    DeleteProcThreadAttributeList(attr);

    if (!ok) {
        ClosePseudoConsole(pty_); pty_ = nullptr;
        CloseHandle(input_write_); input_write_ = INVALID_HANDLE_VALUE;
        CloseHandle(output_read_); output_read_ = INVALID_HANDLE_VALUE;
        return false;
    }

    alive_.store(true, std::memory_order_release);
    reader_ = std::thread([this] {
        std::vector<uint8_t> buf(65536);
        DWORD got = 0;
        long long chunks = 0, total_bytes = 0;
        while (alive_.load(std::memory_order_acquire)) {
            if (!ReadFile(output_read_, buf.data(), (DWORD)buf.size(), &got, nullptr) || got == 0)
                break; // Pipe gebrochen (Shell beendet) oder Fehler
            ++chunks;
            total_bytes += got;
            if (winterm::log::trace_enabled()) {
                std::string head(reinterpret_cast<const char*>(buf.data()), std::min<size_t>(got, 240));
                std::string esc;
                esc.reserve(head.size());
                for (const char ch : head) {
                    const uint8_t u = static_cast<uint8_t>(ch);
                    if (u >= 0x20 && u < 0x7F) esc += static_cast<char>(u);
                    else {
                        char b[8];
                        std::snprintf(b, sizeof(b), "\\x%02X", u);
                        esc += b;
                    }
                }
                winterm::log::trace("pty-chunk[" + std::to_string(chunks) + "]: " +
                                    std::to_string(got) + "B: " + esc);
            }
            // Kodierung Auto-Detect: ConPTY liefert hier (beobachtet!) rohe
            // ASCII/UTF-8-Bytes, sonst wäre es UTF-16LE. UTF-16LE von
            // AskiText hat every-other-Byte = 0 → davon trennt es sich sauber.
            const bool has_nuls = std::memchr(buf.data(), 0, got) != nullptr;
            if (!has_nuls) {
                // 8-Bit-Pfad: direkt als UTF-8 durchreichen.
                if (chunks == 1)
                    winterm::log::info("pty: 8-bit/utf8 pipe erkannt");
                on_output_(std::string_view(reinterpret_cast<const char*>(buf.data()), got));
            } else {
                // UTF-16LE-Pfad → UTF-8 dekodieren (chunk-robust).
                const size_t chars = got / sizeof(wchar_t);
                decode_.feed(reinterpret_cast<const char16_t*>(buf.data()), chars, utf8_);
                on_output_(utf8_);
                utf8_.clear();
            }
        }
        winterm::log::info("pty-reader beendet (" + std::to_string(chunks) + " chunks, " +
                           std::to_string(total_bytes) + " bytes, last err=" +
                           std::to_string((long)GetLastError()) + ")");
    });
    return true;
}

void Pty::write(std::string_view utf8) {
    std::lock_guard<std::mutex> lock(write_mutex_);
    if (input_write_ == INVALID_HANDLE_VALUE || utf8.empty()) return;
    if (winterm::log::trace_enabled()) {
        std::string hex, vis;
        for (const char c : utf8) {
            const uint8_t u = static_cast<uint8_t>(c);
            char b[8];
            std::snprintf(b, sizeof(b), "%02X ", static_cast<unsigned>(u));
            hex += b;
            if (u >= 0x20 && u < 0x7F) vis += static_cast<char>(u);
            else if (u == 0x08) vis += "\\b";
            else if (u == 0x0A) vis += "\\n";
            else if (u == 0x0D) vis += "\\r";
            else if (u == 0x09) vis += "\\t";
            else { std::snprintf(b, sizeof(b), "<%02X>", static_cast<unsigned>(u)); vis += b; }
        }
        winterm::log::trace("pty-write: " + hex + "= " + vis);
    }
    const char* p = utf8.data();
    size_t left = utf8.size();
    while (left > 0) {
        DWORD written = 0;
        if (!WriteFile(input_write_, p, (DWORD)left, &written, nullptr) || written == 0)
            break;
        p += written;
        left -= written;
    }
}

void Pty::write(std::u16string_view data) {
    if (data.empty()) return;
    const int n = WideCharToMultiByte(CP_UTF8, 0,
                                      reinterpret_cast<const wchar_t*>(data.data()),
                                      (int)data.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return;
    std::string utf8(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0,
                        reinterpret_cast<const wchar_t*>(data.data()),
                        (int)data.size(), utf8.data(), n, nullptr, nullptr);
    write(std::string_view(utf8));
}

void Pty::close_console() {
    HPCON h = nullptr;
    {
        std::lock_guard<std::mutex> lock(write_mutex_);
        h = pty_;
        pty_ = nullptr;
        if (input_write_ != INVALID_HANDLE_VALUE) {
            CloseHandle(input_write_);
            input_write_ = INVALID_HANDLE_VALUE;
        }
    }
    if (h) ClosePseudoConsole(h);
}

void Pty::resize(COORD size) {
    std::lock_guard<std::mutex> lock(write_mutex_);
    if (pty_) ResizePseudoConsole(pty_, size);
}

void Pty::wait() {
    if (process_) WaitForSingleObject(process_, INFINITE);
    alive_.store(false, std::memory_order_release);
    close_console(); // schließt ConPTY → ReadFile im Reader erhält EOF
    if (reader_.joinable()) reader_.join();
}

void Pty::stop() {
    alive_.store(false, std::memory_order_release);
    close_console();
}

} // namespace winterm