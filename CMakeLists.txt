cmake_minimum_required(VERSION 3.20)
project(numkit_sys VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(NUMKIT_BUILD_TESTS "Build GoogleTest suite" ON)
option(NUMKIT_SYS_BUILD_TESTS "Build GoogleTest suite for numkit/sys" ${NUMKIT_BUILD_TESTS})

include(FetchContent)

# ── Dependency: numkit/value ─────────────────────────────────────────────
if(NOT TARGET numkit_value)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../value/CMakeLists.txt")
        message(STATUS "Using local numkit/value from ${CMAKE_CURRENT_SOURCE_DIR}/../value")
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../value" _deps/numkit_value)
    else()
        FetchContent_Declare(
            numkit_value
            GIT_REPOSITORY https://github.com/numkit/value.git
            GIT_TAG main
        )
        FetchContent_MakeAvailable(numkit_value)
    endif()
endif()

if(NOT TARGET keel::compress)
    find_package(keel_compress QUIET CONFIG)
    if(TARGET keel::keel_compress AND NOT TARGET keel::compress)
        add_library(keel::compress ALIAS keel::keel_compress)
    endif()
endif()
if(NOT TARGET keel::compress)
    set(KEEL_COMPRESS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../../keelcpp/compress/CMakeLists.txt" AND NOT DEFINED FETCHCONTENT_SOURCE_DIR_KEEL_COMPRESS)
        set(FETCHCONTENT_SOURCE_DIR_KEEL_COMPRESS "${CMAKE_CURRENT_SOURCE_DIR}/../../../keelcpp/compress" CACHE PATH "Local keel_compress checkout")
    endif()
    FetchContent_Declare(
        keel_compress
        GIT_REPOSITORY https://github.com/keelcpp/compress.git
        GIT_TAG        420ebbcaae0931f8e248cc7a7bcaf524f12a54c5
    )
    FetchContent_MakeAvailable(keel_compress)
endif()

set(NUMKIT_SYS_SOURCES
    src/vfs.cpp
    src/fs_context.cpp
    src/process.cpp
    src/toolchain.cpp
    src/deflate.cpp
)

add_library(numkit_sys STATIC ${NUMKIT_SYS_SOURCES})

add_library(numkit::sys ALIAS numkit_sys)

target_include_directories(numkit_sys PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_link_libraries(numkit_sys PUBLIC numkit_value PRIVATE keel::compress)

if(MSVC)
    target_compile_options(numkit_sys PRIVATE /W4 /MP /bigobj)
else()
    target_compile_options(numkit_sys PRIVATE -Wall -Wextra -fPIC)
endif()

if(EMSCRIPTEN)
    target_compile_options(numkit_sys PRIVATE -fexceptions)
endif()

if(COMMAND keel_enforce_guidelines)
    set(_NK_SYS_GUIDELINE_DEFS "")
    if(MSVC)
        set(_NK_SYS_GUIDELINE_DEFS COMPILE_DEFINITIONS "__EXCEPTIONS=1")
    endif()
    keel_enforce_guidelines(numkit_sys
        SCOPE ALL
        BAN_RAW_INTS ALL
        ALLOW_STDEXCEPT OFF
        ALLOW_STDEXCEPT_IN_HEADERS OFF
        HEADERS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include"
        ALLOWED_ANGLE_PREFIXES "numkit/"
        STANDALONE_HEADERS ${NUMKIT_SYS_BUILD_TESTS}
        ${_NK_SYS_GUIDELINE_DEFS}
        WARNINGS OFF
    )
endif()

# Installation rules
include(GNUInstallDirs)
install(TARGETS numkit_sys
    EXPORT numkit_sys_targets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

if(NUMKIT_SYS_BUILD_TESTS AND NUMKIT_BUILD_TESTS)
    enable_testing()
    if(NOT TARGET GTest::gtest_main)
        FetchContent_Declare(
            googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG v1.14.0
            GIT_SHALLOW TRUE
        )
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(googletest)
    endif()

    add_executable(numkit_sys_test
        tests/process_test.cpp
        tests/vfs_test.cpp
        tests/lite_context_test.cpp
    )
    target_link_libraries(numkit_sys_test PRIVATE numkit_sys GTest::gtest_main)
    add_test(NAME numkit_sys_test COMMAND numkit_sys_test)
endif()
