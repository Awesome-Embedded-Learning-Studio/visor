#!/usr/bin/env bash
# visor acceptance: the check suite every batch must pass.
# Any failing step stops the script. Never report acceptance as passed
# with a check disabled, an exit code ignored, or a failing case skipped.
#
# Two lanes (2026-10-23): the default quick lane builds all three matrices
# and runs both static checks, but leaves the test binaries unexecuted --
# the judgment suites carry their own environments (a private Xvfb, a
# forked headless weston) and deserve one deliberate run, not one per
# iteration. --full runs everything, and a batch is finished only when the
# full lane is green; the quick lane is for the loops in between.
#
# The personal build override (visor.local.json) is switched off for every
# matrix, so this script always builds the tracked configuration and a local
# file can never make a build pass here and fail in CI.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/../.."
check_jobs="${VISOR_CHECK_JOBS:-4}"
run_tests=0
if [[ "${1:-}" == "--full" ]]; then
    run_tests=1
    echo "lane: full (builds, checks and every judgment)"
else
    echo "lane: quick (builds and checks; judgments wait for --full)"
fi

run_lane() {
    local dir="$1"
    shift
    cmake "$@"
    cmake --build "$dir" --parallel "$check_jobs"
    if [[ "$run_tests" == "1" ]]; then
        ctest --test-dir "$dir" --output-on-failure
    fi
}

echo "== 1/9 rel: configure, build, test =="
run_lane build -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ \
    -DVISOR_LOCAL_CONFIG=OFF

echo "== 2/9 asan/ubsan: configure, build, test =="
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
    run_lane build-asan -S . -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER=g++ -DVISOR_SANITIZE=ON -DVISOR_LOCAL_CONFIG=OFF

echo "== 3/9 tsan: configure, build, test =="
TSAN_OPTIONS=halt_on_error=1 \
    run_lane build-tsan -S . -B build-tsan -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER=g++ -DVISOR_TSAN=ON -DVISOR_LOCAL_CONFIG=OFF

echo "== 4/9 clang-format =="
cmake --build build --target visor.check-format

echo "== 5/9 clang-tidy =="
cmake --build build --target visor.check-tidy

echo "== 6/9 fontgen: standalone configure, build, test =="
cmake -S tools/fontgen -B build-fontgen -G Ninja
cmake --build build-fontgen --parallel "$check_jobs"
if [[ "$run_tests" == "1" ]]; then
    ctest --test-dir build-fontgen --output-on-failure
fi

# Lanes 7 and 8 are the aels-standard floor gates (installed 2026-11-24):
# both run in either lane because they are static and cheap.
echo "== 7/9 no-void-cast: tracked sources =="
mapfile -t cast_files < <(git ls-files '*.hpp' '*.cpp' '*.h' '*.c')
scripts/checks/no-void-cast.sh "${cast_files[@]}"

echo "== 8/9 doxygen lint: tracked headers =="
mapfile -t header_files < <(git ls-files '*.hpp')
python3 scripts/checks/doxygen_lint.py --files "${header_files[@]}"

# Lane 9 holds the build guards (installed 2026-11-28): the configuration
# ladder's six cases, and the vendor pin check that a submodule's checkout
# still matches what the repository records. Both are cheap and neither builds
# anything.
echo "== 9/9 build guards: config ladder, vendor pins =="
scripts/checks/config_ladder.sh
scripts/checks/vendor_pins.sh

if [[ "$run_tests" == "1" ]]; then
    echo "acceptance: all green (full lane)"
else
    echo "acceptance: quick lane green -- run --full before merging"
fi
