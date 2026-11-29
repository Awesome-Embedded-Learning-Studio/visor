#!/usr/bin/env bash
# no-void-cast: reject '(void)x' casts in tracked C/C++ sources. Unused
# parameters get [[maybe_unused]], discarded calls become bare calls.
# Split copy of the aels-standard hook (2026-11-24); this repo owns its
# version. Acceptance lane 7 runs it over every tracked .hpp/.cpp/.h/.c.
# Usage: no-void-cast.sh <file>...
status=0
for file in "$@"; do
    if grep -nP '\(void\)\s*[A-Za-z_]' "$file" >/dev/null; then
        echo "no-void-cast: $file — use [[maybe_unused]] or a bare call instead of '(void)x':"
        grep -nP '\(void\)\s*[A-Za-z_]' "$file"
        status=1
    fi
done
exit "$status"
