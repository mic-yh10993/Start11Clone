cmake_minimum_required(VERSION 3.20)
project(Start11Clone LANGUAGES C CXX VERSION 3.0.0)

# ──────────────────────────────────────────────
# 静态链接、无 CRT 依赖、WinPE 兼容
# ──────────────────────────────────────────────
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Windows version defines - use Windows 7 for MinGW compatibility
set(WINVER 0x0601)
set(_WIN32_WINNT 0x0601)
set(_WIN32_IE 0x0700)

# ──────────────────────────────────────────────
# 平台 SDK 与链接库 (MinGW provides these via -l; MSVC/Windows SDK in default path)
# ──────────────────────────────────────────────
# Windows SDK doesn't provide CMake config package; libraries are in default search path

# MinGW library names (without lib prefix)
set(EXTRA_LIBS
    kernel32 user32 shell32 comctl32 dwmapi uxtheme ole32 oleaut32 uuid
    version propsys shcore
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
    WINVER=0x0601 _WIN32_WINNT=0x0601
    _WIN32_IE=0x0700
    _CRT_SECURE_NO_WARNINGS
)

# ──────────────────────────────────────────────
# 编译器特定设置
# ──────────────────────────────────────────────
if(MSVC)
    # MSVC 静态链接 /MT - manifest embedded via resource file, not /MANIFEST:EMBED
    target_compile_options(${PROJECT_NAME} PRIVATE
        /MT /GS- /Gy /O2 /Oi /GF /GL
        /Wall /wd4201 /wd4100 /wd4189 /wd4245 /wd4267 /wd4820 /wd5045
    )
    target_link_options(${PROJECT_NAME} PRIVATE
        /LTCG /OPT:REF /OPT:ICF
        /SUBSYSTEM:WINDOWS,5.01 /MANIFEST:NO
    )
    target_compile_options(${PROJECT_NAME} PRIVATE /DWINVER=0x0601 /D_WIN32_WINNT=0x0601)
    target_compile_definitions(${PROJECT_NAME} PRIVATE NOMINMAX)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        RC_COMPILE_OPTIONS "/DWINVER=0x0601 /D_WIN32_WINNT=0x0601"
    )
elseif(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    # MinGW (native or cross-compile) - 静态链接 (禁用 LTO 避免 GCC 内部错误)
    target_compile_options(${PROJECT_NAME} PRIVATE
        -Os -ffunction-sections -fdata-sections
        -fno-exceptions -fno-rtti
        -DWINVER=0x0601 -D_WIN32_WINNT=0x0601
        -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
        -mwindows
    )
    target_link_options(${PROJECT_NAME} PRIVATE
        -Wl,--gc-sections -Wl,--strip-all
        -static -static-libgcc -static-libstdc++
        -Wl,--subsystem,windows
        -mwindows
    )
    # Enable RC compiler for resources (MinGW windres) - use custom command since CMake RC support is buggy
    add_custom_command(
        OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/Start11Clone.rc.o
        COMMAND x86_64-w64-mingw32-windres
            -DWINVER=0x0601 -D_WIN32_WINNT=0x0601
            -I ${CMAKE_CURRENT_SOURCE_DIR}/src
            -I ${CMAKE_CURRENT_SOURCE_DIR}/resources
            -i ${CMAKE_CURRENT_SOURCE_DIR}/resources/Start11Clone.rc
            -O coff
            -o ${CMAKE_CURRENT_BINARY_DIR}/Start11Clone.rc.o
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/resources/Start11Clone.rc
            ${CMAKE_CURRENT_SOURCE_DIR}/resources/resource.h
            ${CMAKE_CURRENT_SOURCE_DIR}/resources/manifest.xml
        COMMENT "Compiling Windows resources"
        VERBATIM
    )
    # Add custom target that depends on resource compilation
    add_custom_target(Start11Clone_resources DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/Start11Clone.rc.o)
    add_dependencies(${PROJECT_NAME} Start11Clone_resources)
    # Link the compiled resource object file
    target_link_libraries(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/Start11Clone.rc.o)
endif()

# ──────────────────────────────────────────────
# 安装/打包（可选）
# ──────────────────────────────────────────────
install(TARGETS ${PROJECT_NAME} DESTINATION bin)