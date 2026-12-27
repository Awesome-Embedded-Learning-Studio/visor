#include "cases.hpp"
#include "testing.hpp"

#include <aex/hosts/host_bindings.hpp>
#include <cstdint>
#include <utility>

#include "visor/base/memory/host_ptr.hpp"

namespace {

struct alignas(128) AlignedValue {
    int& destroyed;
    explicit AlignedValue(int& count) noexcept : destroyed{count} {}
    ~AlignedValue() { ++destroyed; }
};

} // namespace

void run_host_ptr_tests() {
    VISOR_CHECK_EQ(aex::host::Allocate({.size = 0}), nullptr);
    VISOR_CHECK_EQ(aex::host::Allocate({.size = 32, .alignment = 3}), nullptr);
    VISOR_CHECK(!visor::base::try_host_buffer<char>(0));
    int destroyed = 0;
    {
        auto first = visor::base::try_make_host<AlignedValue>(destroyed);
        VISOR_CHECK(first != nullptr);
        VISOR_CHECK_EQ(reinterpret_cast<std::uintptr_t>(first.get()) % alignof(AlignedValue), 0U);
        const auto second = std::move(first);
        VISOR_CHECK(second != nullptr);
        VISOR_CHECK_EQ(destroyed, 0);
    }
    VISOR_CHECK_EQ(destroyed, 1);
}
