# Toolchain-File: mingw-w64 Cross-Compile von WSL aus (Windows 11 x64).
#
# Das Toolset wird per dpkg -x nach $HOME/opt/mingw entpackt (kein sudo).
# Überschreibbar: -DMINGW_ROOT=/pfad/zu/mingw
#
# Aufruf über CMakePresets.json (Preset "win32-cross") oder:
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.toolchain.cmake -G Ninja

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

if(NOT DEFINED MINGW_ROOT)
    set(MINGW_ROOT "$ENV{HOME}/opt/mingw" CACHE PATH "mingw-w64 Installationswurzel")
endif()

set(_bin "${MINGW_ROOT}/usr/bin")

# Compiler / Werkzeuge (Suffix -win32 = Win32-Threads-Variante, passt zu minwin_threads)
set(CMAKE_C_COMPILER   "${_bin}/x86_64-w64-mingw32-gcc-win32"   CACHE FILEPATH "" FORCE)
set(CMAKE_CXX_COMPILER "${_bin}/x86_64-w64-mingw32-g++-win32"   CACHE FILEPATH "" FORCE)
set(CMAKE_RC_COMPILER  "${_bin}/x86_64-w64-mingw32-windres"     CACHE FILEPATH "" FORCE)
set(CMAKE_AR           "${_bin}/x86_64-w64-mingw32-gcc-ar-win32" CACHE FILEPATH "" FORCE)
set(CMAKE_RANLIB       "${_bin}/x86_64-w64-mingw32-gcc-ranlib-win32" CACHE FILEPATH "" FORCE)
set(CMAKE_STRIP        "${_bin}/x86_64-w64-mingw32-strip"       CACHE FILEPATH "" FORCE)

# Libraries/Libs des Toolsets bekannt machen
set(CMAKE_FIND_ROOT_PATH "${MINGW_ROOT}/usr/x86_64-w64-mingw32" "${MINGW_ROOT}/usr")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# Keine pkg-config-Konfusion mit Linux-Libs
if(PKG_CONFIG_FOUND)
    set(ENV{PKG_CONFIG_PATH} "${MINGW_ROOT}/usr/x86_64-w64-mingw32/lib/pkgconfig")
endif()