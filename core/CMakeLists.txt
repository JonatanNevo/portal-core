set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(spdlog CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(nfd CONFIG REQUIRED)
find_package(Microsoft.GSL CONFIG REQUIRED)
find_package(glaze CONFIG REQUIRED)
find_package(llvm-adt CONFIG REQUIRED)

include(cmake/glm.cmake)

file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS "portal/core/*.cpp")
file(GLOB_RECURSE CORE_MODULES CONFIGURE_DEPENDS "portal/core/*.cppm")
file(GLOB_RECURSE CORE_HEADERS CONFIGURE_DEPENDS "portal/core/*.h")

file(GLOB_RECURSE HAL_MODULES CONFIGURE_DEPENDS "portal/platform/core/hal/*.cppm")

file(GLOB_RECURSE CORE_WINDOWS_SOURCES CONFIGURE_DEPENDS "portal/platform/core/windows/*.cpp")
file(GLOB_RECURSE CORE_WINDOWS_MODULES CONFIGURE_DEPENDS "portal/platform/core/windows/*.cppm")
file(GLOB_RECURSE CORE_WINDOWS_HEADERS CONFIGURE_DEPENDS "portal/platform/core/windows/*.h")

file(GLOB_RECURSE CORE_MACOS_SOURCES CONFIGURE_DEPENDS "portal/platform/core/macos/*.cpp")
file(GLOB_RECURSE CORE_MACOS_MODULES CONFIGURE_DEPENDS "portal/platform/core/macos/*.cppm")
file(GLOB_RECURSE CORE_MACOS_HEADERS CONFIGURE_DEPENDS "portal/platform/core/macos/*.h")

file(GLOB_RECURSE CORE_LINUX_SOURCES CONFIGURE_DEPENDS "portal/platform/core/linux/*.cpp")
file(GLOB_RECURSE CORE_LINUX_MODULES CONFIGURE_DEPENDS "portal/platform/core/linux/*.cppm")
file(GLOB_RECURSE CORE_LINUX_HEADERS CONFIGURE_DEPENDS "portal/platform/core/linux/*.h")

add_library(portal-core STATIC)
add_library(portal::core ALIAS portal-core)
target_sources(
    portal-core
    PRIVATE ${CORE_SOURCES}
    PUBLIC FILE_SET CXX_MODULES FILES ${CORE_MODULES} ${HAL_MODULES}
    PUBLIC FILE_SET HEADERS FILES ${CORE_HEADERS} BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
)
set_target_properties(portal-core PROPERTIES CXX_MODULE_STD ON)
portal_enable_clang_tidy(portal-core)
target_compile_features(portal-core PUBLIC cxx_std_23)
target_link_libraries(
    portal-core
    PUBLIC glm-module spdlog::spdlog llvm::adt
    PRIVATE nfd::nfd Microsoft.GSL::GSL glaze::glaze
)

if(WIN32)
    if(CORE_WINDOWS_SOURCES OR CORE_WINDOWS_HEADERS OR CORE_WINDOWS_MODULES)
        target_sources(
            portal-core
            PRIVATE ${CORE_WINDOWS_SOURCES}
            PUBLIC FILE_SET CXX_MODULES FILES ${CORE_WINDOWS_MODULES}
            PUBLIC FILE_SET HEADERS FILES ${CORE_WINDOWS_HEADERS} BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
        )
    endif()
elseif(APPLE)
    if(CORE_MACOS_SOURCES OR CORE_MACOS_HEADERS OR CORE_MACOS_MODULES)
        target_sources(
            portal-core
            PRIVATE ${CORE_MACOS_SOURCES}
            PUBLIC FILE_SET CXX_MODULES FILES ${CORE_MACOS_MODULES}
            PUBLIC FILE_SET HEADERS FILES ${CORE_MACOS_HEADERS} BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
        )
    endif()
elseif(UNIX)
    if(CORE_LINUX_SOURCES OR CORE_LINUX_HEADERS OR CORE_LINUX_MODULES)
        target_sources(
            portal-core
            PRIVATE ${CORE_LINUX_SOURCES}
            PUBLIC FILE_SET CXX_MODULES FILES ${CORE_LINUX_MODULES}
            PUBLIC FILE_SET HEADERS FILES ${CORE_LINUX_HEADERS} BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
        )
    endif()
else()
    message(FATAL_ERROR "Unsupported platform")
endif()

if(MSVC)
    target_compile_options(portal-core PRIVATE /W4 /WX)
else()
    target_compile_options(
        portal-core
        PRIVATE -Wall -Wextra -Wpedantic -Werror -Wno-missing-designated-field-initializers -Wno-error=attributes
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(portal-core PRIVATE -Wthread-safety)
    endif()
endif()

target_compile_definitions(
    portal-core
    PUBLIC
        $<BUILD_INTERFACE:$<$<CONFIG:Debug>:PORTAL_DEBUG>>
        $<BUILD_INTERFACE:$<$<CONFIG:RelWithDebInfo>:PORTAL_DEVELOPMENT>>
        $<BUILD_INTERFACE:$<$<CONFIG:Release>:PORTAL_DIST>>
    INTERFACE
        $<INSTALL_INTERFACE:$<$<CONFIG:Debug>:PORTAL_DEBUG>>
        $<INSTALL_INTERFACE:$<$<CONFIG:RelWithDebInfo>:PORTAL_DEVELOPMENT>>
        $<INSTALL_INTERFACE:$<$<CONFIG:Release>:PORTAL_DIST>>
)

if(PORTAL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
