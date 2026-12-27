//
// Copyright © 2026 Jonatan Nevo.
// Distributed under the MIT license (see LICENSE file).
//

export module portal.core.debug;

import std;
import portal.core.log;

export namespace portal::debug
{
bool print_assert_message(std::string_view message, std::source_location loc = std::source_location::current());

template<typename... Args>
bool print_assert_message(detail::log_format_string_t<Args...> format, Args&&... args)
{
    const auto message = std::vformat(format.fmt, std::make_format_args(std::forward<Args>(args)...));
    return print_assert_message(std::string_view{message}, format.loc);
}
}// namespace portal::debug
