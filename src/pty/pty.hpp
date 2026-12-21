// ConPTY-Host: startet einen Shell-Prozess in einer PseudoConsole und
// pumpt I/O. ConPTY-Input-Pipe erwartet UTF-8; Output wird automatisch
// erkannt (UTF-8 oder UTF-16LE → UTF-8).
#pragma once

#include <windows.h>

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "decode/utf16.hpp"

namespace winterm {

class Pty {
public:
  struct Options {
    std::wstring command; // Programm (absolute oder via PATH)
    std::vector<std::wstring> args;
    COORD size{80, 24}; // initiale Zellgröße
  };

  // Callback erhält UTF-8-Bytes (Pty normalisiert: ConPTY liefert UTF-16LE,
  // der Reader dekodiert intern — main muss sich um keine Kodierung kümmern).
  using OutputCallback = std::function<void(std::string_view)>;

  ~Pty();
  Pty() = default;
  Pty(const Pty &) = delete;
  Pty &operator=(const Pty &) = delete;

  bool start(const Options &opts, OutputCallback on_output);

  // Schreibt UTF-8 in die Shell (thread-sicher, chunked).
  void write(std::string_view utf8);
  // Konvertiert UTF-16 nach UTF-8 und delegiert an write(std::string_view).
  void write(std::u16string_view data);

  void resize(COORD size);

  // Blockiert bis Shell endet; joined den Reader-Thread.
  void wait();

  // Fordert das Ende an, OHNE auf die Shell zu warten (us_004: Fenster zu,
  // Shell läuft noch). PseudoConsole + Input-Pipe schließen → der Reader
  // kommt aus ReadFile (EOF), wait()/Dtor räumen auf. Idempotent.
  void stop();

  bool running() const { return alive_.load(std::memory_order_acquire); }

private:
  void close_console();

  HPCON pty_ = nullptr;
  HANDLE process_ = nullptr;
  HANDLE input_write_ = INVALID_HANDLE_VALUE; // Client→Pty
  HANDLE output_read_ = INVALID_HANDLE_VALUE; // Pty→Client
  std::function<void(std::string_view)> on_output_;
  decode::Utf16Decoder decode_; // UTF-16LE → UTF-8, chunk-robust
  std::string utf8_;            // Puffer pro Chunk
  std::mutex write_mutex_;  // Serialisiert UI-Thread + Reader-Responder
  std::atomic<bool> alive_{false};
  std::thread reader_;
};

} // namespace winterm
