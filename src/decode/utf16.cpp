#include "decode/utf16.hpp"

namespace winterm::decode {

void Utf16Decoder::feed(const char16_t* data, size_t count, std::string& out) {
    for (size_t i = 0; i < count; ++i) {
        uint32_t u = data[i];

        if (pending_) {
            // Wir hatten einen High-Surrogate; jetzt muss ein Low-Surrogate kommen.
            if (u >= 0xDC00 && u <= 0xDFFF) {
                uint32_t cp = 0x10000 + ((pending_ - 0xD800) << 10) + (u - 0xDC00);
                pending_ = 0;
                if (cp < 0x80) out += (char)cp;
                else if (cp < 0x800) {
                    out += (char)(0xC0 | (cp >> 6));
                    out += (char)(0x80 | (cp & 0x3F));
                } else if (cp < 0x10000) {
                    out += (char)(0xE0 | (cp >> 12));
                    out += (char)(0x80 | ((cp >> 6) & 0x3F));
                    out += (char)(0x80 | (cp & 0x3F));
                } else {
                    out += (char)(0xF0 | (cp >> 18));
                    out += (char)(0x80 | ((cp >> 12) & 0x3F));
                    out += (char)(0x80 | ((cp >> 6) & 0x3F));
                    out += (char)(0x80 | (cp & 0x3F));
                }
            } else {
                // Ungültig: verwaisten High-Surrogate werfen, aktuellen neu prüfen.
                pending_ = 0;
                --i; // nicht konsumieren
                continue;
            }
            continue;
        }

        if (u >= 0xD800 && u <= 0xDBFF) { pending_ = u; continue; }

        if (u < 0x80) out += (char)u;
        else if (u < 0x800) {
            out += (char)(0xC0 | (u >> 6));
            out += (char)(0x80 | (u & 0x3F));
        } else if (u < 0x10000) {
            out += (char)(0xE0 | (u >> 12));
            out += (char)(0x80 | ((u >> 6) & 0x3F));
            out += (char)(0x80 | (u & 0x3F));
        } else {
            out += (char)(0xF0 | (u >> 18));
            out += (char)(0x80 | ((u >> 12) & 0x3F));
            out += (char)(0x80 | ((u >> 6) & 0x3F));
            out += (char)(0x80 | (u & 0x3F));
        }
    }
}

} // namespace winterm::decode