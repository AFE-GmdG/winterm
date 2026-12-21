// YAML-Teilmenge-Parser für winterm (ohne Drittbibliotheken).
//
// Unterstützt: verschachtelte Maps, Listen (auch von Maps), Flow-Listen
// ([a, b], eine Ebene), Strings (quoted/unquoted, Escapes), Booleans,
// Integer, Reals, Kommentare (#).
// Nicht unterstützt: Anker/Aliases, Multi-Document, Flow-Maps ({a: b}),
// Block-Scalar-Header (| >). Bewusste Scope-Entscheidung.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace yaml {

struct Value {
    enum class Type : uint8_t { Null, Bool, Int, Real, String, List, Map };

    Type type = Type::Null;
    bool boolean = false;
    long long integer = 0;
    double real = 0.0;
    std::string text;                          // String-Nutzung
    std::vector<Value> list;                   // List-Nutzung
    std::vector<std::pair<std::string, Value>> map; // Map-Nutzung (Reihenfolge erhalten)

    bool is_null() const { return type == Type::Null; }

    // Map-Zugriff (erstes Matching, sonst nullopt-ähnlich über found).
    const Value* find(std::string_view key) const;

    // Typkonvertierung mit Defaults; bei falschem Typ wird der Default geliefert.
    std::string as_string(std::string_view def = {}) const;
    bool as_bool(bool def = false) const;
    int as_int(int def = 0) const;
};

// Parst ein YAML-Dokument (ein Document, Root ist Map oder List).
// Fehler: throws std::runtime_error mit Zeilennummer.
Value parse(std::string_view source);

} // namespace yaml