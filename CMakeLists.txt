cmake_minimum_required(VERSION 4.5.1 FATAL_ERROR)

# Load .env before project() so the vcpkg toolchain picks up VCPKG_BINARY_SOURCES when it loads.
include(cmake/load-env-file.cmake)
portal_load_env_file(".env")

include(cmake/tests_helpers.cmake)

file(READ "VERSION.txt" PROJECT_VERSION)
string(STRIP "${PROJECT_VERSION}" PROJECT_VERSION)
project(portal-core DESCRIPTION "A template for creating portal libraries" LANGUAGES CXX VERSION ${PROJECT_VERSION})

message(STATUS "Configuring ${PROJECT_NAME} - version: ${PROJECT_VERSION}")

find_program(CLANG_TIDY_EXE NAMES "clang-tidy")

if(NOT CLANG_TIDY_EXE)
    message(WARNING "clang-tidy executable not found!")
endif()

function(portal_enable_clang_tidy target)
    if(CLANG_TIDY_EXE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        set_target_properties(${target} PROPERTIES CXX_CLANG_TIDY "${CLANG_TIDY_EXE}")
    endif()
endfunction()

option(
    PORTAL_BUILD_TESTS
    "Enable building tests and test infrastructure. Default: ${PROJECT_IS_TOP_LEVEL}. Values: { ON, OFF }."
    ${PROJECT_IS_TOP_LEVEL}
)

option(
    PORTAL_BUILD_EXAMPLES
    "Enable building examples. Default: ${PROJECT_IS_TOP_LEVEL}. Values: { ON, OFF }."
    ${PROJECT_IS_TOP_LEVEL}
)

set(CMAKE_CXX_SCAN_FOR_MODULES ON)
set(CMAKE_CXX_MODULE_STD ON)

if(PORTAL_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(core)
add_subdirectory(serialization)

add_executable(main main.cpp)
target_link_libraries(main portal-core portal-serialization)
set_target_properties(main PROPERTIES CXX_MODULE_STD ON)
portal_enable_clang_tidy(main)
