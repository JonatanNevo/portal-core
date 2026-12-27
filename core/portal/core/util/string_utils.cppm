module;

#include "portal/core/log_macros.h"

export module portal.core.util:string_utils;

import enchantum;

import std;
import portal.core.debug;

export namespace portal
{

template<typename T>
    requires std::is_enum_v<T>
auto to_string(const T& value)
{
    return enchantum::to_string(value);
}

template <typename T> requires std::is_enum_v<T>
T from_string(const std::string_view& str)
{
    auto value = enchantum::cast<T>(str);
    PORTAL_ASSERT(value.has_value(), "Invalid enum value: {}", str);
    return value.value_or(T{});
}

} // namespace portal

export template<typename T>
    requires std::is_enum_v<T>
struct std::formatter<T>
{
    static constexpr auto parse(const format_parse_context& ctx) -> decltype(ctx.begin()) { return ctx.begin(); }

    template<typename FormatContext>
    auto format(const T& enum_value, FormatContext& ctx) const
    {
        return format_to(ctx.out(), "{}", portal::to_string<T>(enum_value));
    }
};
