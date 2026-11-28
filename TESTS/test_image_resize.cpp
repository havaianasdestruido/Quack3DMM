// Regression test for Image::resize (nearest/linear) and Image::generate_mipmaps.
//
// The expected values below were produced by the pre-optimization reference
// implementation and are bit-exact: the resize fast paths only hoist
// loop-invariant coordinate math and drop a redundant full-image copy per
// mipmap level, so the sampled pixels must not change at all.
#include "import/image.h"

#include <cstddef>
#include <cstdio>
#include <vector>

using namespace q3d::import;

static int failures = 0;

static void expect_pixels(const char* label, const Image& img,
                          const std::vector<byte>& expected)
{
    if (img.pixels != expected) {
        std::printf("FAIL %s: pixels differ\n", label);
        ++failures;
    }
}

static Image make_4x2()
{
    Image src;
    src.width = 4;
    src.height = 2;
    src.channels = 4;
    src.pixels = {
        0, 10, 20, 255, 40, 50, 60, 255, 80, 90, 100, 255, 120, 130, 140, 255,
        160, 170, 180, 255, 200, 210, 220, 255, 230, 240, 250, 255, 255, 255, 255, 255
    };
    return src;
}

// Deterministic odd-sized source, so upscaling in two axes is exercised.
static Image make_odd(int w, int h)
{
    Image src;
    src.width = w;
    src.height = h;
    src.channels = 4;
    src.pixels.resize(static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    for (size_t i = 0; i < src.pixels.size(); ++i)
        src.pixels[i] = static_cast<byte>((i * 7 + 3) & 0xFF);
    return src;
}

int main()
{
    // --- nearest downscale (4x2 -> 3x3): columns repeat, rows clamp ---
    {
        Image img = make_4x2();
        img.resize(3, 3, Filter::Nearest);
        expect_pixels("nearest 4x2->3x3", img, {
            0, 10, 20, 255, 40, 50, 60, 255, 80, 90, 100, 255,
            0, 10, 20, 255, 40, 50, 60, 255, 80, 90, 100, 255,
            160, 170, 180, 255, 200, 210, 220, 255, 230, 240, 250, 255
        });
    }

    // --- bilinear 4x2 -> 3x3 ---
    {
        Image img = make_4x2();
        img.resize(3, 3, Filter::Linear);
        expect_pixels("linear 4x2->3x3", img, {
            7, 17, 27, 255, 60, 70, 80, 255, 113, 123, 133, 255,
            87, 97, 107, 255, 138, 148, 158, 255, 182, 188, 194, 255,
            167, 177, 187, 255, 215, 225, 235, 255, 251, 253, 254, 255
        });
    }

    // --- mipmap chain of the same image ---
    {
        Image src = make_4x2();
        auto mips = src.generate_mipmaps();
        if (mips.size() != 2) {
            std::printf("FAIL mip count %zu\n", mips.size());
            ++failures;
        } else {
            if (mips[0].width != 2 || mips[0].height != 1 ||
                mips[1].width != 1 || mips[1].height != 1) {
                std::printf("FAIL mip dimensions\n");
                ++failures;
            }
            expect_pixels("mip0", mips[0], { 100, 110, 120, 255, 171, 179, 186, 255 });
            expect_pixels("mip1", mips[1], { 136, 145, 153, 255 });
        }
    }

    // --- bilinear upscale on an odd source (exercises both clamps) ---
    {
        Image img = make_odd(5, 3);
        img.resize(2, 7, Filter::Linear);
        expect_pixels("linear 5x3->2x7", img, {
            24, 31, 38, 45, 94, 101, 108, 115,
            44, 51, 58, 65, 114, 112, 119, 126,
            104, 111, 118, 125, 174, 144, 151, 158,
            164, 171, 178, 185, 234, 177, 184, 191,
            114, 121, 128, 135, 184, 155, 162, 169,
            65, 72, 79, 86, 135, 132, 139, 146,
            48, 55, 62, 69, 118, 125, 132, 139
        });
    }

    // --- edge cases: empty image, 1x1, single row/column ---
    {
        Image empty;
        auto mips = empty.generate_mipmaps();
        if (!mips.empty()) { std::printf("FAIL empty mipmaps\n"); ++failures; }
        Image copy = empty;
        copy.resize(4, 4);
        if (copy.width != 0 || copy.height != 0) { std::printf("FAIL empty resize\n"); ++failures; }
        copy.resize(0, 4);
        if (copy.width != 0) { std::printf("FAIL zero-width resize\n"); ++failures; }
    }
    {
        Image one = make_odd(1, 1);
        auto mips = one.generate_mipmaps();
        if (!mips.empty()) { std::printf("FAIL 1x1 mipmaps should be empty\n"); ++failures; }
        Image copy = one;
        copy.resize(1, 1, Filter::Linear);
        expect_pixels("linear 1x1->1x1", copy, one.pixels);
    }
    {
        // 1024x1 must produce a square-by-square chain down to 1x1.
        Image row = make_odd(16, 1);
        auto mips = row.generate_mipmaps();
        if (mips.size() != 4) { std::printf("FAIL 16x1 mip count %zu\n", mips.size()); ++failures; }
        else if (mips.back().width != 1 || mips.back().height != 1) {
            std::printf("FAIL 16x1 final mip size\n");
            ++failures;
        }
    }
    {
        // Whole-image resize to the same geometry is a no-op copy.
        Image same = make_odd(7, 5);
        std::vector<byte> before = same.pixels;
        same.resize(7, 5, Filter::Linear);
        expect_pixels("linear 7x5->7x5 identity", same, before);
    }

    if (failures == 0)
        std::printf("test_image_resize: OK\n");
    return failures == 0 ? 0 : 1;
}
