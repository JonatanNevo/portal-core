//
// Created by Jonatan Nevo on 11/6/26.
//

module;

#include <gsl/pointers>


#include "llvm/ADT/SmallVector.h"
#include "portal/core/log_macros.h"

export module portal.serialization.property;

import std.compat;
import portal.core.util;
import portal.core.log;
import portal.core.debug;
import glm;

export namespace portal::serialization
{

enum class PropertyType : uint8_t
{
    binary = 0,
    integer8 = 1,
    integer16 = 2,
    integer32 = 3,
    integer64 = 4,
    integer128 = 5,
    floating32 = 6,
    floating64 = 7,
    character = 8,
    boolean = 9,
    object = 10,
    null_term_string = 11,
    string = 12,
    invalid = 255
};

enum class PropertyContainerType : uint8_t
{
    invalid = 0,
    scalar = 1,
    array = 2,
    string = 3,
    null_term_string = 4,
    vector = 5,
    matrix = 6,
    object = 7,
};

struct PropertyView
{
    BufferView value;
    PropertyType type = PropertyType::invalid;
    PropertyContainerType container_type = PropertyContainerType::invalid;
    size_t elements_number = 0;

    bool operator==(const PropertyView& other) const
    {
        return other.type == type && other.container_type == container_type && other.elements_number == elements_number;
    }
};


struct Property
{
    Buffer value;
    PropertyType type = PropertyType::invalid;
    PropertyContainerType container_type = PropertyContainerType::invalid;
    size_t elements_number = 0;

    bool operator==(const Property& other) const
    {
        return other.type == type && other.container_type == container_type && other.elements_number == elements_number;
    }

    [[nodiscard]] PropertyView view() const
    {
        return {.value = value, .type = type, .container_type = container_type, .elements_number = elements_number};
    }

