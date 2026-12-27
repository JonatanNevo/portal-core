//
// Copyright © 2026 Jonatan Nevo.
// Distributed under the MIT license (see LICENSE file).
//

#include <catch2/catch_all.hpp>

import portal.core;
import std;

using namespace Catch::Matchers;

namespace
{

std::vector<std::uint8_t> to_vector(const portal::BufferView& view)
{
    const auto* begin = view.as<const std::uint8_t*>();
    if (begin == nullptr)
        return {};
    return {begin, begin + view.size()};
}

auto all_zero()
{
    return AllMatch(Predicate<std::uint8_t>([](const auto v) { return v == 0; }, "is zero"));
}

const std::vector<std::uint8_t> k_data{1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

struct TestStruct
{
    int a;
    float b;
    bool c;
};

constexpr std::array k_structs = {TestStruct{10, 1.1f, false}, TestStruct{20, 2.2f, true}, TestStruct{30, 3.3f, false}};

struct Vec3
{
    float x, y, z;
};

struct Tracked
{
    explicit Tracked(int& counter, const int value) : counter(&counter), value(value) {}
    ~Tracked() { ++*counter; }

    int* counter;
    int value;
};

struct DefaultTracked
{
    inline static int destroyed = 0;

    DefaultTracked() = default;
    ~DefaultTracked() { ++destroyed; }

    int value = 7;
};

struct ThrowsOnThird
{
    inline static int constructed = 0;
    inline static int destroyed = 0;

    ThrowsOnThird()
    {
        if (constructed == 2)
            throw std::runtime_error("third construction fails");
        ++constructed;
    }
    ~ThrowsOnThird() { ++destroyed; }
};

} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// BufferView
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("A BufferView can be constructed", "[unit][core][util][buffer][buffer_view]")
{
    GIVEN("No data")
    {
        WHEN("it is default constructed")
        {
            const portal::BufferView view;

            THEN("it is empty and null")
            {
                REQUIRE(view.size() == 0);
                REQUIRE(view.data() == nullptr);
                REQUIRE_FALSE(static_cast<bool>(view));
                REQUIRE(view == nullptr);
            }
        }

        WHEN("it is constructed from nullptr")
        {
            const portal::BufferView view = nullptr;

            THEN("it is empty and null")
            {
                REQUIRE(view.size() == 0);
                REQUIRE(view.data() == nullptr);
                REQUIRE_FALSE(static_cast<bool>(view));
            }
        }
    }

    GIVEN("A contiguous range of bytes")
    {
        WHEN("it is constructed from a pointer and a size")
        {
            const portal::BufferView view(k_data.data(), k_data.size());

            THEN("it points at the range without copying")
            {
                REQUIRE(view.data() == k_data.data());
                REQUIRE(view.size() == k_data.size());
                REQUIRE(static_cast<bool>(view));
                REQUIRE_THAT(to_vector(view), RangeEquals(k_data));
            }
        }

        WHEN("it is constructed from a span of bytes")
        {
            const portal::BufferView view(std::as_bytes(std::span{k_data}));

            THEN("it points at the range without copying")
            {
                REQUIRE(view.data() == k_data.data());
                REQUIRE(view.size() == k_data.size());
            }
        }
    }

    GIVEN("An existing view")
    {
        portal::BufferView view(k_data.data(), k_data.size());

        WHEN("it is copy constructed")
        {
            const portal::BufferView copy(view); // NOLINT(performance-unnecessary-copy-initialization)

            THEN("both views point at the same range")
            {
                REQUIRE(copy.data() == view.data());
                REQUIRE(copy.size() == view.size());
            }
        }

        WHEN("it is copy assigned")
        {
            portal::BufferView copy;
            copy = view;

            THEN("both views point at the same range")
            {
                REQUIRE(copy.data() == view.data());
                REQUIRE(copy.size() == view.size());
            }
        }

        WHEN("a partial copy is made with a size")
        {
            const portal::BufferView half(view, 5);

            THEN("it covers the start of the range")
            {
                REQUIRE(half.data() == view.data());
                REQUIRE(half.size() == 5);
                REQUIRE_THAT(to_vector(half), RangeEquals(std::span{k_data.begin(), k_data.begin() + 5}));
            }
        }

        WHEN("a partial copy is made with a size and an offset")
        {
            const portal::BufferView tail(view, 5, 5);

            THEN("it covers the requested part of the range")
            {
                REQUIRE(tail.data() == k_data.data() + 5);
                REQUIRE(tail.size() == 5);
                REQUIRE_THAT(to_vector(tail), RangeEquals(std::span{k_data.begin() + 5, k_data.end()}));
            }
        }

        WHEN("it is move constructed")
        {
            const portal::BufferView moved(std::move(view));

            THEN("the new view takes the range and the source is emptied")
            {
                REQUIRE(moved.data() == k_data.data());
                REQUIRE(moved.size() == k_data.size());
                REQUIRE(view.data() == nullptr); // NOLINT(bugprone-use-after-move)
                REQUIRE(view.size() == 0);
            }
        }

        WHEN("it is move assigned")
        {
            portal::BufferView moved;
            moved = std::move(view);

            THEN("the target takes the range and the source is emptied")
            {
                REQUIRE(moved.data() == k_data.data());
                REQUIRE(moved.size() == k_data.size());
                REQUIRE(view.data() == nullptr); // NOLINT(bugprone-use-after-move)
                REQUIRE(view.size() == 0);
            }
        }
    }
}

SCENARIO("A BufferView can be sliced into subviews", "[unit][core][util][buffer][buffer_view]")
{
    GIVEN("A view over ten bytes")
    {
        const portal::BufferView view(k_data.data(), k_data.size());

        WHEN("a subview is taken with an offset and a size")
        {
            const auto sub = view.subview(2, 3);

            THEN("it covers exactly that slice")
            {
                REQUIRE(sub.data() == k_data.data() + 2);
                REQUIRE(sub.size() == 3);
                REQUIRE_THAT(to_vector(sub), RangeEquals({3, 4, 5}));
            }
        }

        WHEN("a subview is taken with only an offset")
        {
            const auto sub = view.subview(7);

            THEN("it covers the rest of the view")
            {
                REQUIRE(sub.size() == 3);
                REQUIRE_THAT(to_vector(sub), RangeEquals({8, 9, 10}));
            }
        }

        WHEN("a subview is taken at offset zero")
        {
            const auto sub = view.subview(0);

            THEN("it covers the whole view")
            {
                REQUIRE(sub.data() == view.data());
                REQUIRE(sub.size() == view.size());
            }
        }

        WHEN("a subview is taken at the end")
        {
            const auto sub = view.subview(view.size());

            THEN("it is empty")
            {
                REQUIRE(sub.size() == 0);
            }
        }
    }
}

SCENARIO("A BufferView writes into the memory it views", "[unit][core][util][buffer][buffer_view]")
{
    GIVEN("A view over twenty zeroed bytes")
    {
        std::array<std::uint8_t, 20> storage{};
        portal::BufferView view(storage.data(), storage.size());

        WHEN("data is written from a pointer at two offsets")
        {
            view.write(k_data.data(), k_data.size(), 0);
            view.write(k_data.data(), k_data.size(), 10);

            THEN("both halves hold the data")
            {
                REQUIRE_THAT(
                        to_vector(view),
                        RangeEquals({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10})
                );
            }
        }

        WHEN("another view is written at an offset")
        {
            view.write(portal::BufferView{k_data.data(), k_data.size()}, 5);

            THEN("only the target range changes")
            {
                REQUIRE(storage[4] == 0);
                REQUIRE(storage[5] == 1);
                REQUIRE(storage[14] == 10);
                REQUIRE(storage[15] == 0);
            }
        }

        WHEN("single bytes are written at the first and last positions")
        {
            constexpr std::uint8_t value = 42;
            view.write(&value, 1, 0);
            view.write(&value, 1, storage.size() - 1);

            THEN("both boundaries hold the value")
            {
                REQUIRE(storage.front() == 42);
                REQUIRE(storage.back() == 42);
            }
        }
    }

    GIVEN("A view over non zero bytes")
    {
        std::vector<std::uint8_t> storage = k_data;
        portal::BufferView view(storage.data(), storage.size());

        WHEN("it is zero initialized")
        {
            view.zero_initialize();

            THEN("the underlying memory is zeroed")
            {
                REQUIRE_THAT(storage, all_zero());
            }
        }

        WHEN("a byte is assigned through the index operator")
        {
            view[0] = std::byte{99};

            THEN("the underlying memory changes")
            {
                REQUIRE(storage[0] == 99);
            }
        }

        WHEN("a byte is assigned through bytes()")
        {
            view.bytes()[3] = std::byte{99};

            THEN("the underlying memory changes")
            {
                REQUIRE(storage[3] == 99);
            }
        }
    }

    GIVEN("An empty view")
    {
        portal::BufferView view;

        WHEN("it is zero initialized")
        {
            view.zero_initialize();

            THEN("nothing happens")
            {
                REQUIRE(view.data() == nullptr);
            }
        }
    }
}

SCENARIO("A BufferView reads typed values", "[unit][core][util][buffer][buffer_view]")
{
    GIVEN("A const view over an array of structs")
    {
        const portal::BufferView view(k_structs.data(), sizeof(k_structs));

        WHEN("each struct is read at its offset")
        {
            const auto& first = view.read<TestStruct>(0);
            const auto& second = view.read<TestStruct>(sizeof(TestStruct));
            const auto& third = view.read<TestStruct>(2 * sizeof(TestStruct));

            THEN("the values match the source")
            {
                REQUIRE(first.a == 10);
                REQUIRE_THAT(first.b, WithinRel(1.1f));
                REQUIRE_FALSE(first.c);

                REQUIRE(second.a == 20);
                REQUIRE_THAT(second.b, WithinRel(2.2f));
                REQUIRE(second.c);

                REQUIRE(third.a == 30);
                REQUIRE_THAT(third.b, WithinRel(3.3f));
                REQUIRE_FALSE(third.c);
            }
        }

        WHEN("single fields are read at their offsets")
        {
            THEN("each field matches the source")
            {
                REQUIRE(view.read<int>(0) == 10);
                REQUIRE_THAT(view.read<float>(offsetof(TestStruct, b)), WithinRel(1.1f));
                REQUIRE_FALSE(view.read<bool>(offsetof(TestStruct, c)));
            }
        }

        THEN("read and index return const references")
        {
            STATIC_REQUIRE(std::is_const_v<std::remove_reference_t<decltype(view.read<int>())>>);
            STATIC_REQUIRE(std::is_const_v<std::remove_reference_t<decltype(view[0])>>);
        }
    }

    GIVEN("A mutable view over an int")
    {
        int value = 0;
        portal::BufferView view(&value, sizeof(value));

        WHEN("the read reference is assigned")
        {
            view.read<int>() = 42;

            THEN("the underlying int changes")
            {
                REQUIRE(value == 42);
            }
        }
    }

    GIVEN("A view over ten bytes")
    {
        const portal::BufferView view(k_data.data(), k_data.size());

        THEN("the index operator returns each byte")
        {
            REQUIRE(view[0] == std::byte{1});
            REQUIRE(view[5] == std::byte{6});
            REQUIRE(view[9] == std::byte{10});
        }

        THEN("bytes() spans the same memory")
        {
            const auto bytes = view.bytes();
            REQUIRE(bytes.size() == k_data.size());
            REQUIRE(static_cast<const void*>(bytes.data()) == k_data.data());
            REQUIRE(bytes[3] == std::byte{4});
        }
    }

    GIVEN("A view over a Vec3")
    {
        constexpr Vec3 vector{1.0f, 2.0f, 3.0f};
        const portal::BufferView view(&vector, sizeof(Vec3));

        WHEN("it is cast with as<T>")
        {
            const auto* ptr = view.as<const Vec3*>();

            THEN("the fields match the source")
            {
                REQUIRE_THAT(ptr->x, WithinRel(1.0f));
                REQUIRE_THAT(ptr->y, WithinRel(2.0f));
                REQUIRE_THAT(ptr->z, WithinRel(3.0f));
            }
        }
    }

    GIVEN("A view over text")
    {
        constexpr std::string_view text = "portal";
        const portal::BufferView view(text.data(), text.size());

        THEN("as_string returns the text")
        {
            REQUIRE(view.as_string() == "portal");
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Buffer
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("A Buffer can be constructed", "[unit][core][util][buffer]")
{
    THEN("Buffer is move only")
    {
        STATIC_REQUIRE_FALSE(std::is_copy_constructible_v<portal::Buffer>);
        STATIC_REQUIRE_FALSE(std::is_copy_assignable_v<portal::Buffer>);
        STATIC_REQUIRE(std::is_nothrow_move_constructible_v<portal::Buffer>);
        STATIC_REQUIRE(std::is_nothrow_move_assignable_v<portal::Buffer>);
    }

    GIVEN("No size")
    {
        WHEN("it is default constructed")
        {
            const portal::Buffer buffer;

            THEN("it is empty and holds nothing")
            {
                REQUIRE(buffer.size() == 0);
                REQUIRE(buffer.data() == nullptr);
                REQUIRE_FALSE(static_cast<bool>(buffer));
                REQUIRE(buffer == nullptr);
                REQUIRE_FALSE(buffer.holds_object());
            }
        }

        WHEN("it is constructed from nullptr")
        {
            const portal::Buffer buffer = nullptr;

            THEN("it is empty")
            {
                REQUIRE(buffer.size() == 0);
                REQUIRE(buffer.data() == nullptr);
            }
        }

        WHEN("it is constructed with size zero")
        {
            portal::Buffer buffer{std::size_t{0}};

            THEN("nothing is allocated")
            {
                REQUIRE(buffer.size() == 0);
                REQUIRE(buffer.data() == nullptr);
                REQUIRE_FALSE(static_cast<bool>(buffer));
            }

            AND_WHEN("it is zero initialized and released")
            {
                buffer.zero_initialize();
                buffer.release();

                THEN("it stays empty")
                {
                    REQUIRE(buffer.size() == 0);
                    REQUIRE(buffer.data() == nullptr);
                }
            }
        }
    }

    GIVEN("A size of ten bytes")
    {
        portal::Buffer buffer{10};

        THEN("memory is allocated")
        {
            REQUIRE(buffer.size() == 10);
            REQUIRE(buffer.data() != nullptr);
            REQUIRE(static_cast<bool>(buffer));
        }

        WHEN("each byte is written")
        {
            for (std::size_t i = 0; i < 10; ++i)
                buffer.as<std::uint8_t*>()[i] = static_cast<std::uint8_t>(i);

            THEN("the buffer holds the written bytes")
            {
                REQUIRE_THAT(to_vector(buffer), RangeEquals({0, 1, 2, 3, 4, 5, 6, 7, 8, 9}));
            }
        }

        WHEN("it is released")
        {
            buffer.release();

            THEN("it is empty")
            {
                REQUIRE(buffer.size() == 0);
                REQUIRE(buffer.data() == nullptr);
                REQUIRE_FALSE(static_cast<bool>(buffer));
            }
        }
    }

    GIVEN("A buffer holding data")
    {
        auto buffer = portal::Buffer::copy(k_data.data(), k_data.size());
        const void* original = buffer.data();

        WHEN("it is move constructed")
        {
            const portal::Buffer moved(std::move(buffer));

            THEN("the new buffer owns the memory and the source is emptied")
            {
                REQUIRE(moved.data() == original);
                REQUIRE(moved.size() == k_data.size());
                REQUIRE(buffer.data() == nullptr); // NOLINT(bugprone-use-after-move)
                REQUIRE(buffer.size() == 0);
            }
        }

        WHEN("it is move assigned over another buffer")
        {
            portal::Buffer moved{4};
            moved = std::move(buffer);

            THEN("the target owns the memory and the source is emptied")
            {
                REQUIRE(moved.data() == original);
                REQUIRE(moved.size() == k_data.size());
                REQUIRE_THAT(to_vector(moved), RangeEquals(k_data));
                REQUIRE(buffer.data() == nullptr); // NOLINT(bugprone-use-after-move)
                REQUIRE(buffer.size() == 0);
            }
        }
    }
}

SCENARIO("A Buffer can be deep copied", "[unit][core][util][buffer]")
{
    GIVEN("Raw data")
    {
        WHEN("all of it is copied")
        {
            const auto buffer = portal::Buffer::copy(k_data.data(), k_data.size());

            THEN("the buffer owns a separate copy")
            {
                REQUIRE(buffer.size() == k_data.size());
                REQUIRE(buffer.data() != k_data.data());
                REQUIRE_THAT(to_vector(buffer), RangeEquals(k_data));
            }
        }

        WHEN("part of it is copied")
        {
            const auto buffer = portal::Buffer::copy(k_data.data(), 5);

            THEN("the buffer holds only that part")
            {
                REQUIRE(buffer.size() == 5);
                REQUIRE_THAT(to_vector(buffer), RangeEquals(std::span{k_data.begin(), k_data.begin() + 5}));
            }
        }
    }

    GIVEN("A view")
    {
        const portal::BufferView view(k_data.data(), k_data.size());

        WHEN("it is copied")
        {
            const auto buffer = portal::Buffer::copy(view);

            THEN("the buffer owns a separate copy")
            {
                REQUIRE(buffer.size() == view.size());
                REQUIRE(buffer.data() != view.data());
                REQUIRE_THAT(to_vector(buffer), RangeEquals(k_data));
            }
        }
    }

    GIVEN("An empty view")
    {
        WHEN("it is copied")
        {
            const auto buffer = portal::Buffer::copy(portal::BufferView{});

            THEN("the buffer is empty")
            {
                REQUIRE(buffer.size() == 0);
                REQUIRE(buffer.data() == nullptr);
            }
        }
    }

    GIVEN("A buffer holding data")
    {
        auto source = portal::Buffer::copy(k_data.data(), k_data.size());

        WHEN("it is copied")
        {
            const auto buffer = portal::Buffer::copy(source);

            THEN("the copy owns separate memory with the same bytes")
            {
                REQUIRE(buffer.size() == source.size());
                REQUIRE(buffer.data() != source.data());
                REQUIRE_THAT(to_vector(buffer), RangeEquals(k_data));
            }
        }

        WHEN("it is cloned and the source is modified")
        {
            const auto clone = source.clone();
            source[0] = std::byte{99};

            THEN("the clone is unaffected")
            {
                REQUIRE(clone.size() == source.size());
                REQUIRE(clone.data() != source.data());
                REQUIRE(clone[0] == std::byte{1});
            }
        }
    }

    GIVEN("A trivially copyable object")
    {
        TestStruct value{7, 1.5f, true};

        WHEN("it is copied with copy_from")
        {
            const auto buffer = portal::Buffer::copy_from(value);

            THEN("the buffer holds a copy of the object")
            {
                REQUIRE(buffer.size() == sizeof(TestStruct));
                REQUIRE(buffer.data() != &value);

                const auto& read = buffer.read<TestStruct>();
                REQUIRE(read.a == 7);
                REQUIRE_THAT(read.b, WithinRel(1.5f));
                REQUIRE(read.c);
            }
        }
    }
}

SCENARIO("A Buffer can store an object in place", "[unit][core][util][buffer]")
{
    GIVEN("A trivial type")
    {
        WHEN("it is created in a buffer")
        {
            const auto buffer = portal::Buffer::create<TestStruct>(1, 2.0f, true);

            THEN("the buffer holds the object without a destructor")
            {
                REQUIRE(buffer.size() == sizeof(TestStruct));
                REQUIRE_FALSE(buffer.holds_object());

                const auto& value = buffer.read<TestStruct>();
                REQUIRE(value.a == 1);
                REQUIRE_THAT(value.b, WithinRel(2.0f));
                REQUIRE(value.c);
            }
        }
    }

    GIVEN("A non trivially destructible type")
    {
        int destroyed = 0;

        WHEN("the buffer goes out of scope")
        {
            {
                const auto buffer = portal::Buffer::create<Tracked>(destroyed, 42);
                REQUIRE(buffer.holds_object());
                REQUIRE(buffer.read<Tracked>().value == 42);
                REQUIRE(destroyed == 0);
            }

            THEN("the object is destroyed once")
            {
                REQUIRE(destroyed == 1);
            }
        }

        WHEN("the buffer is released")
        {
            auto buffer = portal::Buffer::create<Tracked>(destroyed, 1);
            buffer.release();

            THEN("the object is destroyed and the buffer no longer holds it")
            {
                REQUIRE(destroyed == 1);
                REQUIRE_FALSE(buffer.holds_object());
            }
        }

        WHEN("the buffer is moved")
        {
            {
                auto buffer = portal::Buffer::create<Tracked>(destroyed, 1);
                const auto moved = std::move(buffer);
                REQUIRE(moved.holds_object());
                REQUIRE_FALSE(buffer.holds_object()); // NOLINT(bugprone-use-after-move)
                REQUIRE(destroyed == 0);
            }

            THEN("the object is destroyed only once")
            {
                REQUIRE(destroyed == 1);
            }
        }
    }

    GIVEN("A std::string")
    {
        constexpr std::string_view text = "a string long enough to defeat small string optimization";

        WHEN("it is created in a buffer")
        {
            const auto buffer = portal::Buffer::create<std::string>(text);

            THEN("the buffer holds the string")
            {
                REQUIRE(buffer.holds_object());
                REQUIRE(buffer.read<std::string>() == text);
            }
        }
    }
}

SCENARIO("A Buffer can store an array of objects in place", "[unit][core][util][buffer]")
{
    GIVEN("A trivially destructible element type")
    {
        WHEN("an array is created")
        {
            const auto buffer = portal::Buffer::create_array<TestStruct>(3);

            THEN("the elements are value-initialized and no destructor is registered")
            {
                REQUIRE(buffer.size() == 3 * sizeof(TestStruct));
                REQUIRE_FALSE(buffer.holds_object());
                REQUIRE(buffer.object_count() == 0);
                for (size_t i = 0; i < 3; ++i)
                {
                    const auto& value = buffer.read<TestStruct>(i * sizeof(TestStruct));
                    REQUIRE(value.a == 0);
                    REQUIRE_FALSE(value.c);
                }
            }
        }
    }

    GIVEN("A non-trivially destructible element type")
    {
        DefaultTracked::destroyed = 0;

        WHEN("the buffer goes out of scope")
        {
            {
                const auto buffer = portal::Buffer::create_array<DefaultTracked>(4);
                REQUIRE(buffer.holds_object());
                REQUIRE(buffer.object_count() == 4);
                REQUIRE(buffer.as<const DefaultTracked*>()[3].value == 7);
                REQUIRE(DefaultTracked::destroyed == 0);
            }

            THEN("every element is destroyed once")
            {
                REQUIRE(DefaultTracked::destroyed == 4);
            }
        }

        WHEN("the buffer is released")
        {
            auto buffer = portal::Buffer::create_array<DefaultTracked>(3);
            buffer.release();

            THEN("every element is destroyed and the buffer no longer holds them")
            {
                REQUIRE(DefaultTracked::destroyed == 3);
                REQUIRE_FALSE(buffer.holds_object());
                REQUIRE(buffer.object_count() == 0);
            }
        }

        WHEN("the buffer is moved")
        {
            {
                auto buffer = portal::Buffer::create_array<DefaultTracked>(2);
                const auto moved = std::move(buffer);
                REQUIRE(moved.object_count() == 2);
                REQUIRE(buffer.object_count() == 0); // NOLINT(bugprone-use-after-move)
                REQUIRE(DefaultTracked::destroyed == 0);
            }

            THEN("the elements are destroyed only once")
            {
                REQUIRE(DefaultTracked::destroyed == 2);
            }
        }

        WHEN("a buffer is move-assigned over another array")
        {
            {
                auto target = portal::Buffer::create_array<DefaultTracked>(2);
                target = portal::Buffer::create_array<DefaultTracked>(5);
                REQUIRE(DefaultTracked::destroyed == 2);
                REQUIRE(target.object_count() == 5);
            }

            THEN("both arrays are fully destroyed")
            {
                REQUIRE(DefaultTracked::destroyed == 7);
            }
        }

        WHEN("an empty array is created")
        {
            const auto buffer = portal::Buffer::create_array<DefaultTracked>(0);

            THEN("the buffer is empty and holds nothing")
            {
                REQUIRE(buffer.size() == 0);
                REQUIRE_FALSE(buffer);
                REQUIRE_FALSE(buffer.holds_object());
            }
        }
    }

    GIVEN("An element type whose constructor throws partway")
    {
        ThrowsOnThird::constructed = 0;
        ThrowsOnThird::destroyed = 0;

        WHEN("an array is created")
        {
            THEN("the exception propagates and the constructed prefix is destroyed")
            {
                REQUIRE_THROWS_AS(portal::Buffer::create_array<ThrowsOnThird>(5), std::runtime_error);
                REQUIRE(ThrowsOnThird::constructed == 2);
                REQUIRE(ThrowsOnThird::destroyed == 2);
            }
        }
    }
}

SCENARIO("A Buffer can be resized", "[unit][core][util][buffer]")
{
    GIVEN("A buffer holding ten bytes")
    {
        auto buffer = portal::Buffer::copy(k_data.data(), k_data.size());

        WHEN("it grows")
        {
            buffer.resize(20);

            THEN("the existing data is preserved")
            {
                REQUIRE(buffer.size() == 20);
                REQUIRE_THAT(to_vector(buffer.view().subview(0, 10)), RangeEquals(k_data));
            }
        }

        WHEN("it shrinks")
        {
            buffer.resize(4);

            THEN("the data is truncated")
            {
                REQUIRE(buffer.size() == 4);
                REQUIRE_THAT(to_vector(buffer), RangeEquals({1, 2, 3, 4}));
            }
        }

        WHEN("it is resized to the same size")
        {
            const void* original = buffer.data();
            buffer.resize(k_data.size());

            THEN("the memory is not reallocated")
            {
                REQUIRE(buffer.data() == original);
            }
        }

        WHEN("it is resized to zero")
        {
            buffer.resize(0);

            THEN("it is empty")
            {
                REQUIRE(buffer.size() == 0);
                REQUIRE(buffer.data() == nullptr);
            }
        }
    }

    GIVEN("An empty buffer")
    {
        portal::Buffer buffer;

        WHEN("it is resized")
        {
            buffer.resize(8);

            THEN("memory is allocated")
            {
                REQUIRE(buffer.size() == 8);
                REQUIRE(buffer.data() != nullptr);
            }
        }
    }
}

SCENARIO("A Buffer writes into its memory", "[unit][core][util][buffer]")
{
    GIVEN("A ten byte buffer")
    {
        portal::Buffer buffer{10};
        buffer.zero_initialize();

        WHEN("ten bytes are written from a pointer")
        {
            buffer.write(k_data.data(), k_data.size(), 0);

            THEN("the buffer holds the data")
            {
                REQUIRE_THAT(to_vector(buffer), RangeEquals(k_data));
            }
        }

        WHEN("a view is written at an offset")
        {
            buffer.write(portal::BufferView{k_data.data(), 3}, 7);

            THEN("only the target range changes")
            {
                REQUIRE_THAT(to_vector(buffer), RangeEquals({0, 0, 0, 0, 0, 0, 0, 1, 2, 3}));
            }
        }

        WHEN("single bytes are written at the first and last positions")
        {
            constexpr std::uint8_t value = 42;
            buffer.write(&value, 1, 0);
            buffer.write(&value, 1, 9);

            THEN("both boundaries hold the value")
            {
                REQUIRE(buffer[0] == std::byte{42});
                REQUIRE(buffer[9] == std::byte{42});
            }
        }

        WHEN("zero sized writes are made")
        {
            buffer.write(nullptr, 0, 5);
            buffer.write(buffer.data(), 0, 0);
            buffer.write(portal::BufferView{}, 10);

            THEN("nothing changes")
            {
                REQUIRE_THAT(to_vector(buffer), all_zero());
            }
        }
    }

    GIVEN("A twenty byte buffer")
    {
        portal::Buffer buffer{20};

        WHEN("data is written at two offsets")
        {
            buffer.write(k_data.data(), k_data.size(), 0);
            buffer.write(k_data.data(), k_data.size(), 10);

            THEN("both halves hold the data")
            {
                REQUIRE_THAT(to_vector(buffer), RangeEquals({1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
                                                             1, 2, 3, 4, 5, 6, 7, 8, 9, 10}));
            }
        }
    }

    GIVEN("A buffer holding ten bytes")
    {
        auto buffer = portal::Buffer::copy(k_data.data(), k_data.size());

        WHEN("it is zero initialized")
        {
            buffer.zero_initialize();

            THEN("every byte is zero")
            {
                REQUIRE_THAT(to_vector(buffer), all_zero());
            }
        }

        WHEN("it writes an overlapping range of itself")
        {
            buffer.write(buffer.data(), 5, 2);

            THEN("the copy behaves like memmove")
            {
                REQUIRE_THAT(to_vector(buffer), RangeEquals({1, 2, 1, 2, 3, 4, 5, 8, 9, 10}));
            }
        }

        WHEN("an overlapping subview is written through a view")
        {
            auto view = buffer.view();
            view.write(view.subview(0, 5), 2);

            THEN("the copy behaves like memmove")
            {
                REQUIRE_THAT(to_vector(buffer), RangeEquals({1, 2, 1, 2, 3, 4, 5, 8, 9, 10}));
            }
        }

        WHEN("a byte is assigned through the index operator")
        {
            buffer[0] = std::byte{99};

            THEN("the memory changes")
            {
                REQUIRE(buffer.as<std::uint8_t*>()[0] == 99);
            }
        }

        WHEN("a byte is assigned through bytes()")
        {
            buffer.bytes()[3] = std::byte{99};

            THEN("the memory changes")
            {
                REQUIRE(buffer[3] == std::byte{99});
            }
        }
    }

    GIVEN("A buffer large enough for an int")
    {
        portal::Buffer buffer{sizeof(int)};
        buffer.zero_initialize();

        WHEN("the read reference is assigned")
        {
            buffer.read<int>() = 42;

            THEN("later reads see the new value")
            {
                REQUIRE(buffer.read<int>() == 42);
            }
        }
    }
}

SCENARIO("A Buffer reads typed values", "[unit][core][util][buffer]")
{
    GIVEN("A const buffer holding an array of structs")
    {
        const auto buffer = portal::Buffer::copy(k_structs.data(), sizeof(k_structs));

        WHEN("each struct is read at its offset")
        {
            const auto& first = buffer.read<TestStruct>(0);
            const auto& second = buffer.read<TestStruct>(sizeof(TestStruct));
            const auto& third = buffer.read<TestStruct>(2 * sizeof(TestStruct));

            THEN("the values match the source")
            {
                REQUIRE(first.a == 10);
                REQUIRE_THAT(first.b, WithinRel(1.1f));
                REQUIRE_FALSE(first.c);

                REQUIRE(second.a == 20);
                REQUIRE_THAT(second.b, WithinRel(2.2f));
                REQUIRE(second.c);

                REQUIRE(third.a == 30);
                REQUIRE_THAT(third.b, WithinRel(3.3f));
                REQUIRE_FALSE(third.c);
            }
        }

        WHEN("single fields are read at their offsets")
        {
            THEN("each field matches the source")
            {
                REQUIRE(buffer.read<int>(0) == 10);
                REQUIRE_THAT(buffer.read<float>(offsetof(TestStruct, b)), WithinRel(1.1f));
                REQUIRE_FALSE(buffer.read<bool>(offsetof(TestStruct, c)));
            }
        }

        THEN("read and index return const references")
        {
            STATIC_REQUIRE(std::is_const_v<std::remove_reference_t<decltype(buffer.read<int>())>>);
            STATIC_REQUIRE(std::is_const_v<std::remove_reference_t<decltype(buffer[0])>>);
        }
    }

    GIVEN("A buffer holding ten bytes")
    {
        const auto buffer = portal::Buffer::copy(k_data.data(), k_data.size());

        THEN("the index operator returns each byte")
        {
            REQUIRE(buffer[0] == std::byte{1});
            REQUIRE(buffer[5] == std::byte{6});
            REQUIRE(buffer[9] == std::byte{10});
        }

        THEN("bytes() spans the buffer memory")
        {
            const auto bytes = buffer.bytes();
            REQUIRE(bytes.size() == k_data.size());
            REQUIRE(static_cast<const void*>(bytes.data()) == buffer.data());
            REQUIRE(bytes[3] == std::byte{4});
        }

        WHEN("a view is taken explicitly")
        {
            const auto view = buffer.view();

            THEN("it points at the buffer memory")
            {
                REQUIRE(view.data() == buffer.data());
                REQUIRE(view.size() == buffer.size());
            }
        }

        WHEN("it is implicitly converted to a view")
        {
            const portal::BufferView view = buffer;

            THEN("it points at the buffer memory")
            {
                REQUIRE(view.data() == buffer.data());
                REQUIRE(view.size() == buffer.size());
            }
        }
    }

    GIVEN("A buffer holding a Vec3")
    {
        constexpr Vec3 vector{1.0f, 2.0f, 3.0f};
        const auto buffer = portal::Buffer::copy(&vector, sizeof(Vec3));

        WHEN("it is cast with as<T>")
        {
            const auto* ptr = buffer.as<const Vec3*>();

            THEN("the fields match the source")
            {
                REQUIRE_THAT(ptr->x, WithinRel(1.0f));
                REQUIRE_THAT(ptr->y, WithinRel(2.0f));
                REQUIRE_THAT(ptr->z, WithinRel(3.0f));
            }
        }
    }

    GIVEN("A buffer holding text")
    {
        constexpr std::string_view text = "portal";
        const auto buffer = portal::Buffer::copy(text.data(), text.size());

        THEN("as_string returns the text")
        {
            REQUIRE(buffer.as_string() == "portal");
        }
    }

    GIVEN("An over aligned struct")
    {
        struct alignas(16) AlignedStruct
        {
            double value;
            std::array<int, 2> data;
        };

        portal::Buffer buffer{sizeof(AlignedStruct)};

        THEN("the allocation satisfies its alignment")
        {
            REQUIRE(reinterpret_cast<std::uintptr_t>(buffer.data()) % alignof(AlignedStruct) == 0);
        }

        WHEN("it is written and read back")
        {
            constexpr AlignedStruct test{3.14159, {42, 24}};
            buffer.write(&test, sizeof(AlignedStruct), 0);
            const auto& read = buffer.read<AlignedStruct>();

            THEN("the values match")
            {
                REQUIRE_THAT(read.value, WithinRel(3.14159));
                REQUIRE(read.data[0] == 42);
                REQUIRE(read.data[1] == 24);
            }
        }
    }
}

SCENARIO("A Buffer converts to bool", "[unit][core][util][buffer]")
{
    GIVEN("An empty buffer")
    {
        portal::Buffer buffer;

        THEN("it is false")
        {
            REQUIRE_FALSE(static_cast<bool>(buffer));
        }

        WHEN("memory is assigned")
        {
            buffer = portal::Buffer{10};

            THEN("it is true")
            {
                REQUIRE(static_cast<bool>(buffer));
            }

            AND_WHEN("it is zero initialized")
            {
                buffer.zero_initialize();

                THEN("it is still true")
                {
                    REQUIRE(static_cast<bool>(buffer));
                }
            }

            AND_WHEN("it is released")
            {
                buffer.release();

                THEN("it is false again")
                {
                    REQUIRE_FALSE(static_cast<bool>(buffer));
                }
            }
        }
    }
}
