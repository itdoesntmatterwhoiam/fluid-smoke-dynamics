// Adds the sliders of the volumetric smoke mod to the ViSE menu.
// It only talks to vise-menu and writes Fluid Smoke Dynamics.ini, which the smoke mod re-reads while playing.
// No game functions, no graphics, no tick slot: everything runs on one small thread of its own.
#include <vise.h>
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include "../src/presets.hpp"
#include "../src/version.hpp"
namespace fs = std::filesystem;

// Same layout as vise_menu_ext_v1 in VISE's sdk/examples/custom_menu_plugin.cpp (menu extension ABI 1.2).
extern "C" {
typedef uint64_t Handle;
struct MenuExt {
    uint32_t size;
    uint16_t abi_major, abi_minor;
    vise_status_t(VISE_CALL* register_submenu)(const char*, const char*, const char*, Handle*);
    vise_status_t(VISE_CALL* unregister_submenu)(Handle);
    vise_status_t(VISE_CALL* register_action)(const char*, const char*, const char*, void(VISE_CALL*)(void*), void*, Handle*);
    vise_status_t(VISE_CALL* register_toggle)(const char*, const char*, const char*, int32_t, void(VISE_CALL*)(void*, int32_t), void*, Handle*);
    vise_status_t(VISE_CALL* unregister_item)(Handle);
    vise_status_t(VISE_CALL* set_toggle_state)(Handle, int32_t);
    int32_t(VISE_CALL* is_menu_open)(void);
    void* register_int;
    vise_status_t(VISE_CALL* register_float)(const char*, const char*, const char*, float, float, float, float, void(VISE_CALL*)(void*, float), void*, Handle*);
    vise_status_t(VISE_CALL* register_list)(const char*, const char*, const char*, const char* const*, uint32_t, int32_t, void(VISE_CALL*)(void*, int32_t), void*, Handle*);
    vise_status_t(VISE_CALL* register_header)(const char*, const char*, Handle*);
    void* set_int;
    vise_status_t(VISE_CALL* set_float)(Handle, float);
    vise_status_t(VISE_CALL* set_list_index)(Handle, int32_t);
    void *register_info, *set_info_text, *set_label, *set_description;
    vise_status_t(VISE_CALL* set_visible)(Handle, int32_t);
};
}

using namespace smoke;

