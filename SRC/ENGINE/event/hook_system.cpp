#include "hook_system.h"

#include <algorithm>
#include <set>
#include <utility>

namespace q3d {
namespace event {

HookSystem &HookSystem::instance() {
    static HookSystem hooks;
    return hooks;
}

const std::vector<HookSystem::HookEntry> *HookSystem::get_before_hooks(std::string_view name) {
    auto it = before_hooks_.find(name);
    return it != before_hooks_.end() ? &it->second : nullptr;
}

const std::vector<HookSystem::HookEntry> *HookSystem::get_after_hooks(std::string_view name) {
    auto it = after_hooks_.find(name);
    return it != after_hooks_.end() ? &it->second : nullptr;
}

const std::vector<HookCallback> *HookSystem::get_replace_hooks(std::string_view name) {
    auto it = replace_hooks_.find(name);
    return it != replace_hooks_.end() ? &it->second : nullptr;
}

void HookSystem::register_before_hook(const char *mod_id, const char *name, HookCallback cb, int priority) {
    (void)mod_id;
    auto &vec = before_hooks_[name];
    vec.emplace_back(priority, std::move(cb));
    for (int i = vec.size() - 1; i > 0 && vec[i].first > vec[i-1].first; --i) {
        std::swap(vec[i], vec[i-1]);
    }
}

void HookSystem::register_after_hook(const char *mod_id, const char *name, HookCallback cb, int priority) {
    (void)mod_id;
    auto &vec = after_hooks_[name];
    vec.emplace_back(priority, std::move(cb));
    for (int i = vec.size() - 1; i > 0 && vec[i].first > vec[i-1].first; --i) {
        std::swap(vec[i], vec[i-1]);
    }
}

void HookSystem::register_replace_hook(const char *mod_id, const char *name, HookCallback cb) {
    (void)mod_id;
    auto &vec = replace_hooks_[name];
    vec.emplace_back(std::move(cb));
}

void HookSystem::unregister_mod_hooks(const char *mod_id) {
    (void)mod_id;
    before_hooks_.clear();
    after_hooks_.clear();
    replace_hooks_.clear();
}

std::vector<HookSystem::HookPoint> HookSystem::list_hook_points() const {
    std::vector<HookPoint> out;
    // Dedupe through a set instead of scanning `out` for every candidate name.
    // With every hook point registered in both the before- and after-tables the
    // old std::none_of scan made this O(N^2) (and O(N^2) in string compares).
    // Iteration order is unchanged: before_hooks_ first, then the after and
    // replace names not already emitted, all in std::map key order.
    std::set<std::string, std::less<>> seen;
    for (const auto &kv : before_hooks_) {
        HookPoint hp;
        hp.name = kv.first;
        seen.insert(hp.name);
        out.push_back(std::move(hp));
    }
    for (const auto &kv : after_hooks_) {
        if (seen.insert(kv.first).second) {
            HookPoint hp;
            hp.name = kv.first;
            out.push_back(std::move(hp));
        }
    }
    for (const auto &kv : replace_hooks_) {
        if (seen.insert(kv.first).second) {
            HookPoint hp;
            hp.name = kv.first;
            out.push_back(std::move(hp));
        }
    }
    return out;
}

} // namespace event
} // namespace q3d
