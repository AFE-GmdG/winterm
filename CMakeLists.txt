cmake_minimum_required(VERSION 3.24)

project(winterm
    VERSION 1.0.4
    DESCRIPTION "Natives Windows-Terminal: ConPTY + DirectWrite + D3D11"
    LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --- ConPTY-Deklarationen freischalten (mingw-w64 11 guardet sie mit NTDDI) ---
add_compile_definitions(
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE
    _WIN32_WINNT=0x0A00
    NTDDI_VERSION=0x0A000006)

if(MSVC)
    add_compile_options(/utf-8)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

# --- Statische CRT: nur KERNEL32/msvcrt + System-DLLs als Laufzeitabhängigkeit ---
if(MINGW)
    add_link_options(-static)
endif()

# --- Hauptprogramm ---
set(WINTERM_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/winterm.ico")
configure_file(resources/winterm.rc.in "${CMAKE_CURRENT_BINARY_DIR}/winterm.rc" @ONLY)

add_executable(winterm
    "${CMAKE_CURRENT_BINARY_DIR}/winterm.rc"
    src/main.cpp
    src/config/config.cpp
    src/config/yaml.cpp
    src/decode/utf16.cpp
    src/logging/log.cpp
    src/pty/pty.cpp
    src/render/d3d11.cpp
    src/render/grid_renderer.cpp
    src/render/text.cpp
    src/ui/clipboard.cpp
    src/ui/keys.cpp
    src/ui/window.cpp
    src/unicode/unicode.cpp
    src/vt/vt.cpp)

target_include_directories(winterm PRIVATE src)

if(MSVC)
    target_compile_options(winterm PRIVATE /W4)
else()
    target_compile_options(winterm PRIVATE
        -finput-charset=UTF-8
        -Wall -Wextra)
endif()

# wWinMain als Einstieg (Unicode) + GUI-Subsystem (kein Konsolenfenster mehr,
# us_004): Fenster statt conhost.
if(MINGW)
    target_link_options(winterm PRIVATE -municode -mwindows)
elseif(MSVC)
    set_target_properties(winterm PROPERTIES WIN32_EXECUTABLE ON)
endif()

target_link_libraries(winterm PRIVATE d3d11 dxgi dwrite d3dcompiler uuid imm32 shell32)

target_compile_definitions(winterm PRIVATE
    WINTERM_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    WINTERM_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    WINTERM_VERSION_PATCH=${PROJECT_VERSION_PATCH})

# --- Tests (Unit-Tests + Benchmark) ---
if(WINTERM_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()