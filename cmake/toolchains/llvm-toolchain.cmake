# This toolchain file is not meant to be used directly,
# but to be invoked by CMake preset and GitHub CI.
#
# This toolchain file configures for LLVM family of compiler.
#
# PORTAL_SANITIZER:
# This optional CMake parameter is not meant for public use and is subject to
# change.
# Possible values:
# - MaxSan: configures clang and clang++ to use all available non-conflicting
#           sanitizers.
# - TSan:   configures clang and clang++ to enable the use of thread sanitizer.

include_guard(GLOBAL)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)

if(PORTAL_SANITIZER STREQUAL "MaxSan")
    set(SANITIZER_FLAGS
        "-fsanitize=address -fsanitize=leak -fsanitize=pointer-compare -fsanitize=pointer-subtract -fsanitize=undefined -fsanitize-undefined-trap-on-error"
    )
elseif(PORTAL_SANITIZER STREQUAL "TSan")
    set(SANITIZER_FLAGS "-fsanitize=thread")
endif()

set(CMAKE_C_FLAGS_DEBUG_INIT "${SANITIZER_FLAGS}")
set(CMAKE_CXX_FLAGS_DEBUG_INIT " -Wno-reserved-module-identifier ${SANITIZER_FLAGS}")

set(RELEASE_FLAGS "-O3 ${SANITIZER_FLAGS}")

set(CMAKE_C_FLAGS_RELWITHDEBINFO_INIT "${RELEASE_FLAGS}")
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO_INIT "${RELEASE_FLAGS}")

set(CMAKE_C_FLAGS_RELEASE_INIT "${RELEASE_FLAGS}")
set(CMAKE_CXX_FLAGS_RELEASE_INIT "${RELEASE_FLAGS}")

if(NOT CMAKE_CXX_FLAGS MATCHES "-stdlib=libc\\+\\+")
    string(APPEND CMAKE_CXX_FLAGS " -stdlib=libc++")
endif()

# llvm::adt propagates -fexperimental-library via INTERFACE_COMPILE_OPTIONS. Set it globally so
# CMake's synthesized `std` module BMI is built with the same flags as every consumer.
if(NOT CMAKE_CXX_FLAGS MATCHES "-fexperimental-library")
    string(APPEND CMAKE_CXX_FLAGS " -fexperimental-library")
endif()

find_program(_portal_clangxx NAMES ${CMAKE_CXX_COMPILER})
if(_portal_clangxx)
    file(REAL_PATH "${_portal_clangxx}" _portal_clangxx)
    cmake_path(GET _portal_clangxx PARENT_PATH _portal_llvm_bin)

    # Use the archiver matching the compiler; a GNU binutils `ar` on PATH (e.g. Homebrew) would
    # otherwise be picked up and produce archives the Apple linker rejects.
    find_program(CMAKE_AR NAMES llvm-ar HINTS "${_portal_llvm_bin}" NO_DEFAULT_PATH)
    find_program(CMAKE_RANLIB NAMES llvm-ranlib HINTS "${_portal_llvm_bin}" NO_DEFAULT_PATH)

    # Homebrew LLVM installs libc++ under lib/c++, which `clang++ -print-file-name` does not search,
    # so CMake cannot locate libc++.modules.json for `import std;` on its own.
    if(NOT CMAKE_CXX_STDLIB_MODULES_JSON)
        set(_portal_modules_json "${_portal_llvm_bin}/../lib/c++/libc++.modules.json")
        if(EXISTS "${_portal_modules_json}")
            cmake_path(NORMAL_PATH _portal_modules_json)
            set(CMAKE_CXX_STDLIB_MODULES_JSON "${_portal_modules_json}")
        endif()
    endif()
endif()
