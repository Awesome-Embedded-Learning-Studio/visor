#include "cases.hpp"
#include "testing.hpp"

#include <cstddef>
#include <string_view>

#include "visor/build_config.hpp"

void run_smoke_tests() {
    VISOR_CHECK_EQ(1, 1);

    // The generated fingerprint proves the configure's decision reached the
    // compile: eight hex characters, and a profile name that is never empty.
    // This is the "the artifact says how it was built" promise, made checkable.
    VISOR_CHECK_EQ(visor::build::kFingerprint.size(), std::size_t{8});
    for (const char digit : visor::build::kFingerprint) {
        const bool hex = (digit >= '0' && digit <= '9') || (digit >= 'a' && digit <= 'f');
        VISOR_CHECK(hex);
    }
    VISOR_CHECK(!visor::build::kProfile.empty());
}
