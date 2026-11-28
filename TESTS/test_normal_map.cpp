// Regression test for TextureImporter::generate_normal_map.
//
// The pass used to copy the whole source image into the destination and then
// overwrite every pixel; it now fills a freshly allocated destination directly
// and hoists the vertical neighbours out of the inner loop. Results must be
// bit-identical, including the clamps at the image edges.
#include "import/image.h"
#include "import/texture.h"

#include <cstdio>
#include <vector>

using namespace q3d::import;

static int failures = 0;

static Image make_ramp(int w, int h)
{
    Image src;
    src.width = w;
    src.height = h;
    src.channels = 4;
    for (int i = 0; i < w * h; ++i) {
        src.pixels.push_back(static_cast<byte>(i * 20));
        src.pixels.push_back(0);
        src.pixels.push_back(0);
        src.pixels.push_back(255);
    }
    return src;
}

static void expect(const char* label, const Image& got, const std::vector<byte>& expected)
{
    if (got.width * got.height * 4 != static_cast<int>(expected.size()) ||
        got.pixels != expected) {
        std::printf("FAIL %s\n", label);
        ++failures;
    }
}

int main()
{
    TextureImporter ti;

    // 3x3 ramp: every row has the same slopes, and the border pixels must use
    // the clamped neighbour (dx or dy == 0 on the edges).
    {
        Image src = make_ramp(3, 3);
        expect("3x3 strength 1", ti.generate_normal_map(src, 1.0f), {
            117, 98, 251, 255, 108, 98, 250, 255, 117, 98, 251, 255,
            118, 73, 242, 255, 109, 73, 241, 255, 118, 73, 242, 255,
            117, 98, 251, 255, 108, 98, 250, 255, 117, 98, 251, 255
        });
        expect("3x3 strength 2.5", ti.generate_normal_map(src, 2.5f), {
            106, 63, 235, 255, 86, 66, 231, 255, 106, 63, 235, 255,
            111, 31, 209, 255, 96, 33, 207, 255, 111, 31, 209, 255,
            106, 63, 235, 255, 86, 66, 231, 255, 106, 63, 235, 255
        });
    }

    // Strength 0 flattens every normal to straight up.
    {
        Image src = make_ramp(3, 3);
        Image flat = ti.generate_normal_map(src, 0.0f);
        std::vector<byte> expected;
        for (int i = 0; i < 9; ++i) {
            // 0.5f * 255.0f truncates to 127, not 128.
            expected.insert(expected.end(), { 127, 127, 255, 255 });
        }
        expect("3x3 strength 0", flat, expected);
    }

    // Degenerate 2x2 image (both axes clamp everywhere).
    {
        Image src = make_ramp(2, 2);
        expect("2x2 strength 1", ti.generate_normal_map(src, 1.0f), {
            117, 107, 253, 255, 117, 107, 253, 255,
            117, 107, 253, 255, 117, 107, 253, 255
        });
    }

    // 1-row / 1-column images must not read out of bounds and must stay flat
    // in the degenerate axis.
    {
        Image row = make_ramp(4, 1);
        Image n = ti.generate_normal_map(row, 1.0f);
        if (n.width != 4 || n.height != 1 || n.pixels.size() != 16) {
            std::printf("FAIL 4x1 geometry\n");
            ++failures;
        }
        for (int i = 0; i < 4; ++i) {
            // dy is 0 on a single row, so 0.5f * 255.0f -> 127.
            if (n.pixels[i * 4 + 1] != 127 || n.pixels[i * 4 + 3] != 255) {
                std::printf("FAIL 4x1 flat vertical component\n");
                ++failures;
                break;
            }
        }
    }

    // Metadata is preserved onto the destination.
    {
        Image src = make_ramp(4, 4);
        src.bit_depth = 16;
        src.is_srgb = false;
        src.source_path = "textures/h.png";
        Image n = ti.generate_normal_map(src, 1.0f);
        if (n.channels != 4 || n.bit_depth != 16 || n.is_srgb ||
            n.source_path != "textures/h.png") {
            std::printf("FAIL metadata not preserved\n");
            ++failures;
        }
    }

    // Non-4-channel input keeps the old "copy, do not touch" behaviour.
    {
        Image src;
        src.width = 2;
        src.height = 2;
        src.channels = 1;
        src.pixels = { 1, 2, 3, 4 };
        Image n = ti.generate_normal_map(src, 1.0f);
        if (n.pixels != src.pixels || n.channels != 4) {
            std::printf("FAIL single-channel passthrough\n");
            ++failures;
        }
    }

    // Empty image.
    {
        Image empty;
        Image n = ti.generate_normal_map(empty, 1.0f);
        if (n.width != 0 || n.height != 0 || !n.pixels.empty()) {
            std::printf("FAIL empty image\n");
            ++failures;
        }
    }

    if (failures == 0)
        std::printf("test_normal_map: OK\n");
    return failures == 0 ? 0 : 1;
}
