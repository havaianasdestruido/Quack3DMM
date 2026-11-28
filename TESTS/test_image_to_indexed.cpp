// Regression test for Image::to_indexed.
//
// The palette build is a single pass over the pixels with a hash lookup per
// pixel. This pins the mapping (first-seen order, overflow fallback to index 0)
// so later changes to the lookup structure cannot silently reorder the palette.
#include "import/image.h"

#include <cstdio>
#include <vector>

using namespace q3d::import;

static int failures = 0;

static void check(bool cond, const char* what)
{
    if (!cond) {
        std::printf("FAIL %s\n", what);
        ++failures;
    }
}

int main()
{
    // 2x2 image with three distinct colors; the first is repeated.
    Image img;
    img.width = 2;
    img.height = 2;
    img.channels = 4;
    img.pixels = {
        255, 0, 0, 255,     0, 255, 0, 255,
        0, 0, 255, 255,     255, 0, 0, 255
    };

    std::vector<byte> indices;
    std::vector<Color> palette;
    img.to_indexed(indices, palette, 256);

    check(indices.size() == 4, "one index per pixel");
    check(palette.size() == 3, "duplicate colors collapse into one palette entry");
    check(indices.size() == 4 && indices[0] == 0 && indices[1] == 1 && indices[2] == 2 &&
          indices[3] == 0, "first-seen palette order and reuse");
    check(palette.size() == 3 && palette[0].r == 255 && palette[0].g == 0 && palette[0].b == 0,
          "palette[0] is the first color seen");
    check(palette.size() == 3 && palette[2].b == 255 && palette[2].r == 0,
          "palette[2] is the third color seen");

    // A palette cap smaller than the color count sends new colors to index 0.
    std::vector<byte> capped_indices;
    std::vector<Color> capped_palette;
    img.to_indexed(capped_indices, capped_palette, 2);
    check(capped_palette.size() == 2, "palette respects max_colors");
    check(capped_indices.size() == 4 && capped_indices[0] == 0 && capped_indices[1] == 1 &&
          capped_indices[2] == 0 && capped_indices[3] == 0,
          "colors past the cap fall back to index 0");

    // Alpha participates in the key: same RGB with different alpha are distinct.
    Image alpha_img;
    alpha_img.width = 2;
    alpha_img.height = 1;
    alpha_img.channels = 4;
    alpha_img.pixels = { 10, 20, 30, 255, 10, 20, 30, 0 };
    std::vector<byte> alpha_indices;
    std::vector<Color> alpha_palette;
    alpha_img.to_indexed(alpha_indices, alpha_palette, 256);
    check(alpha_palette.size() == 2, "alpha is part of the palette key");

    // Degenerate inputs clear their outputs and return early.
    {
        Image empty;
        std::vector<byte> idx(3, 9);
        std::vector<Color> pal(2, Color{ 1, 1, 1, 1 });
        empty.to_indexed(idx, pal, 256);
        check(idx.empty() && pal.empty(), "empty image clears outputs");
    }
    {
        Image one = img;
        std::vector<byte> idx;
        std::vector<Color> pal;
        one.to_indexed(idx, pal, 0);
        check(idx.empty() && pal.empty(), "max_colors <= 0 clears outputs");
    }

    if (failures == 0)
        std::printf("test_image_to_indexed: OK\n");
    return failures == 0 ? 0 : 1;
}