    operator PropertyView() const { return view(); }
};


constexpr PropertyType get_integer_type(const size_t size)
{
    if (size == sizeof(uint8_t))
        return PropertyType::integer8;
    if (size == sizeof(uint16_t))
        return PropertyType::integer16;
    if (size == sizeof(uint32_t))
        return PropertyType::integer32;
    if (size == sizeof(uint64_t))
        return PropertyType::integer64;
    if (size == sizeof(uint128_t))
        return PropertyType::integer128;
    return PropertyType::invalid;
}

constexpr PropertyType get_float_type(const size_t size)
{
    if (size == sizeof(float))
        return PropertyType::floating32;
    if (size == sizeof(double))
        return PropertyType::floating64;
    return PropertyType::invalid;
}

constexpr size_t get_property_size(const Property& prop)
{
    size_t base_size = 0;
    switch (prop.type)
    {
        case PropertyType::binary:
            base_size = sizeof(std::byte);
            break;
        case PropertyType::integer8:
            base_size = sizeof(std::uint8_t);
            break;
        case PropertyType::integer16:
            base_size = sizeof(std::uint16_t);
            break;
        case PropertyType::integer32:
            base_size = sizeof(std::uint32_t);
            break;
        case PropertyType::integer64:
            base_size = sizeof(std::uint64_t);
            break;
        case PropertyType::integer128:
            base_size = sizeof(uint128_t);
            break;
        case PropertyType::floating32:
            base_size = sizeof(float);
            break;
        case PropertyType::floating64:
            base_size = sizeof(double);
            break;
        case PropertyType::character:
            base_size = sizeof(char);
            break;
        case PropertyType::boolean:
            base_size = sizeof(bool);
            break;
        case PropertyType::object:
            LOG_WARN_NAMED("Reflection", "Attempting to fetch size of object property");
            base_size = 0;
            break;
        case PropertyType::null_term_string:
        case PropertyType::string:
            base_size = sizeof(char);
            break;
        case PropertyType::invalid:
            LOG_WARN_NAMED("Reflection", "Attempting to fetch size of an invalid property");
            base_size = 0;
            break;
    }

    return base_size * prop.elements_number;
}

template<typename T>
concept Vector = requires(T t) {
    typename T::value_type;
    typename T::allocator_type;
    requires std::same_as<T, std::vector<typename T::value_type, typename T::allocator_type>>;
};

template<typename T>
concept SmallVector = requires(T t) {
    typename T::ValueParamT;

    requires std::same_as<T, llvm::SmallVector<typename T::ValueParamT, T::StorageSize>>;
};

template<typename T>
concept String = requires(T t) {
    typename T::value_type;
    typename T::traits_type;
    requires(
            std::same_as<
                    T,
                    std::basic_string<typename T::value_type, typename T::traits_type, typename T::allocator_type>> ||
            std::same_as<T, std::basic_string_view<typename T::value_type, typename T::traits_type>>
    );
};

template<typename T>
concept GlmVec1 = requires(T t) {
    requires std::same_as<T, glm::vec1> || std::same_as<T, glm::dvec1> || std::same_as<T, glm::ivec1>;
};

template<typename T>
concept GlmVec2 = requires(T t) {
    requires std::same_as<T, glm::vec2> || std::same_as<T, glm::dvec2> || std::same_as<T, glm::ivec2>;
};

template<typename T>
concept GlmVec3 = requires(T t) {
    requires std::same_as<T, glm::vec3> || std::same_as<T, glm::dvec3> || std::same_as<T, glm::ivec3>;
};

template<typename T>
concept GlmVec4 = requires(T t) {
    requires std::same_as<T, glm::vec4> || std::same_as<T, glm::dvec4> || std::same_as<T, glm::ivec4>;
};

template<typename T>
concept IsVec = GlmVec1<T> || GlmVec2<T> || GlmVec3<T> || GlmVec4<T>;

template<typename T>
concept GlmMat2 = requires(T t) {
    requires std::same_as<T, glm::mat2x2> || std::same_as<T, glm::dmat2x2> || std::same_as<T, glm::imat2x2>;
};

template<typename T>
concept GlmMat3 = requires(T t) {
    requires std::same_as<T, glm::mat3x3> || std::same_as<T, glm::dmat3x3> || std::same_as<T, glm::imat3x3>;
};

template<typename T>
concept GlmMat4 = requires(T t) {
    requires std::same_as<T, glm::mat4x4> || std::same_as<T, glm::dmat4x4> || std::same_as<T, glm::imat4x4>;
};

template<typename T>
concept IsMatrix = GlmMat2<T> || GlmMat3<T> || GlmMat4<T>;

template<typename T>
concept Map = requires(T t) {
    typename T::key_type;
    typename T::mapped_type;
    typename T::value_type;
    typename T::iterator;
    { t.size() } -> std::same_as<size_t>;
    { t.begin() } -> std::same_as<typename T::iterator>;
    { t.end() } -> std::same_as<typename T::iterator>;
    { t.clear() } -> std::same_as<void>;
    { t.insert_or_assign(std::declval<typename T::key_type>(), std::declval<typename T::mapped_type>()) };
};

template<typename T>
concept IsFundamental = IsMatrix<T> || IsVec<T> || std::integral<T> || std::floating_point<T>;
;

template<typename T>
concept PropertyConcept = Vector<T> || String<T> || Map<T> || IsFundamental<T>;

template<typename T>
consteval PropertyType get_property_type()
{
    if constexpr (std::is_same_v<T, bool>)
    {
        return PropertyType::boolean;
    }
    else if constexpr (std::is_same_v<T, char> || String<T>)
    {
        return PropertyType::character;
    }
    else if constexpr (std::integral<T>)
    {
        return get_integer_type(sizeof(T));
    }
    else if constexpr (std::floating_point<T>)
    {
        return get_float_type(sizeof(T));
    }
    else
    {
        return PropertyType::binary;
    }
}
} // namespace portal::serialization

export template<>
struct std::formatter<portal::serialization::Property>
{
    static constexpr auto parse(const format_parse_context& ctx) -> decltype(ctx.begin()) { return ctx.begin(); }

    template<typename FormatContext>
    auto format(const portal::serialization::Property& prop, FormatContext& ctx) const
    {
        if (prop.value.data() == nullptr)
            return std::format_to(
                    ctx.out(),
                    "Property(.type={}, .container_type={}, .elements_number={})",
                    prop.type,
                    prop.container_type,
                    prop.elements_number
            );

        return std::format_to(
                ctx.out(),
                "Property(.value=Buffer(.size={}), .type={}, .container_type={}, .elements_number={})",
                prop.value.size(),
                prop.type,
                prop.container_type,
                prop.elements_number
        );
    }
};
