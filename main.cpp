//
// Copyright © 2026 Jonatan Nevo.
// Distributed under the MIT license (see LICENSE file).
//

import std;
import portal.core;
import portal.serialization.archive;

#include "portal/core/debug_macros.h"

int main()
{
    [[maybe_unused]] const portal::serialization::ArchiveObject a;
    try
    {
        PORTAL_ASSERT(false, "ho shit");
    }
    catch (...)
    {
        std::cout << "Unhandled exception\n";
    }
}
