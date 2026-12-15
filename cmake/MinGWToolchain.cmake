# MinGW-w64 x86_64 Toolchain for CMake
# Usage: cmake -DCMAKE_TOOLCHAIN_FILE=cmake/MinGWToolchain.cmake -B build

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_VERSION 10.0)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

# Cross compilers
set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)
set(CMAKE_AR x86_64-w64-mingw32-gcc-ar)
set(CMAKE_RANLIB x86_64-w64-mingw32-gcc-ranlib)
set(CMAKE_DLLTOOL x86_64-w64-mingw32-dlltool)

# Target environment
set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# MinGW uses GCC-style flags
set(CMAKE_C_FLAGS_INIT "-Os -ffunction-sections -fdata-sections -flto -fno-exceptions")
set(CMAKE_CXX_FLAGS_INIT "-Os -ffunction-sections -fdata-sections -flto -fno-exceptions -fno-rtti")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-Wl,--gc-sections -Wl,--strip-all -static -static-libgcc -static-libstdc++ -Wl,--subsystem,windows")

# Windows version
set(WINVER 0x0A00 CACHE INTERNAL "Target Windows 10+")
set(_WIN32_WINNT 0x0A00 CACHE INTERNAL "Target Windows 10+")
set(_WIN32_IE 0x0A00 CACHE INTERNAL "IE 10+")

# Standards
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Force static CRT
set(CMAKE_SHARED_LIBRARY_LINK_C_FLAGS "")
set(CMAKE_SHARED_LIBRARY_LINK_CXX_FLAGS "")