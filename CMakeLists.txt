cmake_minimum_required(VERSION 3.16)

project(StretchCTL VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(STRETCHCTL_BUILD_TESTS "Build automated unit tests" ON)
option(STRETCHCTL_STATIC_RUNTIME "Link runtime statically for standalone portability" ON)

if(MSVC AND STRETCHCTL_STATIC_RUNTIME)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(stretchctl_core STATIC
    src/types.cpp
    src/json.cpp
    src/app_paths.cpp
    src/logger.cpp
    src/config_manager.cpp
    src/scaling_advisor.cpp
    src/display_backend_win32.cpp
    src/profile_manager.cpp
    src/backup_manager.cpp
    src/cli_parser.cpp
    src/formatter.cpp
    src/gui_server.cpp
    src/app.cpp
)

target_include_directories(stretchctl_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(stretchctl_core
    PUBLIC
        STRETCHCTL_VERSION="${PROJECT_VERSION}"
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        _WIN32_WINNT=0x0A00
        WINVER=0x0A00
)

if(MSVC)
    target_compile_options(stretchctl_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(stretchctl_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
    target_link_libraries(stretchctl_core
        PUBLIC
            user32
            gdi32
            dxgi
            advapi32
            shell32
            ws2_32
    )
endif()

add_executable(stretchctl
    src/main.cpp
)

target_link_libraries(stretchctl PRIVATE stretchctl_core)

if(MINGW AND STRETCHCTL_STATIC_RUNTIME)
    target_link_options(stretchctl PRIVATE -static -static-libgcc -static-libstdc++)
endif()

if(STRETCHCTL_BUILD_TESTS)
    enable_testing()

    add_executable(stretchctl_tests
        tests/test_main.cpp
        tests/test_resolution_parsing.cpp
        tests/test_json_and_profiles.cpp
        tests/test_backup_and_rollback.cpp
        tests/test_cli_parser.cpp
        tests/test_mode_index.cpp
        tests/test_unsupported_ops.cpp
    )

    target_include_directories(stretchctl_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/tests
    )

    target_link_libraries(stretchctl_tests PRIVATE stretchctl_core)

    if(MINGW AND STRETCHCTL_STATIC_RUNTIME)
        target_link_options(stretchctl_tests PRIVATE -static -static-libgcc -static-libstdc++)
    endif()

    add_test(NAME StretchCTLUnitTests COMMAND stretchctl_tests)
endif()
