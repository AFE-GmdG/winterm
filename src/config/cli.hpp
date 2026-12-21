// Kommandozeilen-Parser für winterm (us_008 Task 002).
//
// Unterstützt Desktop-Shortcuts wie:
//   winterm.exe -cmd
//   winterm.exe -gitbash
//   winterm.exe --shell powershell
//   winterm.exe --shell=cmd
//   winterm.exe -s gitbash
#pragma once

#include <string>
#include <vector>

namespace winterm {

struct CliOptions {
    std::string shell_id;
};

inline CliOptions parse_cli(const std::vector<std::string>& args) {
    CliOptions opts;
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a.rfind("--shell=", 0) == 0) {
            opts.shell_id = a.substr(8);
        } else if ((a == "--shell" || a == "-s") && i + 1 < args.size()) {
            opts.shell_id = args[++i];
        } else if (a.size() > 1 && a[0] == '-' && a[1] != '-') {
            opts.shell_id = a.substr(1);
        }
    }
    return opts;
}

} // namespace winterm
