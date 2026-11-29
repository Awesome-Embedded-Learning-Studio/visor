# Vendored codec sources, wired as explicit file lists.
#
# Read only when features.image_png is on (see cmake/VisorConfig.cmake). Three
# house rules live here:
#
#   1. Warnings are errors only in first-party code. Vendor targets use the
#      selected compiler's warning overrides and keep sanitizer instrumentation.
#   2. Nothing consults system packages, and upstream build systems stay
#      unexecuted: zlib's CMakeLists renames zconf.h inside the source tree,
#      and libpng's hard-requires find_package(ZLIB). Explicit lists keep the
#      submodules clean and the vendor contract visible in this one file.
#   3. Vendor configuration is pinned here, not discovered: zlib uses
#      HAVE_UNISTD_H on Unix and MinGW, libpng uses scripts/pnglibconf.h.prebuilt.
#
# libjpeg-turbo is not here on purpose. Nothing consumes it yet, and it is the
# heaviest of the three to wire; it joins when a consumer needs JPEG.

# --- zlib (base/zlib): the deflate engine libpng reads through ---
set(zlib_dir ${CMAKE_CURRENT_SOURCE_DIR}/base/zlib)
add_library(zlib STATIC
    ${zlib_dir}/adler32.c
    ${zlib_dir}/compress.c
    ${zlib_dir}/crc32.c
    ${zlib_dir}/deflate.c
    ${zlib_dir}/gzclose.c
    ${zlib_dir}/gzlib.c
    ${zlib_dir}/gzread.c
    ${zlib_dir}/gzwrite.c
    ${zlib_dir}/inflate.c
    ${zlib_dir}/infback.c
    ${zlib_dir}/inftrees.c
    ${zlib_dir}/inffast.c
    ${zlib_dir}/trees.c
    ${zlib_dir}/uncompr.c
    ${zlib_dir}/zutil.c)
# The include paths are SYSTEM so clang-tidy and clang-format do not read the
# vendor headers as house code: tidy would demand the vendor turn its macros
# into enums, which is not ours to change. A consumer that includes <png.h>
# gets the header, tidy does not get a say about its contents.
target_include_directories(zlib SYSTEM PUBLIC ${zlib_dir})
# The in-tree zconf.h derives Z_HAVE_UNISTD_H from HAVE_UNISTD_H, and every
# consumer compiles against that header, so the definition rides publicly.
if(NOT WIN32 OR MINGW)
    target_compile_definitions(zlib PUBLIC HAVE_UNISTD_H)
endif()
target_compile_options(zlib PRIVATE ${VISOR_VENDOR_WARNING_OPTIONS})

# --- libpng (image/libpng): 15 library sources; pngtest.c stays out, it is
#     upstream's own self-test program, not library code ---
set(libpng_dir ${CMAKE_CURRENT_SOURCE_DIR}/image/libpng)
configure_file(${libpng_dir}/scripts/pnglibconf.h.prebuilt
               ${CMAKE_CURRENT_BINARY_DIR}/libpng/pnglibconf.h COPYONLY)
add_library(png STATIC
    ${libpng_dir}/png.c
    ${libpng_dir}/pngerror.c
    ${libpng_dir}/pngget.c
    ${libpng_dir}/pngmem.c
    ${libpng_dir}/pngpread.c
    ${libpng_dir}/pngread.c
    ${libpng_dir}/pngrio.c
    ${libpng_dir}/pngrtran.c
    ${libpng_dir}/pngrutil.c
    ${libpng_dir}/pngset.c
    ${libpng_dir}/pngtrans.c
    ${libpng_dir}/pngwio.c
    ${libpng_dir}/pngwrite.c
    ${libpng_dir}/pngwtran.c
    ${libpng_dir}/pngwutil.c)
target_include_directories(png
    SYSTEM PUBLIC ${CMAKE_CURRENT_BINARY_DIR}/libpng ${libpng_dir})
target_link_libraries(png PUBLIC zlib)
target_compile_options(png PRIVATE ${VISOR_VENDOR_WARNING_OPTIONS})

# The one name a consumer links. The decoder adapter lands here next, so a
# caller says "I want image decoding" once instead of naming two vendor libs.
add_library(visor.image INTERFACE)
target_link_libraries(visor.image INTERFACE png zlib)