namespace {
constexpr size_t COUNT = SETTING_COUNT;
HMODULE self;
fs::path ini;
std::mutex mx; // guards looks, dirty, changed_at, reset, chosen, back, refill
Looks looks; // the values of all sliders, and which preset they belong to
bool dirty = false, back = false, refill = false;
int chosen = -1, chosen_part = -1; // chosen_part: -1 for all of them
ULONGLONG changed_at = 0;
unsigned reset = 0;
HANDLE stop_event = nullptr;
std::thread& worker = *new std::thread; // never destroyed: the game may exit without calling shutdown

// Used by the worker thread only (and by shutdown, after the worker has ended).
fs::file_time_type seen{};
const MenuExt* attached = nullptr;
std::array<Handle, COUNT> rows{};
Handle pages[PAGES]{}, all_row = 0, part_rows[PARTS]{};

// Under mx.
void apply_choice() { if (chosen_part < 0) looks.choose(chosen); else looks.choose(chosen, chosen_part); chosen = chosen_part = -1; }

void store(void* user, float v)
{
    const auto i = size_t(user);
    if (!std::isfinite(v)) return;
    std::lock_guard g(mx);
    refill |= looks.change(i, v); // a changed slider makes it Own Settings
    dirty = true;
    changed_at = GetTickCount64();
}
void VISE_CALL on_float(void* user, float v) { store(user, v); }
void VISE_CALL on_toggle(void* user, int32_t v) { store(user, v ? 1.f : 0.f); }
void VISE_CALL on_list(void* user, int32_t v) { store(user, float(v)); }
void VISE_CALL on_all(void*, int32_t v) { std::lock_guard g(mx); chosen = v; chosen_part = -1; }
void VISE_CALL on_part(void* user, int32_t v) { std::lock_guard g(mx); if (chosen >= 0) apply_choice(); chosen = v; chosen_part = int(size_t(user)); }
void VISE_CALL on_back(void*) { std::lock_guard g(mx); back = true; }
void VISE_CALL on_reset(void* user) { std::lock_guard g(mx); reset |= 1u << size_t(user); }

// Reads the file when it changed. True when it did.
bool load()
{
    std::error_code e;
    const auto t = fs::last_write_time(ini, e);
    if (e || t == seen) return false;
    std::ifstream f(ini);
    if (!f) return false;
    const std::string text((std::istreambuf_iterator<char>(f)), {});
    bool before_3 = false;
    const Looks n = Looks::read(text, &before_3);
    seen = t;
    std::lock_guard g(mx);
    if (dirty) return false; // the player is moving a slider: that wins and is saved next
    looks = n;
    dirty = before_3 || !text.starts_with(MARK) || text.find("SnowPreset") == text.npos; // write it out with every setting
    return true;
}

// Writes beside the file and swaps, so the smoke mod never reads half a file. The first foreign file is kept.
bool save(const Looks& l)
{
    std::error_code e;
    if (fs::exists(ini, e)) {
        std::string first;
        { std::ifstream f(ini); std::getline(f, first); }
        auto keep = ini;
        keep.replace_extension(L".before_menu.ini");
        if (!first.starts_with(MARK) && !fs::exists(keep, e) && !fs::copy_file(ini, keep, e)) return false;
    }
    auto temp = ini;
    temp += L".tmp";
    {
        std::ofstream f(temp, std::ios::trunc);
        write_settings(f, l);
        f.close();
        if (!f) return false;
    }
    fs::rename(temp, ini, e); // fails while the smoke mod has the file open: tried again on the next round
    if (e) return false;
    seen = fs::last_write_time(ini, e);
    return true;
}

void save_if_needed(bool now)
{
    Looks v;
    ULONGLONG at;
    {
        std::lock_guard g(mx);
        if (!dirty || (!now && GetTickCount64() - changed_at < 500)) return;
        v = looks;
        at = changed_at;
    }
    if (!save(v)) return;
    std::lock_guard g(mx);
    if (at == changed_at && v.now == looks.now && v.look == looks.look) dirty = false;
}

// Keeps vise-menu loaded while it is being used.
struct Menu {
    HMODULE m = nullptr;
    const MenuExt* e = nullptr;
    Menu()
    {
        if (!GetModuleHandleExW(0, L"vise-menu.asi", &m)) { m = nullptr; return; }
        auto get = (const MenuExt*(VISE_CALL*)(void))GetProcAddress(m, "vise_menu_get_ext_v1");
        e = get ? get() : nullptr;
        if (e && (e->abi_major != 1 || e->size < sizeof(MenuExt))) e = nullptr;
    }
    ~Menu() { if (m) FreeLibrary(m); }
};

void show(const MenuExt* e)
{
    Values v;
    std::array<int, PARTS> look;
    int all;
    { std::lock_guard g(mx); v = looks.now; look = looks.look; all = looks.all(); }
    e->set_list_index(all_row, all);
    for (int p = 0; p < PARTS; p++) e->set_list_index(part_rows[p], look[p]);
    for (size_t i = 0; i < COUNT; i++)
        if (SETTINGS[i].flag) e->set_toggle_state(rows[i], v[i] > .5f);
        else if (SETTINGS[i].names) e->set_list_index(rows[i], int32_t(v[i]));
        else e->set_float(rows[i], v[i]);
}

void attach(const MenuExt* e)
{
    static const char* const id[] = {"fluid_smoke_simple", "fluid_smoke_advanced"};
    static const char* const title[] = {"Fluid Smoke Dynamics - Simple", "Fluid Smoke Dynamics - Advanced"};
    static const char* const help[] = {"The main settings: on/off, performance preset, look presets, smoke look, dust and snow, light and other vehicles.",
                                       "Everything else: performance, smoke shape, lifetime, surfaces, dust, tires, wind, light, walls and troubleshooting."};
    Values v;
    std::array<int, PARTS> look;
    int all;
    { std::lock_guard g(mx); v = looks.now; look = looks.look; all = looks.all(); }
    bool ok = true;
    Handle h = 0;
    for (size_t p = 0; p < PAGES; p++) {
        pages[p] = 0;
        ok = ok && e->register_submenu(id[p], title[p], help[p], &pages[p]) == VISE_OK;
        const auto presets = [&] { // the second group of the Simple page
            ok = ok && e->register_header(id[p], "Presets", &h) == VISE_OK && e->register_list(id[p], LOOK_LABEL, LOOK_HELP, LOOK_NAMES, LOOKS + 1, all, on_all, nullptr, &all_row) == VISE_OK;
            for (int k = 0; k < PARTS; k++) ok = ok && e->register_list(id[p], PART_LABELS[k], PART_HELP[k], LOOK_NAMES, LOOKS, look[k], on_part, (void*)size_t(k), &part_rows[k]) == VISE_OK;
        };
        const char* group = "";
        for (size_t i = 0; ok && i < COUNT; i++) {
            const Setting& s = SETTINGS[i];
            if (s.page != Page(p)) continue;
            if (p == SIMPLE && !strcmp(group, "Main") && strcmp(group, s.group)) presets();
            if (strcmp(group, s.group)) ok = ok && e->register_header(id[p], group = s.group, &h) == VISE_OK;
            ok = ok && (s.flag ? e->register_toggle(id[p], s.label, s.help, v[i] > .5f, on_toggle, (void*)i, &rows[i])
                        : s.names ? e->register_list(id[p], s.label, s.help, s.names, uint32_t(s.hi) + 1, int32_t(v[i]), on_list, (void*)i, &rows[i])
                                    : e->register_float(id[p], s.label, s.help, v[i], s.lo, s.hi, s.step, on_float, (void*)i, &rows[i])) == VISE_OK;
        }
        ok = ok && e->register_header(id[p], "Defaults", &h) == VISE_OK &&
             e->register_action(id[p], "Restore Defaults", "Puts every setting on this page back to its default, the values of Realistic.", on_reset, (void*)p, &h) == VISE_OK;
        if (p == SIMPLE) ok = ok && e->register_action(id[p], "Bring Back Earlier Own Settings", "Brings back the look settings you had before a slider changed inside a preset, or Restore Defaults, replaced them. Press it again to undo.", on_back, nullptr, &h) == VISE_OK;
    }
    if (ok) attached = e;
    else for (auto x : pages) if (x) e->unregister_submenu(x);
}

void run()
{
    for (int n = 0; WaitForSingleObject(stop_event, 100) == WAIT_TIMEOUT; n++) try {
        Menu menu;
        bool refresh = false;
        {
            std::lock_guard g(mx);
            if (reset || chosen >= 0 || back) {
                if (chosen >= 0) apply_choice();
                if (reset) looks.restore(reset);
                if (back) looks.bring_back();
                reset = 0; back = false;
                dirty = refresh = true;
                changed_at = GetTickCount64();
            }
            refresh |= refill;
            refill = false;
        }
        if (n % 5 == 0) refresh |= load();
        if (attached && (menu.e != attached || (n % 10 == 0 && menu.e->set_visible(rows[0], 1) != VISE_OK))) attached = nullptr; // menu was reloaded
        if (!attached) { if (menu.e && n % 10 == 0) attach(menu.e); }
        else if (refresh) show(menu.e);
        save_if_needed(false);
    } catch (...) {}
}
}

