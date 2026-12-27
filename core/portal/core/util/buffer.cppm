//
// Created by Jonatan Nevo on 12/3/26.
//

module;

#include <gsl/pointers>


#include "portal/core/core_includes.h"
#include "portal/core/debug_macros.h"

export module portal.core.util:buffer;

import std.compat;
import portal.core.log;
import portal.core.debug;

namespace portal::detail
{
/**
 * Deleter for `Buffer` storage. Optionally runs a type-erased destructor for `count` objects constructed in place.
 */
struct BufferDeleter
{
    void (*destroy)(void*, size_t) = nullptr;
    size_t count = 0;

    void operator()(const gsl::owner<std::byte*> ptr) const
    {
        if (destroy != nullptr)
            destroy(ptr, count);
        delete[] ptr;
    }

    void reset()
    {
        destroy = nullptr;
        count = 0;
    }
};

template<typename T>
void destroy_objects(void* ptr, const size_t count)
{
    std::destroy_n(static_cast<T*>(ptr), count);
}
} // namespace portal::detail

export namespace portal
{

/**
 * Non-owning view over a contiguous byte range.
 * The viewed memory must outlive the view. A const view is read-only.
 */
class BufferView
{
public:
    BufferView() = default;

    BufferView(std::nullptr_t) : BufferView() {}

    BufferView(const void* data, const size_t size) :
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
        _data(static_cast<std::byte*>(const_cast<void*>(data))),
        _size(size)
    {
        PORTAL_ASSERT((data != nullptr) | (size == 0), "Buffer data cannot be null if size is not zero");
    }

    BufferView(const BufferView& other) = default;

    BufferView(const BufferView& other, const size_t size, const size_t offset) :
        _data(other._data + offset),
        _size(size)
    {
        PORTAL_ASSERT(offset + size <= other._size, "Buffer overflow");
    }

    BufferView(const BufferView& other, const size_t size) : BufferView(other, size, 0) {}

    BufferView(BufferView&& other) noexcept :
        _data(std::exchange(other._data, nullptr)),
        _size(std::exchange(other._size, 0))
    {}

    BufferView(const std::span<const std::byte> bytes) : BufferView(bytes.data(), bytes.size()) {}

    BufferView& operator=(const BufferView& other) = default;

    BufferView& operator=(BufferView&& other) noexcept
    {
        if (this == &other)
            return *this;

        _data = std::exchange(other._data, nullptr);
        _size = std::exchange(other._size, 0);
        return *this;
    }

    ~BufferView() = default;

    bool operator==(std::nullptr_t) const { return _data == nullptr; }

    [[nodiscard]] BufferView subview(const size_t offset, const size_t count) const
    {
        PORTAL_ASSERT(offset <= _size, "Buffer overflow");
        PORTAL_ASSERT(count <= _size - offset, "Buffer overflow");
        return {_data + offset, count};
    }

    [[nodiscard]] BufferView subview(const size_t offset) const
    {
        PORTAL_ASSERT(offset <= _size, "Buffer overflow");
        return subview(offset, _size - offset);
    }

    PORTAL_FORCE_INLINE void zero_initialize()
    {
        if (_data != nullptr)
            std::memset(_data, 0, _size);
    }

    template<typename T, typename Self>
    PORTAL_FORCE_INLINE auto& read(this Self& self, const size_t offset = 0)
    {
        using U = std::conditional_t<std::is_const_v<Self>, const T, T>;
        PORTAL_ASSERT(offset <= self._size, "Buffer overflow");
        PORTAL_ASSERT(sizeof(T) <= self._size - offset, "T is larger than buffer");
        return *reinterpret_cast<U*>(self._data + offset);
    }

    PORTAL_FORCE_INLINE void write(const BufferView& other, const size_t offset = 0)
    {
        write(other._data, other._size, offset);
    }

    PORTAL_FORCE_INLINE void write(const void* new_data, const size_t count, const size_t offset = 0)
    {
        PORTAL_ASSERT(offset <= _size, "Buffer overflow");
        PORTAL_ASSERT(count <= _size - offset, "Buffer overflow");
        if (count == 0)
            return;
        std::memmove(_data + offset, new_data, count);
    }

