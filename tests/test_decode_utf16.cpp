// Test: UTF-16→UTF-8-Decoder (us_003, Task 003).
// Eigenständig (kein Testrahmen), läuft nativ UND cross-compiliert.
#include "decode/utf16.hpp"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}

} // namespace

int main() {
    winterm::decode::Utf16Decoder dec;

    // Einfaches ASCII.
    {
        std::u16string in = u"abc";
        std::string out;
        dec.feed(in, out);
        check(out == "abc", "ascii");
    }
    // Umlaute (BMP).
    {
        std::u16string in = u"äöüß";
        std::string out;
        dec.feed(in, out);
        check(out == "\xc3\xa4\xc3\xb6\xc3\xbc\xc3\x9f", "umlaute");
    }
    // Surrogate-Paar (Emoji) in EINEM Chunk.
    {
        std::u16string in = u"\U0001F600"; // 😀
        std::string out;
        dec.feed(in, out);
        check(out == "\xF0\x9F\x98\x80", "emoji single chunk");
    }
    // Surrogate über CHUNK-GRENZE getrennt.
    {
        std::u16string a = u"X\U0001F600";
        std::string out;
        std::u16string_view view(a);
        dec.feed(view.substr(0, 2), out); // "X" + High-Surrogate
        check(out == "X", "chunk1 halbes Paar");
        dec.feed(view.substr(2, 2), out); // Low-Surrogate
        check(out == "X\xF0\x9F\x98\x80", "chunk2 completion");
    }
    // Verwaister High-Surrogate am Ende + neuer Anfang.
    {
        std::u16string in(1, (char16_t)0xD83D); // allein: High-Surrogate
        std::string out;
        dec.feed(in, out);
        check(out.empty(), "verwaister surrogate gepuffert");
        std::u16string in2 = std::u16string(1, (char16_t)0xDE00) + u"z";
        dec.feed(in2, out);
        check(out == "\xF0\x9F\x98\x80z", "paar fertig + ascii");
    }
    // Chunks in Einzelzeichen (worst case).
    {
        std::string out;
        std::u16string in = u"ä€\U0001F600";
        for (char16_t c : in) {
            std::u16string one(1, c);
            dec.feed(one, out);
        }
        check(out == "\xc3\xa4\xe2\x82\xac\xf0\x9f\x98\x80", "einzel-chunks");
    }

    std::printf(failures == 0 ? "test_decode_utf16: PASS\n"
                              : "test_decode_utf16: %d FAILURE(n)\n", failures);
    return failures == 0 ? 0 : 1;
}