BOOL WINAPI DllMain(HMODULE h, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) { self = h; DisableThreadLibraryCalls(h); }
    return TRUE;
}

extern "C" __declspec(dllexport) vise_status_t VISE_CALL vise_plugin_init(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    if (!host || !info) return VISE_ERR_INVALID_ARG;
    if (host->abi_major != 1) return VISE_ERR_ABI_MISMATCH;
    if (worker.joinable()) return VISE_ERR_ALREADY_REGISTERED;
    try {
        const auto text = [](const char* s) { return vise_str_view_t{s, strlen(s)}; };
        info->size = sizeof *info;
        info->abi_major = 1;
        info->abi_minor = 0;
        info->name = text("fluid-smoke-dynamics-menu");
        info->version = text(SMOKE_VERSION_FULL);
        info->author = text("fluid-smoke-dynamics");
        wchar_t p[1024];
        GetModuleFileNameW(self, p, 1024);
        ini = settings_file(fs::path(p).parent_path());
        looks = {};
        stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!stop_event) return VISE_ERR_INTERNAL;
        load();
        worker = std::thread(run);
        return VISE_OK;
    } catch (...) { return VISE_ERR_INTERNAL; }
}

extern "C" __declspec(dllexport) void VISE_CALL vise_plugin_shutdown(const vise_host_api_v1*)
{
    if (!worker.joinable()) return;
    SetEvent(stop_event);
    worker.join();
    try {
        { Menu menu; if (menu.e && menu.e == attached) for (auto h : pages) menu.e->unregister_submenu(h); }
        attached = nullptr;
        save_if_needed(true);
    } catch (...) {}
    CloseHandle(stop_event);
    stop_event = nullptr;
}
