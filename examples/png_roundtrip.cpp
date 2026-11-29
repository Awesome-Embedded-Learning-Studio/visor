// PNG round trip, offscreen: read a PNG, fold it to 1bpp onto a canvas, write
// the canvas back out as a PNG. No window, no host, no display. The point is
// to pin down what an image decode adapter for visor needs to look like, so
// the API shape can follow a working consumer instead of a guess.
//
// Usage:
//   png_roundtrip --self-test              read a built-in PNG, fold, write, compare
//   png_roundtrip <in.png> <out.pbm>       read, fold to 1bpp, write a PBM
//
// libpng reports errors through longjmp. longjmp is allowed (it is C, not an
// exception) but it skips C++ destructors, so every non-trivial object in this
// file is declared before the setjmp that guards the libpng calls, and nothing
// that owns memory is constructed between the setjmp and the last png_* call.
#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/canvas/canvas.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <expected>
#include <print>
#include <string_view>
#include <vector>

#include <png.h> // IWYU pragma: keep -- png_bytep and png_* live here; the checker cannot see through a SYSTEM path

namespace {

using visor::base::PointI;
using visor::base::SizeI;
using visor::canvas::Canvas;

// The canvas is compile-time sized, so the example fixes the picture's size.
// A runtime-sized source is the adapter's problem, not this file's.
constexpr SizeI kPicture{.w = 16, .h = 16};

// Luma above this many eighths of the way from black to white reads lit. 128
// is the midpoint; a slightly lower threshold keeps thin dark strokes dark.
constexpr std::uint32_t kLitThreshold = 128;

/** An RGB888 picture in row-major order, three bytes per pixel. */
struct Rgb {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rows;

    [[nodiscard]] std::size_t stride() const noexcept {
        return static_cast<std::size_t>(width) * 3;
    }
};

/** Why a picture could not be read or written, in words a person can act on. */
struct PngError {
    std::string_view message;
};

/**
 * @brief The libpng side of the read: no C++ object with a destructor is alive
 * across the setjmp, so a longjmp cannot orphan one.
 *
 * This is the shape libpng asks for in a no-exceptions build. The buffers are
 * owned by the caller and only resized here (a resize of an existing object is
 * not a constructor), and the function reports failure by returning false
 * after the caller's setjmp point has been passed. The caller declares the
 * buffers before it calls this, so their destructors run on every path.
 *
 * @return True when the picture was decoded into picture and rows.
 */
bool decode_into(FILE* file, Rgb& picture,
                 std::vector<png_bytep>& row_pointers, // NOLINT(misc-include-cleaner)
                 std::string_view& failure) {
    png_structp reader = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (reader == nullptr) {
        failure = "libpng could not allocate its read struct";
        return false;
    }
    png_infop info = png_create_info_struct(reader);
    if (info == nullptr) {
        png_destroy_read_struct(&reader, nullptr, nullptr);
        failure = "libpng could not allocate its info struct";
        return false;
    }

    // Every png_* call below this line may longjmp back here. Nothing with a
    // destructor comes into existence between here and the destroy call: the
    // only locals are scalars and the caller's references.
    // Exceptions are off in this tree, and longjmp is the only error channel
    // libpng has. The rule it trips is right in general; this is its one
    // legitimate exception, and the surrounding structure (no destructor
    // across the setjmp) is what makes it safe.
    // NOLINTNEXTLINE(cert-err52-cpp,modernize-avoid-setjmp-longjmp)
    if (setjmp(png_jmpbuf(reader)) != 0) { // NOLINT(misc-include-cleaner)
        png_destroy_read_struct(&reader, &info, nullptr);
        failure = "libpng refused the file: not a PNG, or a truncated one";
        return false;
    }

    png_init_io(reader, file);
    png_read_info(reader, info);

    const png_uint_32 width = png_get_image_width(reader, info);   // NOLINT(misc-include-cleaner)
    const png_uint_32 height = png_get_image_height(reader, info); // NOLINT(misc-include-cleaner)
    const int color_type = png_get_color_type(reader, info);
    const int bit_depth = png_get_bit_depth(reader, info);

    // Fold every source layout onto RGB888 with no alpha. Transforms are
    // requested here and take effect at png_read_update_info.
    if (color_type == PNG_COLOR_TYPE_PALETTE) {
        png_set_palette_to_rgb(reader);
    }
    if ((static_cast<unsigned>(color_type) & PNG_COLOR_MASK_COLOR) == 0) {
        // Gray of any depth: widen to 8 bits first, then replicate to RGB.
        if (bit_depth < 8) {
            png_set_expand_gray_1_2_4_to_8(reader);
        }
        png_set_gray_to_rgb(reader);
    }
    if (bit_depth == 16) {
        png_set_strip_16(reader);
    }
    if ((static_cast<unsigned>(color_type) & PNG_COLOR_MASK_ALPHA) != 0) {
        png_set_strip_alpha(reader);
    }
    // A palette entry can carry alpha even when the image type says RGB.
    if (png_get_valid(reader, info, PNG_INFO_tRNS) != 0) {
        png_set_tRNS_to_alpha(reader);
        png_set_strip_alpha(reader);
    }
    png_read_update_info(reader, info);

    if (png_get_channels(reader, info) != 3 || png_get_bit_depth(reader, info) != 8) {
        png_destroy_read_struct(&reader, &info, nullptr);
        failure = "the transforms did not land on RGB888";
        return false;
    }

    picture.width = static_cast<int>(width);
    picture.height = static_cast<int>(height);
    picture.rows.resize(static_cast<std::size_t>(width) * height * 3);
    row_pointers.resize(height);
    for (png_uint_32 row = 0; row < height; ++row) {
        row_pointers[row] =
            picture.rows.data() + (static_cast<std::size_t>(row) * picture.stride());
    }
    png_read_image(reader, row_pointers.data());
    png_read_end(reader, nullptr);

    png_destroy_read_struct(&reader, &info, nullptr);
    return true;
}

/** A FILE* that closes itself, so an early return never leaks the handle. */
class FileHandle {
  public:
    explicit FileHandle(std::FILE* file) noexcept : file_{file} {}
    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;
    ~FileHandle() {
        if (file_ != nullptr) {
            // The handle is being released on the way out; a flush failure
            // here has no caller left to report to.
            static_cast<void>(std::fclose(file_)); // NOLINT(cert-err33-c)
        }
    }
    [[nodiscard]] std::FILE* get() const noexcept { return file_; }

