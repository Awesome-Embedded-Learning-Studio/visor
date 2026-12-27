#!/usr/bin/env bash
# Run the regular UI library against the board's heap on a QEMU Cortex-M4.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
out=build-mcu-heap
target=(-mcpu=cortex-m4 -mthumb -ffunction-sections -fdata-sections)

# Compile the same target as on the desktop. The board supplies startup and
# the heap at final link, so compiler probes can only build static libraries.
cmake -S . -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel \
    -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_SYSTEM_PROCESSOR=arm \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DCMAKE_C_COMPILER=arm-none-eabi-gcc -DCMAKE_CXX_COMPILER=arm-none-eabi-g++ \
    "-DCMAKE_C_FLAGS=${target[*]}" "-DCMAKE_CXX_FLAGS=${target[*]}" \
    -DVISOR_LOCAL_CONFIG=OFF -DVISOR_PROFILE=core-only
cmake --build "$out" --target visor.ui --parallel "${VISOR_CHECK_JOBS:-4}"

arm-none-eabi-g++ "${target[@]}" -std=c++23 -Os -DNDEBUG -Wall -Wextra -Werror \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics \
    -Iinclude -I"$out/generated" -isystem third_party/base/aex/include \
    -nostartfiles --specs=rdimon.specs -Ttests/mcu/mps2.ld -Wl,--gc-sections,--fatal-warnings \
    tests/mcu/startup.cpp tests/mcu/heap.cpp "$out/libvisor.ui.a" "$out/libvisor.host.a" \
    -Wl,-Map="$out/heap.map" -o "$out/heap.elf"
arm-none-eabi-size "$out/heap.elf"
timeout 10 qemu-system-arm -M mps2-an386 -nographic -monitor none -serial none \
    -semihosting-config enable=on,target=native -kernel "$out/heap.elf"
echo 'M4: startup, pool exhaustion, repaint and reuse passed.'
