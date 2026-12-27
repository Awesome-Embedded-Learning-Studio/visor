#include <aex/debug/source_location.hpp>
#include <aex/hosts/host_bindings.hpp>
#include <cstdlib>
#include <print>

namespace aex::host {

[[noreturn]] void AssertionFailed(const char* message, debug::SourceLocation location) noexcept {
    std::println(stderr, "{}:{}: {}", location.file_name(), location.line(),
                 message == nullptr ? "assertion failed" : message);
    std::abort();
}

} // namespace aex::host