    PORTAL_FORCE_INLINE explicit operator bool() const { return _data != nullptr; }

    template<typename Self>
    PORTAL_FORCE_INLINE auto& operator[](this Self& self, const size_t index)
    {
        using U = std::conditional_t<std::is_const_v<Self>, const std::byte, std::byte>;
        return static_cast<U*>(self._data)[index];
    }

    template<typename T>
        requires std::is_pointer_v<T>
    [[nodiscard]] PORTAL_FORCE_INLINE T as() const
    {
        return reinterpret_cast<T>(_data);
    }

    [[nodiscard]] std::string as_string() const { return {as<const char*>(), _size}; }

    [[nodiscard]] PORTAL_FORCE_INLINE void* data() noexcept { return _data; }
    [[nodiscard]] PORTAL_FORCE_INLINE const void* data() const noexcept { return _data; }
    [[nodiscard]] PORTAL_FORCE_INLINE size_t size() const noexcept { return _size; }
    [[nodiscard]] std::span<std::byte> bytes() { return {_data, _size}; }
    [[nodiscard]] std::span<const std::byte> bytes() const { return {_data, _size}; }

private:
    std::byte* _data = nullptr;
    size_t _size = 0;
};

/**
 * Owning byte buffer. Move-only; use `clone()` for an explicit deep copy and `view()` for non-owning access.
 */
class Buffer
{
public:
    Buffer() = default;
    Buffer(std::nullptr_t) : Buffer() {}

    explicit Buffer(const size_t size) : _data((size != 0) ? new std::byte[size] : nullptr), _size(size) {}
    Buffer(const Buffer& other) = delete;
    Buffer& operator=(const Buffer& other) = delete;

    Buffer(Buffer&& other) noexcept : _data(std::move(other._data)), _size(std::exchange(other._size, 0))
    {
        other._data.get_deleter().reset();
    }

    Buffer& operator=(Buffer&& other) noexcept
    {
        if (this == &other)
            return *this;

        _data = std::move(other._data);
        _size = std::exchange(other._size, 0);
        other._data.get_deleter().reset();
        return *this;
    }

    ~Buffer() = default;

    template<typename T, typename... Args>
    [[nodiscard]] static Buffer create(Args&&... args)
    {
        static_assert(alignof(T) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__, "Buffer does not support over-aligned types");

        Buffer buffer{sizeof(T)};
        new (buffer.data()) T(std::forward<Args>(args)...);

        if constexpr (!std::is_trivially_destructible_v<T>)
            buffer._data.get_deleter() = {.destroy = &detail::destroy_objects<T>, .count = 1};
        return buffer;
    }

    /**
     * Creates a buffer holding `count` value-initialized `T`s. Non-trivially destructible elements are all destroyed
     * when the buffer is released.
     */
    template<typename T>
        requires std::default_initializable<T>
    [[nodiscard]] static Buffer create_array(const size_t count)
    {
        static_assert(alignof(T) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__, "Buffer does not support over-aligned types");

        Buffer buffer{count * sizeof(T)};
        if (count == 0)
            return buffer;

        // Destroys the already constructed prefix if a constructor throws
        std::uninitialized_value_construct_n(buffer.as<T*>(), count);

        if constexpr (!std::is_trivially_destructible_v<T>)
            buffer._data.get_deleter() = {.destroy = &detail::destroy_objects<T>, .count = count};
        return buffer;
    }

    /**
     * Number of in-place objects destroyed with this buffer (0 if it holds none).
     */
    [[nodiscard]] PORTAL_FORCE_INLINE size_t object_count() const { return _data.get_deleter().count; }

    /**
     * Deep copies `buffer` starting at `offset` until its end.
     */
    [[nodiscard]] static Buffer copy(const Buffer& buffer, const size_t offset = 0)
    {
        PORTAL_ASSERT(!buffer.holds_object(), "Copying a non trivially destructible buffer is not supported");
        return copy(buffer.view().subview(offset));
    }