  private:
    std::FILE* file_;
};

/**
 * @brief Decodes a PNG file into RGB888, flattening palette, gray and 16-bit
 * sources on the way in and dropping any alpha channel.
 *
 * The destructors live here, outside decode_into, and every object is
 * constructed before the call: a longjmp inside decode_into lands on that
 * function's own setjmp and returns false, so nothing here is ever skipped.
 */
[[nodiscard]] std::expected<Rgb, PngError> read_png(const char* path) {
    const FileHandle file{std::fopen(path, "rb")};
    if (file.get() == nullptr) {
        return std::unexpected{PngError{"cannot open the input file"}};
    }
    Rgb picture;
    std::vector<png_bytep> row_pointers;
    std::string_view failure;
    if (!decode_into(file.get(), picture, row_pointers, failure)) {
        return std::unexpected{PngError{failure}};
    }
    return picture;
}

/** Reads a pixel's luma in [0, 255], the integer Rec.601 approximation. */
[[nodiscard]] std::uint8_t luma(const Rgb& picture, int x, int y) noexcept {
    const std::size_t at =
        (static_cast<std::size_t>(y) * picture.stride()) + (static_cast<std::size_t>(x) * 3);
    const std::uint32_t r = picture.rows[at];
    const std::uint32_t g = picture.rows[at + 1];
    const std::uint32_t b = picture.rows[at + 2];
    return static_cast<std::uint8_t>(((r * 299) + (g * 587) + (b * 114)) / 1000);
}

/** Folds an RGB picture onto a 1bpp canvas: luma above the threshold is ink. */
void fold_to_canvas(const Rgb& picture, Canvas<kPicture>& canvas) noexcept {
    canvas.set_clear(false);
    for (int y = 0; y < kPicture.h; ++y) {
        for (int x = 0; x < kPicture.w; ++x) {
            const bool in_picture = x < picture.width && y < picture.height;
            // The set cannot report out of range (x and y walk the canvas), so
            // a refusal would mean the walk itself is wrong; the check stays
            // so that wrongness is loud rather than silent.
            if (in_picture && luma(picture, x, y) >= kLitThreshold &&
                !canvas.set(PointI{x, y}, true)) {
                std::println(stderr, "png roundtrip: canvas.set refused ({}, {})", x, y);
            }
        }
    }
}

/**
 * @brief Encodes a 1bpp canvas as a grayscale PNG, one lit pixel to one white
 * pixel. The same setjmp discipline as the reader.
 */
[[nodiscard]] std::expected<void, PngError> write_png(const char* path,
                                                      const Canvas<kPicture>& canvas) {
    // Built before setjmp, for the same reason as in read_png.
    std::vector<std::uint8_t> gray(static_cast<std::size_t>(kPicture.w) * kPicture.h);
    std::vector<png_bytep> row_pointers(static_cast<std::size_t>(kPicture.h));
    for (int y = 0; y < kPicture.h; ++y) {
        row_pointers[static_cast<std::size_t>(y)] =
            gray.data() + (static_cast<std::size_t>(y) * kPicture.w);
        for (int x = 0; x < kPicture.w; ++x) {
            gray[(static_cast<std::size_t>(y) * kPicture.w) + static_cast<std::size_t>(x)] =
                canvas.get(PointI{x, y}) ? 255 : 0;
        }
    }

    const FileHandle file{std::fopen(path, "wb")};
    if (file.get() == nullptr) {
        return std::unexpected{PngError{"cannot open the output file"}};
    }

    png_structp writer = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (writer == nullptr) {
        return std::unexpected{PngError{"libpng could not allocate its write struct"}};
    }
    png_infop info = png_create_info_struct(writer);
    if (info == nullptr) {
        png_destroy_write_struct(&writer, nullptr);
        return std::unexpected{PngError{"libpng could not allocate its info struct"}};
    }

    // NOLINTNEXTLINE(cert-err52-cpp,modernize-avoid-setjmp-longjmp)
    if (setjmp(png_jmpbuf(writer)) != 0) { // NOLINT(misc-include-cleaner)
        png_destroy_write_struct(&writer, &info);
        return std::unexpected{PngError{"libpng failed while writing"}};
    }

    png_init_io(writer, file.get());
    png_set_IHDR(writer, info, static_cast<png_uint_32>(kPicture.w),
                 static_cast<png_uint_32>(kPicture.h), 8, PNG_COLOR_TYPE_GRAY, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_BASE, PNG_FILTER_TYPE_BASE);
    png_write_info(writer, info);
    png_write_image(writer, row_pointers.data());
    png_write_end(writer, nullptr);

    png_destroy_write_struct(&writer, &info);
    return {};
}

/**
 * @brief Writes the canvas as a binary PBM (P4), the format visor's snapshots
 * and fontgen already speak, so the folded result can be eyeballed or diffed.
 */
[[nodiscard]] bool write_pbm(const char* path, const Canvas<kPicture>& canvas) {
    std::FILE* file = std::fopen(path, "wb");
    if (file == nullptr) {
        return false;
    }
    std::print(file, "P4\n{} {}\n", kPicture.w, kPicture.h);
    for (int y = 0; y < kPicture.h; ++y) {
        std::array<std::uint8_t, (kPicture.w + 7) / 8> packed{};
        for (int x = 0; x < kPicture.w; ++x) {
            if (canvas.get(PointI{x, y})) {
                // MSB first, the canvas packing: pixel 0 rides the top bit.
                packed[static_cast<std::size_t>(x) / 8] |=
                    static_cast<std::uint8_t>(0x80U >> static_cast<unsigned>(x % 8));
            }
        }
        if (std::fwrite(packed.data(), 1, packed.size(), file) != packed.size()) {
            static_cast<void>(std::fclose(file)); // NOLINT(cert-err33-c)
            return false;
        }
    }
    return std::fclose(file) == 0;
}

// A 2x2 PNG carried byte for byte so the self-test needs no fixture file:
// top-left white, top-right black, bottom-left black, bottom-right white.
// Gray, 8-bit, no interlace. Generated once with a real encoder so the CRCs
// are right, then frozen here. The IDAT is a zlib stream of the two rows
// [filter 0, 255, 0] and [filter 0, 0, 255].
constexpr std::array<std::uint8_t, 71> kCheckerPng{
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44,
    0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x08, 0x00, 0x00, 0x00, 0x00, 0x57,
    0xdd, 0x52, 0xf8, 0x00, 0x00, 0x00, 0x0e, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xf8,
    0xcf, 0xc0, 0xc0, 0xf0, 0x1f, 0x00, 0x06, 0x00, 0x01, 0xff, 0x65, 0x34, 0xf8, 0xf7, 0x00,
    0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

/** Writes the built-in PNG to a scratch file so the reader sees a real file. */
[[nodiscard]] bool materialize_fixture(const char* path) {
    std::FILE* file = std::fopen(path, "wb");
    if (file == nullptr) {
        return false;
    }
    const bool ok =
        std::fwrite(kCheckerPng.data(), 1, kCheckerPng.size(), file) == kCheckerPng.size();
    return std::fclose(file) == 0 && ok;
}

/** The self-test: fixture in, fold, write PNG, read it back, compare. */
int self_test() {
    const char* in_path = "png_roundtrip.in.png";
    const char* out_path = "png_roundtrip.out.png";
    const char* pbm_path = "png_roundtrip.pbm";

    if (!materialize_fixture(in_path)) {
        std::println(stderr, "png roundtrip: cannot write the fixture");
        return 1;
    }
    auto picture = read_png(in_path);
    if (!picture) {
        std::println(stderr, "png roundtrip: read failed: {}", picture.error().message);
        return 1;
    }
    // The fixture is 2x2 and the canvas is 16x16, so only its top-left 2x2
    // is touched: the "source smaller than canvas" case.
    if (picture->width != 2 || picture->height != 2) {
        std::println(stderr, "png roundtrip: fixture decoded to {}x{}, expected 2x2",
                     picture->width, picture->height);
        return 1;
    }

    // The fixture's own luma, checked against the hand-built bytes.
    if (luma(*picture, 0, 0) != 255 || luma(*picture, 1, 0) != 0 || luma(*picture, 0, 1) != 0 ||
        luma(*picture, 1, 1) != 255) {
        std::println(stderr, "png roundtrip: the fixture did not decode to the expected checker");
        return 1;
    }

    Canvas<kPicture> canvas;
    fold_to_canvas(*picture, canvas);
    if (!canvas.get(PointI{0, 0}) || canvas.get(PointI{1, 0}) || canvas.get(PointI{0, 1}) ||
        !canvas.get(PointI{1, 1}) || canvas.get(PointI{2, 0})) {
        std::println(stderr, "png roundtrip: the fold did not land the checker on the canvas");
        return 1;
    }

    if (auto written = write_png(out_path, canvas); !written) {
        std::println(stderr, "png roundtrip: write failed: {}", written.error().message);
        return 1;
    }
    auto back = read_png(out_path);
    if (!back) {
        std::println(stderr, "png roundtrip: re-read failed: {}", back.error().message);
        return 1;
    }
    if (back->width != kPicture.w || back->height != kPicture.h) {
        std::println(stderr, "png roundtrip: the written PNG is {}x{}, expected {}x{}", back->width,
                     back->height, kPicture.w, kPicture.h);
        return 1;
    }
    // Round-trip equality on the whole canvas: a lit pixel reads white, an
    // unlit one reads black, every pixel.
    for (int y = 0; y < kPicture.h; ++y) {
        for (int x = 0; x < kPicture.w; ++x) {
            const bool lit = canvas.get(PointI{x, y});
            const bool white = luma(*back, x, y) == 255;
            if (lit != white) {
                std::println(stderr, "png roundtrip: pixel ({}, {}) did not survive the round trip",
                             x, y);
                return 1;
            }
        }
    }

    if (!write_pbm(pbm_path, canvas)) {
        std::println(stderr, "png roundtrip: cannot write the PBM");
        return 1;
    }

    // Scratch files on the way out; a failure to unlink has no one to report to.
    static_cast<void>(std::remove(in_path));  // NOLINT(cert-err33-c)
    static_cast<void>(std::remove(out_path)); // NOLINT(cert-err33-c)
    static_cast<void>(std::remove(pbm_path)); // NOLINT(cert-err33-c)
    std::println("png roundtrip self-test: ok (decode, fold, encode, re-decode, 256 pixels)");
    return 0;
}

int run(const char* in_path, const char* out_path) {
    auto picture = read_png(in_path);
    if (!picture) {
        std::println(stderr, "png roundtrip: {}: {}", in_path, picture.error().message);
        return 1;
    }
    if (picture->width != kPicture.w || picture->height != kPicture.h) {
        std::println(stderr, "png roundtrip: {} is {}x{}, this example reads {}x{} exactly",
                     in_path, picture->width, picture->height, kPicture.w, kPicture.h);
        return 1;
    }
    Canvas<kPicture> canvas;
    fold_to_canvas(*picture, canvas);
    if (!write_pbm(out_path, canvas)) {
        std::println(stderr, "png roundtrip: cannot write {}", out_path);
        return 1;
    }
    std::println("png roundtrip: {}x{} folded to 1bpp -> {}", picture->width, picture->height,
                 out_path);
    return 0;
}

} // namespace

int main(int argc, char* const* argv) {
    if (argc == 2 && std::strcmp(argv[1], "--self-test") == 0) {
        return self_test();
    }
    if (argc == 3) {
        return run(argv[1], argv[2]);
    }
    std::println(stderr, "usage: png_roundtrip --self-test | <in.png> <out.pbm>");
    return 2;
}
