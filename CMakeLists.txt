cmake_minimum_required(VERSION 3.20)
project(Start11Clone LANGUAGES C CXX VERSION 3.0.0)

# ──────────────────────────────────────────────
# 静态链接、无 CRT 依赖、WinPE 兼容
# ──────────────────────────────────────────────
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Windows version defines
set(WINVER 0x0A00)
set(_WIN32_WINNT 0x0A00)
set(_WIN32_IE 0x0A00)

# ──────────────────────────────────────────────
# 平台 SDK 与链接库 (MinGW provides these via -l)
# ──────────────────────────────────────────────
# WindowsSDK only exists on native Windows; skip when cross-compiling
if(CMAKE_SYSTEM_NAME STREQUAL "Windows" AND NOT CMAKE_CROSSCOMPILING)
    find_package(WindowsSDK REQUIRED)
endif()

# MinGW library names (without lib prefix)
set(EXTRA_LIBS
    kernel32 user32 shell32 comctl32 dwmapi uxtheme ole32 oleaut32 uuid
    shlwapi version propsys shcore
    gdi32 comdlg32 advapi32 powrprof psapi
)

# ──────────────────────────────────────────────
# 源文件
# ──────────────────────────────────────────────
file(GLOB_RECURSE SRC_C  "src/**/*.c")
file(GLOB_RECURSE SRC_CPP "src/**/*.cpp")
file(GLOB_RECURSE SRC_H  "src/**/*.h")
file(GLOB     RES_RC "resources/*.rc")

add_executable(${PROJECT_NAME} WIN32
    ${SRC_C} ${SRC_CPP} ${SRC_H} ${RES_RC}
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/resources
)
target_link_libraries(${PROJECT_NAME} PRIVATE ${EXTRA_LIBS})
target_compile_definitions(${PROJECT_NAME} PRIVATE
    UNICODE _UNICODE
    WINVER=0x0A00 _WIN32_WINNT=0x0A00
    _WIN32_IE=0x0A00
    _CRT_SECURE_NO_WARNINGS
)

# ──────────────────────────────────────────────
# 编译器特定设置
# ──────────────────────────────────────────────
if(MSVC)
    # MSVC 静态链接 /MT
    target_compile_options(${PROJECT_NAME} PRIVATE
        /MT /GS- /Gy /O2 /Oi /GF /GL
        /Wall /wd4201 /wd4100 /wd4189 /wd4245 /wd4267 /wd4820 /wd5045
    )
    target_link_options(${PROJECT_NAME} PRIVATE
        /LTCG /OPT:REF /OPT:ICF /NODEFAULTLIB:libcmt /NODEFAULTLIB:msvcrt
        /SUBSYSTEM:WINDOWS,5.01 /MANIFEST:EMBED,ID=1
    )
    target_compile_options(${PROJECT_NAME} PRIVATE /DWINVER=0x0A00 /D_WIN32_WINNT=0x0A00)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        RC_COMPILE_OPTIONS "/DWINVER=0x0A00 /D_WIN32_WINNT=0x0A00"
    )
elseif(CMAKE_C_COMPILER_ID STREQUAL "GNU" AND CMAKE_SYSTEM_NAME STREQUAL "Windows")
    # MinGW 交叉编译 - 静态链接 (禁用 LTO 避免 GCC 内部错误)
    target_compile_options(${PROJECT_NAME} PRIVATE
        -Os -ffunction-sections -fdata-sections
        -fno-exceptions -fno-rtti
        -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00
        -Wall -Wextra -Wno-unused-parameter
    )
    target_link_options(${PROJECT_NAME} PRIVATE
        -Wl,--gc-sections -Wl,--strip-all
        -static -static-libgcc -static-libstdc++
        -Wl,--subsystem,windows
    )
endif()

# ──────────────────────────────────────────────
# 安装/打包（可选）
# ──────────────────────────────────────────────
install(TARGETS ${PROJECT_NAME} DESTINATION bin)