// Regression test for HookSystem::list_hook_points.
//
// The function deduplicates hook names across the before/after/replace tables.
// It used to do that with a std::none_of scan over the names collected so far
// (O(N^2) in string compares); it now uses a set. Enumeration order must stay:
// all before-hook names in map key order, then after-hook names not already
// listed, then replace-hook names not already listed — each group in key order.
#include "event/hook_system.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace q3d::event;

static int failures = 0;

static void expect_order(const char* label, const std::vector<HookSystem::HookPoint>& got,
                         const std::vector<std::string>& expected)
{
    bool ok = got.size() == expected.size();
    for (size_t i = 0; ok && i < expected.size(); ++i)
        ok = got[i].name == expected[i];
    if (!ok) {
        std::printf("FAIL %s: got", label);
        for (const auto& hp : got) std::printf(" %s", hp.name.c_str());
        std::printf(" | expected");
        for (const auto& n : expected) std::printf(" %s", n.c_str());
        std::printf("\n");
        ++failures;
    }
}

int main()
{
    HookSystem& hs = HookSystem::instance();
    hs.unregister_mod_hooks("test");

    if (!hs.list_hook_points().empty()) {
        std::printf("FAIL empty HookSystem should list nothing\n");
        ++failures;
    }

    // Insert deliberately out of alphabetical order to prove map ordering wins.
    hs.register_before_hook("test", "beta_before", []() {}, 0);
    hs.register_before_hook("test", "alpha_before", []() {}, 0);
    hs.register_after_hook("test", "zeta_after", []() {}, 0);
    hs.register_after_hook("test", "alpha_before", []() {}, 0); // already listed
    hs.register_replace_hook("test", "mid_replace", []() {});
    hs.register_replace_hook("test", "zeta_after", []() {});  // already listed

    expect_order("mixed tables", hs.list_hook_points(), {
        "alpha_before", "beta_before", "zeta_after", "mid_replace"
    });

    // A name present in all three tables appears exactly once, at the position
    // of the before-table pass.
    hs.unregister_mod_hooks("test");
    hs.register_after_hook("test", "shared", []() {}, 0);
    hs.register_before_hook("test", "shared", []() {}, 0);
    hs.register_replace_hook("test", "shared", []() {});
    hs.register_after_hook("test", "only_after", []() {}, 0);

    expect_order("shared name in all tables", hs.list_hook_points(), {
        "shared", "only_after"
    });

    if (failures == 0)
        std::printf("test_hook_points: OK\n");
    return failures == 0 ? 0 : 1;
}
