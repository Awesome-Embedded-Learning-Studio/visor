/**
 * @file host_ptr.hpp
 * @brief Single-object ownership for aex host storage, without throwing new.
 */
#pragma once

#include <aex/memory/allocator.hpp>
#include <aex/memory/layout.hpp>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace visor::base {

/** @brief Preserves the concrete type so deallocation uses the original layout. */
template <typename T>
struct HostObjectDeleter {
    /** @brief Destroys an object made by try_make_host. */
    void operator()(T* ptr) const noexcept {
        std::destroy_at(ptr);
        aex::memory::HostAllocator::deallocate(ptr, aex::memory::Layout::of<T>());
    }
};

/** @brief A unique owner using the application's aex binding. */
template <typename T>
using HostPtr = std::unique_ptr<T, HostObjectDeleter<T>>;

/** @return A constructed object, or an empty owner when the binding refuses the layout. */
template <typename T, typename... Args>
    requires std::is_nothrow_constructible_v<T, Args...>
[[nodiscard]] HostPtr<T> try_make_host(Args&&... args) noexcept {
    auto* storage =
        static_cast<T*>(aex::memory::HostAllocator::allocate(aex::memory::Layout::of<T>()));
    if (storage == nullptr) {
        return {};
    }
    return HostPtr<T>{std::construct_at(storage, std::forward<Args>(args)...)};
}

/** @brief Carries the original byte count across moves and releases. */
struct BufferDelete {
    std::size_t bytes = 0;
    /** @brief Returns a byte array to the host which allocated it. */
    void operator()(void* ptr) const noexcept {
        aex::memory::HostAllocator::deallocate(ptr, {.size = bytes, .alignment = 1});
    }
};

/** @brief Exact-size, uninitialized text or pixel storage. */
template <typename T>
using HostBuffer =
    std::unique_ptr<T[], BufferDelete>; // NOLINT(modernize-avoid-c-arrays): runtime extent

/** @return An owned byte array or an empty buffer on failure or a zero request. */
template <typename T>
    requires(std::is_same_v<T, char> || std::is_same_v<T, std::uint8_t>)
[[nodiscard]] HostBuffer<T> try_host_buffer(std::size_t bytes) noexcept {
    if (bytes == 0) {
        return {};
    }
    void* ptr = aex::memory::HostAllocator::allocate({.size = bytes, .alignment = 1});
    if (ptr == nullptr) {
        return {};
    }
    return HostBuffer<T>{::new (ptr) T[bytes], BufferDelete{bytes}};
}

} // namespace visor::base
