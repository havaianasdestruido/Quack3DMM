// Regression test for TextureBaker::bake_all.
//
// bake_all used to run bake_ao() once per AO-derived channel (7 times, each a
// deterministic full-size bake) and handed every channel its own copy. It now
// runs the bake once and copies the result, so every derived channel must still
// be bit-identical to a standalone bake_ao()/bake_curvature() call.
#include "import/image.h"
#include "import/texture_baker.h"

#include <cstdio>

using namespace q3d::import;

static int failures = 0;

static void expect_same(const char* what, const Image& got, const Image& reference)
{
    if (got.width != reference.width || got.height != reference.height ||
        got.channels != reference.channels || got.pixels != reference.pixels) {
        std::printf("FAIL %s differs from standalone bake\n", what);
        ++failures;
    }
}

// The old implementation, kept here so the test compares against real behavior
// rather than against a re-derivation of "what it should be".
static TextureBaker::PBRMaps bake_all_reference(TextureBaker& baker, const Mesh& mesh,
                                                const Material& mat, int size)
{
    (void)mat;
    TextureBaker::PBRMaps out;
    out.albedo = baker.bake_ao(mesh, size, 1);
    out.normal = baker.bake_ao(mesh, size, 1);
    out.roughness = baker.bake_ao(mesh, size, 1);
    out.metallic = baker.bake_ao(mesh, size, 1);
    out.ao = baker.bake_ao(mesh, size, 1);
    out.height = baker.bake_curvature(mesh, size);
    out.opacity = baker.bake_ao(mesh, size, 1);
    out.emissive = baker.bake_ao(mesh, size, 1);
    return out;
}

int main()
{
    TextureBaker baker;
    Mesh mesh;
    Material mat;

    // Small, awkward and ordinary sizes (including 1, where the gradient
    // denominator guards against a divide-by-zero).
    const int sizes[] = { 1, 3, 17, 64, 128 };
    for (int size : sizes) {
        TextureBaker::PBRMaps got = baker.bake_all(mesh, mat, size);
        TextureBaker::PBRMaps ref = bake_all_reference(baker, mesh, mat, size);

        expect_same("albedo", got.albedo, ref.albedo);
        expect_same("normal", got.normal, ref.normal);
        expect_same("roughness", got.roughness, ref.roughness);
        expect_same("metallic", got.metallic, ref.metallic);
        expect_same("ao", got.ao, ref.ao);
        expect_same("height", got.height, ref.height);
        expect_same("opacity", got.opacity, ref.opacity);
        expect_same("emissive", got.emissive, ref.emissive);

        // The channels really are distinct objects (no aliasing of one buffer
        // that would make a later edit corrupt the others).
        if (!got.albedo.pixels.empty()) {
            got.albedo.pixels[0] = 7;
            if (got.normal.pixels[0] == 7) {
                std::printf("FAIL albedo/normal share storage\n");
                ++failures;
            }
        }
        if (got.ao.width != size || got.height.width != size) {
            std::printf("FAIL unexpected map size for size=%d\n", size);
            ++failures;
        }
    }

    if (failures == 0)
        std::printf("test_texture_bake_all: OK\n");
    return failures == 0 ? 0 : 1;
}
