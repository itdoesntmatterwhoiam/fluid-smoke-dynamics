// Settings and menu checks for fake_game.cpp. "render(n)" plays n frames of a drift and returns how many had smoke.
#pragma once
#include "../src/presets.hpp"

#define CHECK_(c, m) do { bool k_ = (c); printf("%s %s\n", k_ ? "OK    " : "FAILED", m); if (!k_) bad++; } while (0)
static const char *SIMPLE_ID = "fluid_smoke_simple", *ADVANCED_ID = "fluid_smoke_advanced";
static HMODULE menu_dll;
template<class F> F menu_fn(const char* n) { return (F)GetProcAddress(menu_dll, n); }
static int set_row(const char* p, const char* l, float v) { return menu_fn<int (*)(const char*, const char*, float)>("set_row")(p, l, v); }
static float get_row(const char* p, const char* l) { return menu_fn<float (*)(const char*, const char*)>("get_row")(p, l); }
static int row_count(const char* p, int kind) { return menu_fn<int (*)(const char*, int)>("row_count")(p, kind); }
static int push_all(const char* p, int high) { return menu_fn<int (*)(const char*, int)>("push_all")(p, high); }
static int press(const char* p, const char* l) { return menu_fn<int (*)(const char*, const char*)>("press")(p, l); }
static bool near_(float a, float b) { return std::abs(a - b) < 1e-4f; }
static smoke::Conf on_disk() { std::ifstream f("Fluid Smoke Dynamics.ini"); return smoke::parse_ini(f); }

// Says where a crash happened (module + offset) instead of dying silently.
static LONG WINAPI on_crash(EXCEPTION_POINTERS* x)
{
    HMODULE m = nullptr;
    char name[MAX_PATH] = "?";
    auto at = (char*)x->ExceptionRecord->ExceptionAddress;
    if (GetModuleHandleExA(6, at, &m)) GetModuleFileNameA(m, name, MAX_PATH);
    printf("FAILED crash 0x%08lX at %s+0x%llX\n", x->ExceptionRecord->ExceptionCode, name, (unsigned long long)(at - (char*)m));
    void* f[24];
    for (int i = 0, n = CaptureStackBackTrace(0, 24, f, nullptr); i < n; i++)
        if (GetModuleHandleExA(6, (char*)f[i], &m) && GetModuleFileNameA(m, name, MAX_PATH)) printf("  %s+0x%llX\n", name, (unsigned long long)((char*)f[i] - (char*)m));
    return EXCEPTION_EXECUTE_HANDLER;
}

// Start from a 2.3 file with French names and two changed values.
static void prepare_settings_file()
{
    std::error_code e;
    for (auto n : {"Fluid Smoke Dynamics.ini", "Fluid Smoke Dynamics.before_menu.ini"}) std::filesystem::remove(n, e);
    std::ifstream f("old_french_settings.ini");
    std::string t((std::istreambuf_iterator<char>(f)), {});
    for (auto [a, b] : {std::pair{"Chauffe = 1.8", "Chauffe = 2.5"}, {"EmissionRate = 1.5", "EmissionRate = 2.0"}})
        if (auto p = t.find(a); p != t.npos) t.replace(p, strlen(a), b);
    std::ofstream("fumee_drift.ini", std::ios::trunc) << t; // under the old name: the mod has to carry it over
}

