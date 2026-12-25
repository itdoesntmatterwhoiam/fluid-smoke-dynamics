// Stands in for vise-menu.asi: VISE's own menu registry, plus a few exports to act as the player.
#include "plugin_menu_registry.hpp"
#define OUT_ extern "C" __declspec(dllexport)

OUT_ const vise_menu_ext_v1* VISE_CALL vise_menu_get_ext_v1(void) { return vise_menu::global_plugin_menu_ext_v1(); }

static std::optional<vise_menu::ExtItemSnapshot> row(const char* page, const char* label)
{
    for (auto& i : vise_menu::global_plugin_menu_registry().snapshot_items(page))
        if (i.label == label) return i;
    return std::nullopt;
}
OUT_ int row_count(const char* page, int kind)
{
    int n = 0;
    for (auto& i : vise_menu::global_plugin_menu_registry().snapshot_items(page)) n += (int)i.kind == kind;
    return n;
}
// Same two steps as the menu: store the value, then tell the plugin.
OUT_ int set_row(const char* page, const char* label, float v)
{
    auto& reg = vise_menu::global_plugin_menu_registry();
    auto r = row(page, label);
    if (!r) return 0;
    if (r->kind == vise_menu::ExtItemKind::Float) return reg.set_float(r->handle, v) == VISE_OK && reg.notify_float(r->handle, v);
    if (r->kind == vise_menu::ExtItemKind::List) return reg.set_list_index(r->handle, int(v)) == VISE_OK && reg.notify_int(r->handle, int(v));
    return reg.invoke_toggle(r->handle, v > .5f);
}
OUT_ float get_row(const char* page, const char* label)
{
    auto r = row(page, label);
    if (!r) return -999;
    return r->kind == vise_menu::ExtItemKind::Float ? r->float_value : r->kind == vise_menu::ExtItemKind::List ? float(r->int_value) : r->toggle_state ? 1.f : 0.f;
}
OUT_ int press(const char* page, const char* label)
{
    auto r = row(page, label);
    return r && vise_menu::global_plugin_menu_registry().invoke_action(r->handle);
}
// Every slider to its lowest (0) or highest (1) value.
OUT_ int push_all(const char* page, int high)
{
    int n = 0;
    for (auto& i : vise_menu::global_plugin_menu_registry().snapshot_items(page))
        if (i.kind == vise_menu::ExtItemKind::Float) n += set_row(page, i.label.c_str(), high ? i.float_max : i.float_min);
        else if (i.kind == vise_menu::ExtItemKind::List) n += set_row(page, i.label.c_str(), high ? float(i.options.size() - 1) : 0);
    return n;
}
OUT_ void forget_all() { vise_menu::global_plugin_menu_registry().clear(); }
