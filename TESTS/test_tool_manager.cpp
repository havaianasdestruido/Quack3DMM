// Regression test for ToolManager's id index.
//
// get_tool(), tool_for_hotkey() and palette_tools() used to find tools by
// scanning the whole registered vector; they now consult an id -> tool index.
// Behavior must be unchanged: same lookup results, same palette ordering
// (palette order, not registration order), same "missing id" results, and the
// index must stay in sync across register/unregister.
#include "tools/tool_manager.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace q3d::tools;

static int failures = 0;

static void check(bool cond, const char* what)
{
    if (!cond) {
        std::printf("FAIL %s\n", what);
        ++failures;
    }
}

class TestTool : public ITool
{
public:
    explicit TestTool(std::string id) : id_(std::move(id)) {}
    std::string_view id() const override { return id_; }
    std::string label() const override { return id_; }
    std::string description() const override { return id_; }
    std::string category() const override { return "test"; }
    std::string icon() const override { return ""; }
    int default_hotkey() const override { return 0; }
private:
    std::string id_;
};

int main()
{
    ToolManager& mgr = ToolManager::instance();

    auto a = std::make_shared<TestTool>("alpha");
    auto b = std::make_shared<TestTool>("beta");
    auto c = std::make_shared<TestTool>("gamma");
    mgr.register_tool(a);
    mgr.register_tool(b);
    mgr.register_tool(c);

    // Duplicate registration of the same id is ignored (and must not make the
    // index point at a tool that is not in tools_).
    mgr.register_tool(std::make_shared<TestTool>("beta"));
    check(mgr.all_tools().size() == 3, "duplicate id must not be re-added");

    check(mgr.get_tool("alpha") == a, "get_tool alpha");
    check(mgr.get_tool("beta") == b, "get_tool beta (first registration wins)");
    check(mgr.get_tool("gamma") == c, "get_tool gamma");
    check(mgr.get_tool("nope") == nullptr, "get_tool missing id");
    check(mgr.get_tool(nullptr) == nullptr, "get_tool null id");

    // Palette order follows the palette, not registration order.
    mgr.set_palette_tools({ "gamma", "alpha", "missing", "beta" });
    auto palette = mgr.palette_tools();
    check(palette.size() == 3, "palette skips unknown ids");
    check(palette.size() == 3 && palette[0] == c && palette[1] == a && palette[2] == b,
          "palette ordering");

    mgr.set_palette_tools({ "alpha", "alpha" });
    check(mgr.palette_tools().size() == 2, "palette keeps duplicate entries");

    // Hotkeys resolve through the same index.
    mgr.register_hotkey("beta", 65, 0);
    check(mgr.tool_for_hotkey(65, 0) == b, "tool_for_hotkey resolves");
    mgr.register_hotkey("missing", 66, 0);
    check(mgr.tool_for_hotkey(66, 0) == nullptr, "tool_for_hotkey unknown tool id");
    check(mgr.tool_for_hotkey(999, 0) == nullptr, "tool_for_hotkey unbound key");

    // Unregister must remove the tool from both the vector and the index, so a
    // later register of the same id is accepted again.
    mgr.unregister_tool("beta");
    check(mgr.get_tool("beta") == nullptr, "unregister removes from index");
    check(mgr.all_tools().size() == 2, "unregister removes from vector");
    mgr.set_palette_tools({ "beta", "alpha" });
    check(mgr.palette_tools().size() == 1, "unregistered id drops out of palette");

    auto b2 = std::make_shared<TestTool>("beta");
    mgr.register_tool(b2);
    check(mgr.get_tool("beta") == b2, "re-register after unregister");

    // The vector's iteration order must still be registration order (minus the
    // entry that was erased).
    const auto& all = mgr.all_tools();
    check(all.size() == 3 && all[0] == a && all[1] == c && all[2] == b2,
          "all_tools keeps registration order");

    if (failures == 0)
        std::printf("test_tool_manager: OK\n");
    return failures == 0 ? 0 : 1;
}
