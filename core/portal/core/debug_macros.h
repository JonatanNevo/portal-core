//
// Copyright © 2026 Jonatan Nevo.
// Distributed under the MIT license (see LICENSE file).
//

#pragma once

#include "portal/core/core_includes.h"
#include "portal/core/log_macros.h"

#ifdef PORTAL_COMPILER_MSVC
#define PORTAL_DEBUG_BREAK __debugbreak
#elifdef PORTAL_COMPILER_CLANG
#define PORTAL_DEBUG_BREAK __builtin_debugtrap()
#elif __APPLE__
#pragma clang diagnostic error "-Wdelete-non-abstract-non-virtual-dtor"
#pragma clang diagnostic ignored "-Wnonportable-include-path"
#pragma clang diagnostic ignored "-Wundeclared-selector"
#pragma clang diagnostic ignored "-Wswitch"

#ifdef PORTAL_ARCHITECTURE_ARM
#define PORTAL_DEBUG_BREAK() asm("svc 0");
#elif __clang_major__ >= 6 // XCode 6 and up intel
#define PORTAL_DEBUG_BREAK() __asm { int 3 }
#else
#define PORTAL_DEBUG_BREAK() __debugbreak()
#endif

#else
#define PORTAL_DEBUG_BREAK __builtin_trap()
#endif

#ifdef PORTAL_COMPILER_MSVC
#define PORTAL_DEBUG_BREAK_HELPER PORTAL_DEBUG_BREAK
#else
inline void PORTAL_DEBUG_BREAK_HELPER()
{
    PORTAL_DEBUG_BREAK;
}
#endif

#if !defined(PORTAL_DIST) && !defined(PORTAL_TEST)
#define PORTAL_ENABLE_ASSERTS
#endif


#ifdef PORTAL_ENABLE_ASSERTS
#define PORTAL_ASSERT_MESSAGE_INTERNAL(...) ::portal::debug::print_assert_message(__VA_ARGS__)

#define PORTAL_ASSERT(condition, ...)                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition)) [[unlikely]] /* NOLINT(readability-simplify-boolean-expr) */                                 \
        {                                                                                                              \
            if (PORTAL_ASSERT_MESSAGE_INTERNAL(__VA_ARGS__))                                                           \
                PORTAL_DEBUG_BREAK_HELPER();                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (false)
#else
#define PORTAL_CORE_ASSERT(condition, ...)
#define PORTAL_ASSERT(condition, ...)
#endif
