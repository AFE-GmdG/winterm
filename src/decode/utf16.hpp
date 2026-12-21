// UTF-16→UTF-8 inkrementeller Decoder (ConPTY liefert UTF-16).
// Surrogate-Paare können über ReadFile-Chunks getrennt sein → Persistenz.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace winterm::decode {

class Utf16Decoder {
public:
    // Dekodiert input und hängt UTF-8 an *out (out darf leer sein).
    // Unvollständige Sequenzen am Ende bleiben intern gepuffert.
    void feed(const char16_t* data, size_t count, std::string& out);
    void feed(std::u16string_view view, std::string& out) {
        feed(view.data(), view.size(), out);
    }

    void reset() { pending_ = 0; }

private:
    uint32_t pending_ = 0; // halber Surrogate-Paar (0 = keiner)
};

} // namespace winterm::decode