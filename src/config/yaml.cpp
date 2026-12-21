// Implementierung des YAML-Teilmenge-Parsers (siehe yaml.hpp).
#include "config/yaml.hpp"

#include <cctype>
#include <cstdlib>
#include <optional>
#include <stdexcept>
#include <string>

namespace yaml {
namespace {

struct Line {
    int number = 0;      // 1-basiert, für Fehlermeldungen
    int indent = 0;      // Leitende Leerzeichen (Tabs zählen als 1, dokumentiert)
    std::string text;    // getrimmt, Kommentar entfernt
};

[[noreturn]] void fail(int number, const std::string& msg) {
    throw std::runtime_error("yaml: Zeile " + std::to_string(number) + ": " + msg);
}

std::string trim(std::string_view s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    return std::string(s);
}

// Entfernt einen Trail-Kommentar (" #...") außerhalb von Quotes.
std::string strip_comment(std::string_view s) {
    bool in_single = false, in_double = false;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '\'' && !in_double) in_single = !in_single;
        else if (c == '"' && !in_single) in_double = !in_double;
        else if (c == '#' && !in_single && !in_double) {
            // Nur Kommentar, wenn Leerzeichen davor (oder Zeilenanfang).
            if (i == 0 || s[i - 1] == ' ' || s[i - 1] == '\t') return std::string(s.substr(0, i));
        }
    }
    return std::string(s);
}

std::vector<Line> tokenize(std::string_view src) {
    std::vector<Line> lines;
    size_t pos = 0;
    int number = 0;
    while (pos <= src.size()) {
        size_t nl = src.find('\n', pos);
        std::string_view raw = src.substr(pos, nl == std::string_view::npos ? std::string_view::npos : nl - pos);
        ++number;
        pos = (nl == std::string_view::npos) ? src.size() + 1 : nl + 1;

        std::string_view body = raw;
        while (!body.empty() && (body.front() == ' ' || body.front() == '\t')) body.remove_prefix(1);
        if (body.empty() || body.front() == '#') continue; // leer oder Kommentar

        int indent = 0;
        while (indent < (int)raw.size() && (raw[indent] == ' ' || raw[indent] == '\t')) ++indent;
        lines.push_back(Line{number, indent, strip_comment(body)});
    }
    return lines;
}

// Entquoted + entescapt einen Strings. Toleriert auch einzelne Backslashes
// in Windows-Pfaden ("\Program" bleibt erhalten, wenn kein bekanntes Escape).
std::string unquote_escapes(std::string_view s) {
    if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') ||
                          (s.front() == '\'' && s.back() == '\''))) {
        s.remove_prefix(1);
        s.remove_suffix(1);
    } else {
        return std::string(s);
    }
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 >= s.size()) { out += s[i]; continue; }
        char e = s[++i];
        switch (e) {
            case 'n': out += '\n'; break;
            case 't': out += '\t'; break;
            case 'r': out += '\r'; break;
            case '0': out += '\0'; break;
            case '\\': out += '\\'; break;
            case '"': out += '"'; break;
            case '\'': out += '\''; break;
            default: out += '\\'; out += e; break; // unbekannt: erhalten
        }
    }
    return out;
}

Value parse_scalar(const std::string& raw);

// Flow-Liste ["a", "b"] parsen (eine Ebene verschachtelt, dokumentiert).
// Aufruf nur wenn s mit '[' beginnt und ';'...] endet.
Value parse_flow_list(const std::string& s) {
    Value v;
    v.type = Value::Type::List;
    std::string inner = s.substr(1, s.size() - 2); // [] entfernen
    std::string current;
    int depth = 0;
    bool in_single = false, in_double = false;
    auto flush = [&] {
        std::string item = trim(current);
        if (!item.empty()) v.list.push_back(parse_scalar(item));
        current.clear();
    };
    for (size_t i = 0; i < inner.size(); ++i) {
        char c = inner[i];
        if (c == '\'' && !in_double) in_single = !in_single;
        else if (c == '"' && !in_single) in_double = !in_double;
        if (!in_single && !in_double) {
            if (c == '[') ++depth;
            else if (c == ']') --depth;
            else if (c == ',' && depth == 0) { flush(); continue; }
        }
        current += c;
    }
    flush();
    return v;
}

Value parse_scalar(const std::string& raw) {
    Value v;
    std::string s = trim(raw);
    if (s.empty()) return v; // Null

    if (s.front() == '[' && s.back() == ']') return parse_flow_list(s);

    if (s.front() == '"' || s.front() == '\'') {
        v.type = Value::Type::String;
        v.text = unquote_escapes(s);
        return v;
    }
    if (s == "true" || s == "True" || s == "yes") { v.type = Value::Type::Bool; v.boolean = true; return v; }
    if (s == "false" || s == "False" || s == "no") { v.type = Value::Type::Bool; v.boolean = false; return v; }
    if (s == "null" || s == "~") return v;

    // Zahl? (Integer oder Real)
    bool numeric = !s.empty();
    bool is_real = false;
    size_t i = (s.front() == '+' || s.front() == '-') ? 1 : 0;
    if (i >= s.size()) numeric = false;
    for (; i < s.size(); ++i) {
        char c = s[i];
        if (c == '.') { is_real = true; }
        else if (!std::isdigit(static_cast<unsigned char>(c))) { numeric = false; break; }
    }
    if (numeric) {
        if (is_real) { v.type = Value::Type::Real; v.real = std::strtod(s.c_str(), nullptr); }
        else { v.type = Value::Type::Int; v.integer = std::strtoll(s.c_str(), nullptr, 10); }
        return v;
    }

    v.type = Value::Type::String;
    v.text = s;
    return v;
}

