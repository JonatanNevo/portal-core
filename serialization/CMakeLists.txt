set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE SER_SOURCES CONFIGURE_DEPENDS "portal/serialization/*.cpp")
file(GLOB_RECURSE SER_MODULES CONFIGURE_DEPENDS "portal/serialization/*.cppm")
file(GLOB_RECURSE SER_HEADERS CONFIGURE_DEPENDS "portal/serialization/*.h")

add_library(portal-serialization STATIC)
add_library(portal::serialization ALIAS portal-serialization)
target_sources(
    portal-serialization
    PRIVATE ${SER_SOURCES}
    PUBLIC FILE_SET CXX_MODULES FILES ${SER_MODULES}
    PUBLIC FILE_SET HEADERS FILES ${SER_HEADERS} BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
)
set_target_properties(portal-serialization PROPERTIES CXX_MODULE_STD ON)
portal_enable_clang_tidy(portal-serialization)
target_compile_features(portal-serialization PUBLIC cxx_std_23)
target_link_libraries(portal-serialization PUBLIC portal::core)

if(MSVC)
    target_compile_options(portal-serialization PRIVATE /W4 /WX)
else()
    target_compile_options(
        portal-serialization
        PRIVATE -Wall -Wextra -Wpedantic -Werror -Wno-missing-designated-field-initializers -Wno-error=attributes
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(portal-serialization PRIVATE -Wthread-safety)
    endif()
endif()

if(PORTAL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
