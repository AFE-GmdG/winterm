# Unit-Tests und Benchmarks für winterm (via CTest ausführbar).

# YAML-Parser-Test (us_002): nur Parser-Quellen, keine Win32-Abhängigkeit.
add_executable(test_yaml test_yaml.cpp ../src/config/yaml.cpp)
target_include_directories(test_yaml PRIVATE ../src)
add_test(NAME test_yaml COMMAND test_yaml)

# Decoder-Test (us_003): UTF-16→UTF-8.
add_executable(test_decode_utf16 test_decode_utf16.cpp ../src/decode/utf16.cpp)
target_include_directories(test_decode_utf16 PRIVATE ../src)
add_test(NAME test_decode_utf16 COMMAND test_decode_utf16)

# VT-Parser-Test (us_003/us_006/us_007/us_008): Parser, Grid, Cluster, OSC, Ring-Buffer, DECSET 2026.
add_executable(test_vt test_vt.cpp ../src/vt/vt.cpp ../src/unicode/unicode.cpp)
target_include_directories(test_vt PRIVATE ../src)
add_test(NAME test_vt COMMAND test_vt)

# Input-Test (us_005/us_008): key_to_vt, SGR-1006-Maus, Bracketed Paste, IME, VT-Modes, CLI-Parser.
add_executable(test_input test_input.cpp ../src/ui/keys.cpp ../src/vt/vt.cpp ../src/unicode/unicode.cpp)
target_include_directories(test_input PRIVATE ../src)
add_test(NAME test_input COMMAND test_input)

# Unicode-Testsuite (us_006): UAX #11 Breiten, Graphem-Cluster, VS16, ZWJ.
add_executable(test_unicode test_unicode.cpp ../src/vt/vt.cpp ../src/unicode/unicode.cpp)
target_include_directories(test_unicode PRIVATE ../src)
add_test(NAME test_unicode COMMAND test_unicode)

# TUI-Performance-Benchmark (us_007).
add_executable(bench_tui bench_tui.cpp ../src/vt/vt.cpp ../src/unicode/unicode.cpp)
target_include_directories(bench_tui PRIVATE ../src)