// "key: value" oder "key:" zerlegen. Key darf nicht quoted sein (dokumentiert).
std::optional<std::pair<std::string, std::string>> split_key_value(const std::string& s) {
    size_t colon = std::string::npos;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != ':') continue;
        if (i + 1 == s.size() || s[i + 1] == ' ' || s[i + 1] == '\t') { colon = i; break; }
    }
    if (colon == std::string::npos) return std::nullopt;
    std::string key = trim(s.substr(0, colon));
    if (key.empty()) return std::nullopt;
    return std::pair{key, trim(s.substr(colon + 1))};
}

class Parser {
public:
    explicit Parser(std::vector<Line> lines) : lines_(std::move(lines)) {}

    Value parse_root() {
        if (lines_.empty()) return {};
        int indent = lines_.front().indent;
        Value v = parse_block(indent);
        if (i_ != lines_.size()) fail(lines_[i_].number, "unerwarteter Einzug (root)");
        return v;
    }

private:
    std::vector<Line> lines_;
    size_t i_ = 0;

    bool at_list_item() const {
        return i_ < lines_.size() && lines_[i_].text.rfind("- ", 0) == 0;
    }

    Value parse_block(int indent) {
        if (i_ < lines_.size() && lines_[i_].indent == indent && at_list_item())
            return parse_list(indent);
        return parse_map(indent);
    }

    Value parse_map(int indent) {
        Value v;
        v.type = Value::Type::Map;
        while (i_ < lines_.size() && lines_[i_].indent == indent && !at_list_item()) {
            auto kv = split_key_value(lines_[i_].text);
            if (!kv) fail(lines_[i_].number, "erwartet 'key: value': \"" + lines_[i_].text + "\"");
            const int line_number = lines_[i_].number;
            ++i_;
            if (kv->second.empty()) {
                // Kind-Block?
                if (i_ < lines_.size() && lines_[i_].indent > indent)
                    v.map.emplace_back(kv->first, parse_block(lines_[i_].indent));
                else
                    v.map.emplace_back(kv->first, Value{}); // Null
            } else {
                v.map.emplace_back(kv->first, parse_scalar(kv->second));
            }
            (void)line_number;
        }
        // Einzug-Problem? (Zeile mit Greater-Indent wurde schon konsumiert)
        if (i_ < lines_.size() && lines_[i_].indent > indent)
            fail(lines_[i_].number, "Einzug passt nicht zu erwartetem Block");
        return v;
    }

    Value parse_list(int indent) {
        Value v;
        v.type = Value::Type::List;
        while (i_ < lines_.size() && lines_[i_].indent == indent && at_list_item()) {
            const std::string item = trim(lines_[i_].text.substr(2));
            if (item.empty()) {
                // "- " alone: Kind-Block folgt
                if (i_ + 1 < lines_.size() && lines_[i_ + 1].indent > indent) {
                    ++i_;
                    v.list.push_back(parse_block(lines_[i_].indent));
                } else {
                    fail(lines_[i_].number, "leerer Listeneintrag ohne Kind");
                }
                continue;
            }
            // "- key: value" → Map-Eintrag, dessen erster Eintrag auf der Zeile steht.
            if (split_key_value(item)) {
                const int child_indent = indent + 2; // Position des Keys nach "- "
                lines_[i_] = Line{lines_[i_].number, child_indent, item};
                v.list.push_back(parse_map(child_indent));
                continue;
            }
            // Skalar-Eintrag
            v.list.push_back(parse_scalar(item));
            ++i_;
        }
        return v;
    }
};

} // namespace

const Value* Value::find(std::string_view key) const {
    if (type != Type::Map) return nullptr;
    for (const auto& [k, v] : map)
        if (k == key) return &v;
    return nullptr;
}

std::string Value::as_string(std::string_view def) const {
    switch (type) {
        case Type::String: return text;
        case Type::Int: return std::to_string(integer);
        case Type::Real: return std::to_string(real);
        case Type::Bool: return boolean ? "true" : "false";
        default: return std::string(def);
    }
}

bool Value::as_bool(bool def) const {
    switch (type) {
        case Type::Bool: return boolean;
        case Type::String: return text == "true" || text == "yes" || text == "1";
        case Type::Int: return integer != 0;
        default: return def;
    }
}

int Value::as_int(int def) const {
    switch (type) {
        case Type::Int: return (int)integer;
        case Type::Real: return (int)real;
        case Type::String:
            try { return std::stoi(text); } catch (...) { return def; }
        default: return def;
    }
}

Value parse(std::string_view source) {
    return Parser(tokenize(source)).parse_root();
}

} // namespace yaml