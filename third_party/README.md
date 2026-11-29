# Third-party code: the one place visor vendors anything

The framework core stays free of third-party code. What lives here is optional,
enters only through a build switch, and never leaves this repository: downstream
projects consume visor, not their own copy of the same libraries.

## What is here

| Path | Upstream | Pin | License |
| --- | --- | --- | --- |
| `base/zlib` | https://github.com/madler/zlib | `51b7f2ab` (v1.3.1) | zlib |
| `image/libpng` | https://github.com/pnggroup/libpng | `cd952f49` (v1.6.59) | libpng |

Both came from the ~/vesper tree on 2026-11-28, at exactly the commits that tree
held, so the move changed no code. libjpeg-turbo stayed behind on purpose:
nothing consumed it there, and it is the heaviest of the three to wire.

## How they enter a build

`features.image_png` in `config/` turns on `third_party/CMakeLists.txt`. With the
switch off, nothing here is read, built or scanned, and a machine without the
submodules still builds the whole framework.

```bash
git submodule update --init --recursive
cmake -S . -B build -G Ninja -DVISOR_PROFILE=pc-image
```

## The rules this directory keeps

1. **One copy.** A library vendored here is not vendored again downstream. If a
   consumer needs it, it links visor's target, and the pin moves here.
2. **Upstream build systems stay unexecuted.** The libraries are compiled from
   explicit source lists in `CMakeLists.txt`, with their configuration pinned
   there. zlib's CMakeLists rewrites `zconf.h` inside the source tree, and
   libpng's requires `find_package(ZLIB)`. Running either would dirty the
   submodule and make the pin meaningless.
3. **Vendor warnings do not gate the build.** Vendor targets carry `-w` and a
   `-Wno-error` backstop. The `-Werror` wall is a contract for house code only,
   while the sanitizer flags still propagate and catch vendor bugs too.
4. **The pin is checkable.** `scripts/checks/vendor_pins.sh` compares each
   submodule's checked-out commit and worktree against what the repository
   records, so a local checkout that drifted cannot quietly become the build.
5. **Updating is a deliberate act.** Move the pin, run the acceptance, and say
   in the batch note which version moved and why. A version bump is not a
   drive-by edit.

## Licenses

zlib and libpng both ship permissive licenses compatible with visor's MIT. Their
license files stay inside the submodules, unmodified. Anyone redistributing a
binary built with `image_png` on must keep those notices with it.
