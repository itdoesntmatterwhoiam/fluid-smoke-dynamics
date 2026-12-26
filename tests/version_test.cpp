// The version of both finished plugins: what Windows shows, what VISE is told and what the log says must all be the one from src/version.hpp.
//   version_test <folder with the two .asi>
#include <vise.hpp>
#include <windows.h>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <regex>
#include <string>
#include "version.hpp"
static int bad = 0; static void check(bool ok, const std::string& s) { printf("%s %s\n", ok ? "OK    " : "FAILED", s.c_str()); bad += !ok; }
int main(int ac, char** av) {
    const std::string dir = ac > 1 ? av[1] : "."; const std::string full = SMOKE_VERSION_FULL, name = "Fluid Smoke Dynamics";
    for (const std::string about : {name, name + " Menu"}) {
        const std::string file = about + ".asi", path = dir + "/" + file; DWORD none; const DWORD n = GetFileVersionInfoSizeA(path.c_str(), &none); check(n > 0, file + " has version details"); if (!n) continue;
        std::string b(n, 0); GetFileVersionInfoA(path.c_str(), 0, n, b.data()); VS_FIXEDFILEINFO* f; UINT k; VerQueryValueA(b.data(), "\\", (void**)&f, &k); char num[60]; snprintf(num, 60, "%u.%u.%u.%u", HIWORD(f->dwFileVersionMS), LOWORD(f->dwFileVersionMS), HIWORD(f->dwFileVersionLS), LOWORD(f->dwFileVersionLS)); check(num == full + ".0", file + " file version " + num);
        check(f->dwFileVersionMS == f->dwProductVersionMS && f->dwFileVersionLS == f->dwProductVersionLS, "   product number is the same");
        auto value = [&](const char* w) { char* s; UINT m; return VerQueryValueA(b.data(), (std::string("\\StringFileInfo\\040904B0\\") + w).c_str(), (void**)&s, &m) && m ? std::string(s) : std::string("missing"); };
        for (auto [w, want] : {std::pair<const char*, std::string>{"FileVersion", full + ".0"}, {"ProductVersion", SMOKE_VERSION}, {"ProductName", name}, {"FileDescription", about}, {"OriginalFilename", file}, {"Comments", "missing"}, {"CompanyName", "missing"}, {"LegalCopyright", "missing"}}) check(value(w) == want, std::string("   ") + w + ": " + value(w));
        std::ifstream i(path, std::ios::binary); const std::string all((std::istreambuf_iterator<char>(i)), {}); static const std::regex folder("[A-Za-z]:[\\\\/](Users|Program|dont|[A-Za-z ]+[\\\\/][A-Za-z ]+[\\\\/])"); std::smatch m; const bool has = std::regex_search(all, m, folder); check(!has, "   no folder paths inside" + (has ? ": " + m.str() : "")); if (about == name) check(all.find(name + " " SMOKE_VERSION " loaded") != all.npos, "   the log says " SMOKE_VERSION);
        // VISE asks a plugin for its version when it starts. The smoke plugin is told that its tick is not wanted, so it ends at once.
        const HMODULE h = LoadLibraryA(path.c_str()); if (!h) { check(false, "   can be loaded"); continue; } vise_host_api_v1 api{}; api.size = sizeof api; api.abi_major = 1; api.abi_minor = 4; api.register_tick = [](void*, vise_tick_fn, void*, vise_handle_t*) -> vise_status_t { return VISE_ERR_INTERNAL; }; vise_plugin_info_v1 info{}; info.size = sizeof info;
        const auto r = ((vise_plugin_entry_fn)GetProcAddress(h, "vise_plugin_init"))(&api, &info); const std::string told(info.version.data ? info.version.data : "", info.version.len); check(told == full, "   VISE is told " + told); if (r == VISE_OK) ((vise_plugin_shutdown_fn)GetProcAddress(h, "vise_plugin_shutdown"))(&api); FreeLibrary(h);
    }
    printf(bad ? "%d FAILED\n" : "ALL GOOD\n", bad); return bad;
}
