//
// Copyright © 2026 Jonatan Nevo.
// Distributed under the MIT license (see LICENSE file).
//

module;

#include "portal/core/core_includes.h"

#ifdef PORTAL_ARCHITECTURE_X86
#include <immintrin.h>
#endif

export module portal.core.concurrency:cpu_relax;

import std;
import portal.core.util;

export namespace portal
{

PORTAL_FORCE_INLINE void cpu_relax()
{
#ifdef PORTAL_ARCHITECTURE_X86
    _mm_pause();
#elif defined(PORTAL_ARCHITECTURE_ARM) && !defined(PORTAL_COMPILER_MSVC)
    __asm__ __volatile__("yield" ::: "memory");
#else
    std::this_thread::yield();
#endif
}
} // namespace portal
