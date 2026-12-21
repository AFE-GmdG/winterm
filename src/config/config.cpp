// Config-Lader: Pfadsuche, YAML-Auswertung, Defaults.
#include "config/config.hpp"

#include "config/yaml.hpp"

#include <windows.h>

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace winterm {
namespace {

std::string exe_directory() {
    wchar_t path[MAX_PATH * 2] = {};
    DWORD n = GetModuleFileNameW(nullptr, path, std::size(path));
    if (n == 0 || n >= std::size(path)) return {};
    std::wstring w(path, n);
    size_t slash = w.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return {};
    w = w.substr(0, slash);
    // UTF-8 zurück (Pfade können Nicht-ASCII enthalten)
    int bytes = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string out(bytes, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), out.data(), bytes, nullptr, nullptr);
    return out;
}

std::string read_file(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

// UTF-8-BOM entfernen (DirectWrite/YAML tolerieren es nicht überall).
void strip_bom(std::string& s) {
    if (s.size() >= 3 && (unsigned char)s[0] == 0xEF &&
        (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF)
        s.erase(0, 3);
}

void apply_shells(const yaml::Value& root, Config& cfg, const std::string& where) {
    const yaml::Value* shells = root.find("shells");
    if (!shells || shells->type != yaml::Value::Type::List)
        throw std::runtime_error(where + ": 'shells' fehlt oder ist keine Liste");

    for (const auto& item : shells->list) {
        if (item.type != yaml::Value::Type::Map)
            throw std::runtime_error(where + ": Shelleneintrag muss eine Map sein");
        ShellEntry e;
        e.id = item.find("id") ? item.find("id")->as_string() : "";
        e.label = item.find("label") ? item.find("label")->as_string() : e.id;
        const yaml::Value* cmd = item.find("command");
        e.command = cmd ? cmd->as_string() : "";
        if (const yaml::Value* args = item.find("args")) {
            if (args->type == yaml::Value::Type::List)
                for (const auto& a : args->list) e.args.push_back(a.as_string());
            else if (!args->is_null() && args->type != yaml::Value::Type::List)
                throw std::runtime_error(where + ": 'args' muss eine Liste sein");
        }
        if (e.id.empty() || e.command.empty())
            throw std::runtime_error(where + ": Shelteintrag braucht 'id' und 'command'");
        // Pfade normalisieren: / → \ (Windows-APIs mögen beides, wir vereinheitlichen)
        for (char& c : e.command) if (c == '/') c = '\\';
        cfg.shells.push_back(std::move(e));
    }
}

} // namespace

Config Config::load(std::string* error) {
    Config cfg;

    std::vector<std::pair<std::string, std::string>> candidates; // (pfad, beschreibung)
    if (const char* profile = std::getenv("USERPROFILE")) {
        candidates.emplace_back(std::string(profile) + "\\.winterm\\config.yml",
                                "Benutzerprofil");
    }
    if (std::string dir = exe_directory(); !dir.empty())
        candidates.emplace_back(dir + "\\config.yml", "Programmverzeichnis");

    std::string content;
    for (auto& [path, why] : candidates) {
        content = read_file(path);
        if (!content.empty()) { cfg.source = path; break; }
    }

    if (content.empty()) {
        // Defaults (identisch mit config.yml.example)
        cfg.shells = {
            {"powershell", "PowerShell 7", R"(C:\Program Files\PowerShell\7\pwsh.exe)", {}},
            {"cmd", "Eingabeaufforderung", R"(C:\Windows\System32\cmd.exe)", {}},
            {"gitbash", "Git Bash", R"(C:\Program Files\Git\bin\bash.exe)", {"-i", "-l"}},
        };
        if (error) error->clear();
        return cfg;
    }

    strip_bom(content);
    try {
        yaml::Value root = yaml::parse(content);
        if (const yaml::Value* ds = root.find("default_shell"))
            cfg.default_shell = ds->as_string(cfg.default_shell);
        apply_shells(root, cfg, cfg.source);
        if (const yaml::Value* font = root.find("font")) {
            if (const yaml::Value* fam = font->find("family")) cfg.font.family = fam->as_string(cfg.font.family);
            if (const yaml::Value* size = font->find("size")) cfg.font.size = size->as_int(cfg.font.size);
            if (const yaml::Value* lig = font->find("ligatures")) cfg.font.ligatures = lig->as_bool(cfg.font.ligatures);
        }
        if (const yaml::Value* sb = root.find("scrollback")) {
            if (const yaml::Value* lines = sb->find("lines")) cfg.scrollback.lines = lines->as_int(cfg.scrollback.lines);
            if (const yaml::Value* alt = sb->find("alt_screen")) cfg.scrollback.alt_screen = alt->as_bool(cfg.scrollback.alt_screen);
            if (cfg.scrollback.lines < 0) cfg.scrollback.lines = 0;
        }
        if (const yaml::Value* win = root.find("window")) {
            if (const yaml::Value* c = win->find("cols")) cfg.window.cols = c->as_int(cfg.window.cols);
            if (const yaml::Value* r = win->find("rows")) cfg.window.rows = r->as_int(cfg.window.rows);
            // Plausibilitäts-Klemmung (legacy conhost meldete bis 9999 Zeilen).
            auto clamp = [](int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); };
            cfg.window.cols = clamp(cfg.window.cols, 20, 512);
            cfg.window.rows = clamp(cfg.window.rows, 5, 512);
        }
        if (const yaml::Value* lg = root.find("log")) {
            if (const yaml::Value* t = lg->find("trace")) cfg.log.trace = t->as_bool(cfg.log.trace);
        }
        if (cfg.shells.empty())
            throw std::runtime_error(cfg.source + ": keine Shells definiert");
    } catch (const std::exception& e) {
        if (error) *error = e.what();
        // Defaults als Rettung:
        cfg.shells = {
            {"powershell", "PowerShell 7", R"(C:\Program Files\PowerShell\7\pwsh.exe)", {}},
            {"cmd", "Eingabeaufforderung", R"(C:\Windows\System32\cmd.exe)", {}},
            {"gitbash", "Git Bash", R"(C:\Program Files\Git\bin\bash.exe)", {"-i", "-l"}},
        };
    }
    return cfg;
}

const ShellEntry* Config::shell() const {
    for (const auto& s : shells)
        if (s.id == default_shell) return &s;
    return shells.empty() ? nullptr : &shells.front();
}

const ShellEntry* Config::find_shell(std::string_view id) const {
    if (id.empty()) return nullptr;
    for (const auto& s : shells)
        if (s.id == id) return &s;
    auto eq_ci = [](std::string_view a, std::string_view b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) {
            unsigned char ca = static_cast<unsigned char>(a[i]);
            unsigned char cb = static_cast<unsigned char>(b[i]);
            if (ca >= 'A' && ca <= 'Z') ca += 'a' - 'A';
            if (cb >= 'A' && cb <= 'Z') cb += 'a' - 'A';
            if (ca != cb) return false;
        }
        return true;
    };
    for (const auto& s : shells)
        if (eq_ci(s.id, id)) return &s;
    return nullptr;
}

} // namespace winterm