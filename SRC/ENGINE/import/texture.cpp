#include "texture.h"
#include "image.h"
#include <cmath>
#include <cstddef>

namespace q3d {
namespace import {

shared_ptr<TextureAsset> TextureImporter::import(const char* vpath, const TextureOptions&)
{
    if (!vpath)
        return {};
    Image img = ImageLoader::load(vpath);
    if (img.width <= 0 || img.height <= 0 || img.pixels.empty())
        return {};
    auto tex = std::make_shared<TextureAsset>();
    tex->width = img.width;
    tex->height = img.height;
    tex->layers = 1;
    return tex;
}

void TextureImporter::set_compression_mode(CompressionMode mode)
{
    _mode = mode;
}

shared_ptr<KTX2Image> TextureImporter::compress_bc7(const Image& img)
{
    auto kt = std::make_shared<KTX2Image>();
    kt->width = img.width;
    kt->height = img.height;
    kt->basis_data.clear();
    kt->is_transcoded = false;
    return kt;
}

Image TextureImporter::generate_normal_map(const Image& img, float strength)
{
    // Every pixel of the output is written below, so build the destination
    // directly instead of copying the full source image first (at 4096^2 that
    // was a pointless 64 MB memcpy in front of a 240 ms pass).
    Image out;
    out.width = img.width;
    out.height = img.height;
    out.channels = 4;
    out.bit_depth = img.bit_depth;
    out.is_srgb = img.is_srgb;
    out.source_path = img.source_path;
    if (out.width <= 0 || out.height <= 0 || img.pixels.empty())
        return out;
    const size_t needed = static_cast<size_t>(out.width) * static_cast<size_t>(out.height) * 4;
    if (img.pixels.size() < needed) {
        // Not a 4-channel image (the only layout this pass indexes). Keep the
        // old 'copy the source and leave it alone' result instead of reading
        // past the end of the buffer.
        out = img;
        out.channels = 4;
        return out;
    }
    out.pixels.resize(needed);
    const int stride = 4;
    const ptrdiff_t row_bytes = static_cast<ptrdiff_t>(img.width) * stride;
    for (int y = 0; y < out.height; ++y) {
        // The vertical neighbours and the row bases are loop-invariant in x.
        int ym1 = y > 0 ? y - 1 : y;
        int yp1 = y + 1 < out.height ? y + 1 : y;
        const unsigned char* row_center = img.pixels.data() + static_cast<ptrdiff_t>(y) * row_bytes;
        const unsigned char* row_up = img.pixels.data() + static_cast<ptrdiff_t>(ym1) * row_bytes;
        const unsigned char* row_down = img.pixels.data() + static_cast<ptrdiff_t>(yp1) * row_bytes;
        for (int x = 0; x < out.width; ++x) {
            int xm1 = x > 0 ? x - 1 : x;
            int xp1 = x + 1 < out.width ? x + 1 : x;
            const unsigned char* pL = row_center + xm1 * stride;
            const unsigned char* pR = row_center + xp1 * stride;
            const unsigned char* pU = row_up + x * stride;
            const unsigned char* pD = row_down + x * stride;
            float hL = pL[0] / 255.0f;
            float hR = pR[0] / 255.0f;
            float hU = pU[0] / 255.0f;
            float hD = pD[0] / 255.0f;
            float dx = (hL - hR) * strength;
            float dy = (hU - hD) * strength;
            float dz = 1.0f;
            float len = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (len == 0.0f)
                len = 1.0f;
            dx /= len;
            dy /= len;
            dz /= len;
            unsigned char* pOut = &out.pixels[(y * out.width + x) * stride];
            pOut[0] = static_cast<unsigned char>((dx * 0.5f + 0.5f) * 255.0f);
            pOut[1] = static_cast<unsigned char>((dy * 0.5f + 0.5f) * 255.0f);
            pOut[2] = static_cast<unsigned char>((dz * 0.5f + 0.5f) * 255.0f);
            pOut[3] = 255;
        }
    }
    return out;
}

Image TextureImporter::generate_ao_map(const Image& img)
{
    Image out = img;
    return out;
}

Image TextureImporter::height_to_normal(const Image& img)
{
    return generate_normal_map(img, 1.0f);
}

shared_ptr<TextureAsset> TextureImporter::import_cubemap(
    const char* px, const char* nx,
    const char* py, const char* ny,
    const char* pz, const char* nz,
    const TextureOptions& opts)
{
    (void)opts;
    if (!px || !nx || !py || !ny || !pz || !nz)
        return {};
    auto tex = std::make_shared<TextureAsset>();
    tex->layers = 6;
    return tex;
}

shared_ptr<TextureAsset> TextureImporter::import_equirectangular(const char* vpath, const TextureOptions& opts)
{
    (void)opts;
    return import(vpath, opts);
}

shared_ptr<TextureAsset> TextureImporter::import_3d(const vector<const char*>& slices, const TextureOptions& opts)
{
    (void)opts;
    if (slices.empty())
        return {};
    auto tex = std::make_shared<TextureAsset>();
    tex->layers = static_cast<int>(slices.size());
    return tex;
}

shared_ptr<TextureAsset> TextureImporter::import_array(const vector<const char*>& paths, const TextureOptions& opts)
{
    (void)opts;
    if (paths.empty())
        return {};
    auto tex = std::make_shared<TextureAsset>();
    tex->layers = static_cast<int>(paths.size());
    return tex;
}

} // namespace import
} // namespace q3d
