# vcpkg's glm port ships glm/glm.cppm (g-truc/glm#1208) but glmConfig.cmake only
# exports header-only imported targets, not a compiled module target. Build one
# ourselves from the shipped source file so `import glm;` works.
get_target_property(GLM_INCLUDE_DIR glm::glm-header-only INTERFACE_INCLUDE_DIRECTORIES)
add_library(glm-module STATIC)
target_sources(
    glm-module
    PUBLIC FILE_SET CXX_MODULES FILES "${GLM_INCLUDE_DIR}/glm/glm.cppm" BASE_DIRS "${GLM_INCLUDE_DIR}"
)
target_link_libraries(glm-module PUBLIC glm::glm)
target_compile_features(glm-module PUBLIC cxx_std_23)
target_compile_definitions(
    glm-module
    PRIVATE
        GLM_FORCE_SWIZZLE
        GLM_FORCE_RADIANS
        GLM_FORCE_CTOR_INIT
        GLM_ENABLE_EXPERIMENTAL
        GLM_FORCE_CXX20
        GLM_FORCE_DEPTH_ZERO_TO_ONE
)
set_target_properties(glm-module PROPERTIES CXX_MODULE_STD ON)
