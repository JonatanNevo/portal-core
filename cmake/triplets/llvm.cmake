# Native LLVM triplet: targets the host OS and architecture.
cmake_host_system_information(RESULT _portal_host_arch QUERY OS_PLATFORM)

if(_portal_host_arch MATCHES "^(arm64|aarch64|ARM64)$")
    set(VCPKG_TARGET_ARCHITECTURE arm64)
elseif(_portal_host_arch MATCHES "^(x86_64|AMD64|amd64)$")
    set(VCPKG_TARGET_ARCHITECTURE x64)
else()
    message(FATAL_ERROR "Unsupported host architecture for llvm triplet: ${_portal_host_arch}")
endif()

set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)

set(VCPKG_CMAKE_SYSTEM_NAME ${CMAKE_HOST_SYSTEM_NAME})
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set(VCPKG_OSX_ARCHITECTURES ${VCPKG_TARGET_ARCHITECTURE})
endif()

set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/../toolchains/llvm-toolchain.cmake")