    [[nodiscard]] static Buffer copy(const BufferView& view) { return copy(view.data(), view.size()); }

    [[nodiscard]] static Buffer copy(const void* data, const size_t size)
    {
        Buffer buffer_copy{size};
        if (size != 0)
            std::memcpy(buffer_copy.data(), data, size);
        return buffer_copy;
    }

    template<typename T>
        requires std::is_trivially_copyable_v<T>
    [[nodiscard]] static Buffer copy_from(const T& t)
    {
        return copy(&t, sizeof(T));
    }

    [[nodiscard]] Buffer clone() const { return copy(*this); }
    [[nodiscard]] PORTAL_FORCE_INLINE bool holds_object() const { return _data.get_deleter().destroy != nullptr; }

    PORTAL_FORCE_INLINE void release()
    {
        _data.reset();
        _data.get_deleter().reset();
        _size = 0;
    }

    void resize(const size_t new_size)
    {
        if (new_size == _size)
            return;

        PORTAL_ASSERT(!holds_object(), "Cannot resize storage holding a non-trivially destructible object");
        Buffer buffer{new_size};
        if (_data && (new_size != 0))
            std::memcpy(buffer.data(), _data.get(), std::min(new_size, _size));
        *this = std::move(buffer);
    }

    [[nodiscard]] PORTAL_FORCE_INLINE BufferView view() const { return BufferView{data(), size()}; }
    PORTAL_FORCE_INLINE operator BufferView() const { return view(); }

    bool operator==(std::nullptr_t) const { return _data == nullptr; }
    PORTAL_FORCE_INLINE explicit operator bool() const { return _data != nullptr; }

    PORTAL_FORCE_INLINE void zero_initialize()
    {
        if (_data != nullptr)
            std::memset(_data.get(), 0, _size);
    }

    template<typename T, typename Self>
    PORTAL_FORCE_INLINE auto& read(this Self& self, const size_t offset = 0)
    {
        using U = std::conditional_t<std::is_const_v<Self>, const T, T>;
        PORTAL_ASSERT(offset <= self._size, "Buffer overflow");
        PORTAL_ASSERT(sizeof(T) <= self._size - offset, "T is larger than buffer");
        return *reinterpret_cast<U*>(self._data.get() + offset);
    }

    PORTAL_FORCE_INLINE void write(const BufferView& other, const size_t offset = 0)
    {
        write(other.data(), other.size(), offset);
    }

    PORTAL_FORCE_INLINE void write(const void* new_data, const size_t count, const size_t offset = 0)
    {
        PORTAL_ASSERT(offset <= _size, "Buffer overflow");
        PORTAL_ASSERT(count <= _size - offset, "Buffer overflow");
        if (count == 0)
            return;
        std::memmove(_data.get() + offset, new_data, count);
    }

    template<typename Self>
    PORTAL_FORCE_INLINE auto& operator[](this Self& self, const size_t index)
    {
        using U = std::conditional_t<std::is_const_v<Self>, const std::byte, std::byte>;
        return static_cast<U*>(self._data.get())[index];
    }

    template<typename T>
        requires std::is_pointer_v<T>
    [[nodiscard]] PORTAL_FORCE_INLINE T as() const
    {
        return reinterpret_cast<T>(_data.get());
    }

    [[nodiscard]] std::string as_string() const { return {as<const char*>(), _size}; }

    [[nodiscard]] PORTAL_FORCE_INLINE void* data() noexcept { return _data.get(); }
    [[nodiscard]] PORTAL_FORCE_INLINE const void* data() const noexcept { return _data.get(); }
    [[nodiscard]] PORTAL_FORCE_INLINE size_t size() const noexcept { return _size; }

    [[nodiscard]] std::span<std::byte> bytes() { return {_data.get(), _size}; }
    [[nodiscard]] std::span<const std::byte> bytes() const { return {_data.get(), _size}; }

private:
    std::unique_ptr<std::byte[], detail::BufferDeleter> _data; // NOLINT(modernize-avoid-c-arrays)
    size_t _size = 0;
};


} // namespace portal
