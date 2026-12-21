// Test: YAML-Teilmenge-Parser (us_002, Task 001).
// Eigenständig (kein Testrahmen): zählt Assertions, gibt Failures aus.
#include "config/yaml.hpp"

#include <cstdio>
#include <stdexcept>
#include <string>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++failures;
    }
}

const char* SAMPLE = R"(
# Kommentarzeile
default_shell: gitbash   # Trail-Kommentar

shells:
  - id: powershell
    label: "PowerShell 7"
    command: "C:\\Program Files\\PowerShell\\7\\pwsh.exe"
  - id: cmd
    label: 'Eingabeaufforderung'
    command: C:/Windows/System32/cmd.exe
  - id: gitbash
    label: "Git Bash"
    command: "C:\\Program Files\\Git\\git-bash.exe"
    args: ["--cd-to-home", "--login"]

font:
  family: "Cascadia Mono"
  size: 14
)";

} // namespace

int main() {
    try {
        yaml::Value root = yaml::parse(SAMPLE);

        check(root.type == yaml::Value::Type::Map, "root ist Map");
        const yaml::Value* ds = root.find("default_shell");
        check(ds && ds->as_string() == "gitbash", "default_shell == gitbash");

        const yaml::Value* shells = root.find("shells");
        check(shells && shells->type == yaml::Value::Type::List, "shells ist Liste");
        check(shells && shells->list.size() == 3, "3 Shells geparst");
        if (shells && shells->list.size() == 3) {
            const auto& ps = shells->list[0];
            check(ps.find("id")->as_string() == "powershell", "shell[0].id");
            check(ps.find("command")->as_string() == R"(C:\Program Files\PowerShell\7\pwsh.exe)",
                  "shell[0].command (Escapes)");

            const auto& gb = shells->list[2];
            const yaml::Value* args = gb.find("args");
            check(args && args->type == yaml::Value::Type::List && args->list.size() == 2,
                  "gitbash.args hat 2 Einträge");
            check(args && args->list[0].as_string() == "--cd-to-home", "args[0]");
        }

        const yaml::Value* font = root.find("font");
        check(font && font->find("family")->as_string() == "Cascadia Mono", "font.family");
        check(font && font->find("size")->as_int() == 14, "font.size == 14");

        // Single-Quote-Label
        const yaml::Value* cmd = shells->list[1].find("label");
        check(cmd && cmd->as_string() == "Eingabeaufforderung", "single-quoted label");

        // Forward-Slash-Pfad bleibt String (Normalisierung macht Config::load)
        check(shells->list[1].find("command")->as_string() == "C:/Windows/System32/cmd.exe",
              "forward-slash command");

        // Fehlertext enthält Zeilennummer
        bool threw = false;
        try { yaml::parse("a:\n  b\n c: 1\n"); } catch (const std::exception&) { threw = true; }
        check(threw, "Einzug-Fehler wirft");
    } catch (const std::exception& e) {
        std::printf("FAIL: unexpected exception: %s\n", e.what());
        ++failures;
    }

    std::printf(failures == 0 ? "test_yaml: PASS\n" : "test_yaml: %d FAILURE(n)\n", failures);
    return failures == 0 ? 0 : 1;
}