// The smoke mod with Fluid Smoke Dynamics Menu.asi beside it. Every change has to travel through Fluid Smoke Dynamics.ini.
// original: the smoke mod is version 2.3, which must still read what the menu writes.
template<class F> int test_menu(F render, bool original)
{
    int bad = 0, count[smoke::PAGES][3]{};
    for (auto& s : smoke::SETTINGS) count[s.page][s.flag ? 1 : s.names ? 2 : 0]++;
    const int adv = count[1][0];
    const auto preset = [&] { return int(get_row(SIMPLE_ID, smoke::LOOK_LABEL)); };
    menu_dll = LoadLibraryW(L"vise-menu.asi");
    if (!menu_dll) { printf("FAILED loading the fake menu\n"); return 1; }
    auto wait = [&] { return render(200); }; // the mod looks at the file once a second
    wait();
    CHECK_(row_count(SIMPLE_ID, 3) == count[0][0] && row_count(SIMPLE_ID, 1) == count[0][1] && row_count(SIMPLE_ID, 4) == count[0][2] + 1 + smoke::PARTS && count[0][2] == 2 && preset() >= 0 && count[1][2] == 1 && row_count(ADVANCED_ID, 4) == 1 && row_count(ADVANCED_ID, 3) == adv && row_count(ADVANCED_ID, 1) == count[1][1], "every setting has a row in the menu");
    printf("       Simple: %d sliders, %d switches. Advanced: %d sliders, %d switches\n", count[0][0], count[0][1], count[1][0], count[1][1]);
    CHECK_(near_(get_row(SIMPLE_ID, "Brightness"), 1) && near_(get_row(SIMPLE_ID, "Smoke Height"), 1) && get_row(ADVANCED_ID, "Lamps From The Game") < .5f, "a file from before 3.0 gets the new settings");
    CHECK_(near_(get_row(ADVANCED_ID, "Tire Warm-Up"), 2.5f) && near_(get_row(SIMPLE_ID, "Asphalt Smoke Amount"), 2), "the player's own values are kept");
    CHECK_(std::filesystem::exists("Fluid Smoke Dynamics.before_menu.ini"), "the first settings file is kept");
    CHECK_(set_row(SIMPLE_ID, "Opacity", 2.2f), "a slider moves");
    wait();
    CHECK_(near_(on_disk().r.SmokeOpacity, 2.2f) && near_(on_disk().o.warmUp, 2.5f), "the change is saved with the other values");
    set_row(SIMPLE_ID, "Smoke Height", 2); set_row(ADVANCED_ID, "Gravity", 2.5f); set_row(ADVANCED_ID, "Simulation Speed", .5f);
    wait();
    CHECK_(near_(on_disk().o.level, 2) && near_(on_disk().o.gravity, 2.5f) && near_(on_disk().o.speed, .5f), "height, gravity and simulation speed are saved");
    set_row(SIMPLE_ID, "Fluid Smoke Dynamics", 0);
    wait();
    if (!original) CHECK_(render(20) == 0, "off switch: the mod stops its smoke"); // 2.3 reads its settings under the old name
    set_row(SIMPLE_ID, "Fluid Smoke Dynamics", 1);
    wait();
    CHECK_(render(20) > 10, "on switch: the mod smokes again");
    set_row(ADVANCED_ID, "Add Smoke After DLSS", 1);
    wait();
    if (!original) CHECK_(render(20) == 0, "the After DLSS switch reaches the mod"); // 2.3 reads its settings under the old name
    set_row(ADVANCED_ID, "Add Smoke After DLSS", 0);
    wait();
    smoke::Conf c;
    { std::ofstream f("Fluid Smoke Dynamics.ini", std::ios::trunc); f << "SmokeBrightness = 1.7\nWarmUpSeconds = 2.5\nGameLighting = 1\nSmokeOpacity = 2.2\n"; } // with the 2.4 names
    wait();
    std::string t; { std::ifstream f("Fluid Smoke Dynamics.ini"); t.assign(std::istreambuf_iterator<char>(f), {}); }
    if (!original) {
        set_row(ADVANCED_ID, "Lamps From The Game", 0); wait();
        CHECK_(render(20) > 10, "without the lamps of the game: still running");
        set_row(ADVANCED_ID, "Lamps From The Game", 1); set_row(SIMPLE_ID, "MAX Realism", 1); wait();
        CHECK_(render(20) > 10 && near_(get_row(SIMPLE_ID, "Opacity"), 2.2f), "MAX Realism: running, and the player's own settings are untouched");
        set_row(SIMPLE_ID, "MAX Realism", 0); wait();
        { const float own = get_row(ADVANCED_ID, "Smoke Resolution"); set_row(SIMPLE_ID, "Performance Preset", 4); wait();
          CHECK_(render(20) > 10 && near_(on_disk().o.preset, 4) && near_(smoke::effective(on_disk()).o.resolution, .3f) && near_(get_row(ADVANCED_ID, "Smoke Resolution"), own) && near_(on_disk().o.resolution, own), "Performance Preset: running, and the player's own settings are untouched"); }
        set_row(SIMPLE_ID, "Performance Preset", 0); wait();
    }
    CHECK_(near_(get_row(SIMPLE_ID, "Brightness"), 1.7f), "an edit to the file shows up in the menu");
    CHECK_(t.find("Chauffe = 2.5") != t.npos && t.find("WarmUpSeconds") == t.npos, "a 2.4 file is turned back into names the original reads");
    push_all(SIMPLE_ID, 0); push_all(ADVANCED_ID, 0); wait();
    push_all(SIMPLE_ID, 1); push_all(ADVANCED_ID, 1); wait();
    CHECK_(render(60) > 40, "all sliders at their lowest, then highest: still running");
    press(SIMPLE_ID, "Restore Defaults"); wait();
    CHECK_(near_(on_disk().r.SmokeOpacity, Tuning{}.SmokeOpacity) && near_(get_row(SIMPLE_ID, "Opacity"), Tuning{}.SmokeOpacity) && near_(on_disk().r.WheelSwirl, 3), "Restore Defaults resets its own page only");
    press(ADVANCED_ID, "Restore Defaults"); wait();
    smoke::Conf d; c = on_disk();
    bool all = true;
    for (auto& s : smoke::SETTINGS) all &= near_(get_value(s, c), get_value(s, d));
    CHECK_(all, "both pages back to defaults");
    CHECK_(preset() == smoke::REALISTIC, "both pages back to defaults: Realistic");
    // The presets, all the way: menu, file, and the smoke mod that reads the file.
    {
        const auto disk = [] { std::ifstream f("Fluid Smoke Dynamics.ini"); return smoke::Looks::read(std::string((std::istreambuf_iterator<char>(f)), {})); };
        const auto shown = [&](const smoke::Values& v) { bool k = true; for (size_t i = 0; i < smoke::SETTING_COUNT; i++) { auto& s = smoke::SETTINGS[i]; k &= near_(get_row(s.page ? ADVANCED_ID : SIMPLE_ID, s.label), v[i]); } return k; };
        set_row(SIMPLE_ID, "Opacity", 2.35f); set_row(ADVANCED_ID, "Puff Strength", .33f); set_row(ADVANCED_ID, "View Distance", 120); wait();
        CHECK_(preset() == smoke::MIXED && get_row(SIMPLE_ID, smoke::PART_LABELS[0]) == smoke::OWN && get_row(SIMPLE_ID, smoke::PART_LABELS[1]) == smoke::REALISTIC, "a changed slider makes tire smoke Own Settings, dirt stays Realistic: All shows Mixed");
        set_row(SIMPLE_ID, "Dirt Dust Amount", 2); set_row(SIMPLE_ID, "Sand Dust Amount", 2); set_row(SIMPLE_ID, "Snow Spray Amount", 2); wait(); CHECK_(preset() == smoke::OWN, "all four are Own Settings");
        const smoke::Values mine = disk().now; printf("       own: View Distance %g in the file, %g in the menu; Opacity %g\n", mine[std::find_if(std::begin(smoke::SETTINGS), std::end(smoke::SETTINGS), [](auto& s) { return !strcmp(s.key, "RenderDistance"); }) - std::begin(smoke::SETTINGS)], get_row(ADVANCED_ID, "View Distance"), get_row(SIMPLE_ID, "Opacity"));
        for (int k : {1, 0, 2, 1}) {
            set_row(SIMPLE_ID, smoke::LOOK_LABEL, float(k)); wait();
            const smoke::Values want = smoke::Looks::with(mine, k); const auto d_ = disk(); bool fits = d_.all() == k; for (size_t i = 0; i < smoke::SETTING_COUNT; i++) fits &= smoke::alike(d_.now[i], want[i]);
            char m[120]; snprintf(m, sizeof m, "%s: exactly its values in the menu and in the file", smoke::LOOK_NAMES[k]);
            if (d_.all() != k || preset() != k) printf("       the menu shows %d, the file %d\n", preset(), d_.all());
            for (size_t i = 0; i < smoke::SETTING_COUNT; i++) { auto& s = smoke::SETTINGS[i]; const float in = get_row(s.page ? ADVANCED_ID : SIMPLE_ID, s.label); if (!smoke::alike(d_.now[i], want[i]) || !near_(in, want[i])) printf("       %s: file %g, menu %g, wanted %g\n", s.key, d_.now[i], in, want[i]); }
            CHECK_(fits && preset() == k && shown(want) && near_(get_row(ADVANCED_ID, "View Distance"), 120), m);
        }
        CHECK_(render(20) > 10, "the smoke runs with a preset");
        for (int p = 0; p < smoke::PARTS; p++) { set_row(SIMPLE_ID, smoke::LOOK_LABEL, 0); wait(); set_row(SIMPLE_ID, smoke::PART_LABELS[p], 2); wait(); const auto d_ = disk(); bool k = preset() == smoke::MIXED && shown(d_.now); for (int q = 0; q < smoke::PARTS; q++) k &= d_.look[q] == (q == p ? 2 : 0) && get_row(SIMPLE_ID, smoke::PART_LABELS[q]) == float(q == p ? 2 : 0) && d_.is(q == p ? 2 : 0, q); char m[120]; snprintf(m, sizeof m, "%s: OLD in the menu and the file, the other three stay Realistic", smoke::PART_LABELS[p]); CHECK_(k, m); }
        set_row(SIMPLE_ID, smoke::LOOK_LABEL, float(smoke::MIXED)); wait(); CHECK_(preset() == smoke::MIXED && get_row(SIMPLE_ID, smoke::PART_LABELS[3]) == 2, "choosing Mixed by hand changes nothing");
        menu_fn<void (*)(const char*, const char*)>("save_rows")(SIMPLE_ID, "menu_rows.txt"); // for a picture of the menu
        set_row(SIMPLE_ID, smoke::LOOK_LABEL, float(smoke::OWN)); wait();
        CHECK_(preset() == smoke::OWN && shown(mine), "Own Settings brings everything back");
        set_row(SIMPLE_ID, smoke::LOOK_LABEL, 2); wait(); set_row(SIMPLE_ID, "Opacity", 1.5f); wait();
        CHECK_(get_row(SIMPLE_ID, smoke::PART_LABELS[0]) == smoke::OWN && near_(get_row(SIMPLE_ID, "Opacity"), 1.5f) && near_(get_row(SIMPLE_ID, "Shadows"), 1.2f), "a slider changed in OLD: Own Settings, starting from OLD");
        press(SIMPLE_ID, "Bring Back Earlier Own Settings"); wait(); set_row(SIMPLE_ID, smoke::LOOK_LABEL, float(smoke::OWN)); wait();
        for (size_t i = 0; i < smoke::SETTING_COUNT; i++) { auto& q = smoke::SETTINGS[i]; const float in = get_row(q.page ? ADVANCED_ID : SIMPLE_ID, q.label); if (!near_(in, mine[i])) printf("       %s: menu %g, wanted %g\n", q.key, in, mine[i]); }
        CHECK_(shown(mine), "and the earlier own values can be brought back");
        press(SIMPLE_ID, "Restore Defaults"); wait(); CHECK_(preset() == smoke::MIXED && get_row(SIMPLE_ID, smoke::PART_LABELS[0]) == smoke::OWN, "one page restored, the other differs: tire smoke is Own Settings");
        press(ADVANCED_ID, "Restore Defaults"); wait(); CHECK_(preset() == smoke::REALISTIC, "both restored: Realistic");
    }
    menu_fn<void (*)()>("forget_all")(); wait();
    CHECK_(row_count(ADVANCED_ID, 3) == adv && preset() == smoke::REALISTIC, "the pages come back after the menu was reloaded");
    return bad;
}

static void change_before_exit() { set_row(SIMPLE_ID, "Asphalt Smoke Amount", 3); }
static int test_menu_gone()
{
    int bad = 0;
    CHECK_(row_count(SIMPLE_ID, 3) == 0 && row_count(ADVANCED_ID, 3) == 0, "shutdown takes the pages out of the menu");
    CHECK_(near_(on_disk().r.EmissionRate, 3), "a change made just before closing is saved");
    return bad;
}
