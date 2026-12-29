// The game's own sun and moon. Everything comes from the running game: direction, strength and color (light table in the program's data), the shadow images with
// the four cameras they were drawn with, the table of what the air lets through, and how bright the whole picture is. Only reads and copies, nothing of the game is changed.
// All of it is found by its form after every start. Whatever is missing or makes no sense: no sun in the smoke, never a guess.
#pragma once
#include "light_lists.hpp"
#include <d3d12.h>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <wrl/client.h>
#include "sun_table.hpp"
namespace sun {
using Microsoft::WRL::ComPtr;
struct Step { bool on = false; float wide = 0, za = 0, zb = 0, axis[3][3]{}, at[3]{}; }; // one of the four shadow images: clip x, y = axis 0, 1 . (place - at) * 2 / wide, depth = axis 2 . (place - at) * za + zb. Axis 2 points to the light
struct Cameras { Step s[4]; bool ok = false; };
struct Light { bool on = false, moon = false; float to[3]{}, power[3]{}, height = 0, tint[3]{}, lux = 0, factor = 0; Cameras cams[4]; ID3D12Resource* maps[2]{}; int newest = 0; float average = 0; bool average_ok = false; int why = 0; bool old = false; }; // power: lux after the air. cams: this picture's two copies, then those of the picture before. why: 0 all there, 1 light table not readable, 2 the game has no light on, 3 no cameras, 4 no shadow image, 5 no table of the air. old: not readable for a while
inline constexpr float PI = 3.14159265f;

// ---- the numbers in the program's data
constexpr size_t BEFORE = 24 * 16, CAMERA = 28 * 16; // a camera is known by the window it draws into: that stands 384 bytes after its projection
inline bool camera_from(const uint8_t* p, Step& o, int& step, float& size) { // p: 384 bytes before the window
    float f[28][4]; memcpy(f, p, sizeof f); const float* w = f[24]; if (!(w[0] >= 256 && w[0] <= 8192) || w[1] != 0 || f[25][0] != 0 || f[25][1] != -w[0] || f[27][0] != w[0] || f[27][3] != 1) return false;
    const float k = (f[27][1] / w[0] - 1) * .5f; step = (int)std::lround(k); if (step < 0 || step > 3 || std::abs(k - step) > 1e-4f || !(f[0][0] > 0) || !(std::abs(f[0][0] - f[1][1]) < 1e-5f * f[0][0]) /* they differ in the last digit at noon */ || f[3][3] != 1 || f[0][1] != 0 || f[1][0] != 0) return false; size = w[0] * 2;
    for (int i = 0; i < 3; i++) { float l = 0; for (int j = 0; j < 3; j++) { o.axis[i][j] = f[4 + i][j]; l += f[4 + i][j] * f[4 + i][j]; } if (!(std::abs(l - 1) < 1e-3f)) return false; o.at[i] = f[7][i]; if (!(std::abs(o.at[i]) < 60000)) return false; }
    o.wide = 2 / f[0][0]; o.za = f[2][2]; o.zb = f[3][2]; o.on = o.wide > 1 && o.wide < 4000 && o.za < 0 && o.za > -1; return true; // a step the game does not use has no width
}
class Reader {
public:
    std::function<void(const std::string&)> note = [](const std::string&) {}; std::atomic<bool> wanted{false};
    bool start(HMODULE self) { self_ = self; buf_ = lists::mine(lists::PIECE + 2 * lists::PAGE); if (!buf_) return false; quit_ = false; thread_ = std::thread([this] { try { work(); } catch (...) {} }); return true; }
    void end() { quit_ = true; if (thread_.joinable()) thread_.join(); }
    ~Reader() { end(); }
    bool table(sun_table::Table& t) { uint64_t a[4]; int n; { std::lock_guard g(mx_); n = n_table_; memcpy(a, table_, sizeof a); } for (int k = 0; k < 3; k++) { for (int i = 0; i < n; i++) { bool off; if (lists::take(&t, a[i], sizeof t) && sun_table::reads(t.f, off)) { if (off) t.f[3] = 0; missed_ = 0; return true; } } if (n) SwitchToThread(); } /* the game may be writing it right now */ if (n && ++missed_ > 240) { missed_ = 0; lost_ = true; } return false; } // one missed reading is no reason to search again
    // The two sets of four cameras as they are right now.
    bool cameras(Cameras (&c)[2]) { uint64_t a[8]; int n; { std::lock_guard g(mx_); n = n_cam_; memcpy(a, cam_, sizeof a); } if (n < 4) return false; bool any = false;
        for (int q = 0; q < 2; q++) { c[q] = Cameras{}; if (q * 4 + 4 > n) { c[q] = c[0]; continue; } bool ok = true; for (int i = 0; i < 4; i++) { uint8_t b[CAMERA]; int s = -1; float z; Step x; ok = ok && lists::take(b, a[q * 4 + i], CAMERA) && camera_from(b, x, s, z) && s == i; if (ok) c[q].s[i] = x; } c[q].ok = ok; any |= ok; } static std::atomic<int> no{0}; if (any) no = 0; else if (++no > 240) { no = 0; lost_ = true; } return any; }
private:
    HMODULE self_{}; uint8_t* buf_{}; std::thread thread_; std::atomic<bool> quit_{false}, lost_{false}; std::mutex mx_; uint64_t table_[4]{}, cam_[8]{}; int n_table_ = 0, n_cam_ = 0; std::atomic<int> missed_{0}; bool kept_ = false, told_ = false, told_none_ = false;
    template <class F> void pieces(F each) { for (auto& r : lists::regions(self_)) if (r.program) lists::in_ram(r, r.size, [&](uint64_t a, uint64_t n) { for (uint64_t o = 0; o < n && !quit_; o += lists::PIECE) { const size_t want = (size_t)std::min<uint64_t>(lists::PIECE + lists::PAGE, n - o); if (lists::take(buf_, a + o, want)) each(a + o, want, std::min(want, lists::PIECE)); SwitchToThread(); } }); }
    void look() {
        LARGE_INTEGER q, t0, t1; QueryPerformanceFrequency(&q); QueryPerformanceCounter(&t0); uint64_t t[4]; int nt = 0; sun_table::Table first{};
        pieces([&](uint64_t a, size_t have, size_t n) { for (size_t o = 0; o < n && o + 128 <= have && nt < 4; o += 4) { const float* f = (const float*)(buf_ + o); if (f[24] > 0 && f[24] < 180 && f[29] > 1e-3f && sun_table::fits(f)) { if (!nt) memcpy(&first, f, sizeof first); t[nt++] = a + o; } } });
        std::vector<uint64_t> c; if (nt && first.f[3] > 0) pieces([&](uint64_t a, size_t have, size_t n) { for (size_t o = 0; o < n && o + CAMERA <= have; o += 16) { const float* w = (const float*)(buf_ + o + BEFORE); if (!(w[0] >= 256 && w[0] <= 8192) || w[5] != -w[0]) continue; Step s; int i; float z; if (camera_from(buf_ + o, s, i, z) && s.axis[2][0] * first.f[12] + s.axis[2][1] * first.f[13] + s.axis[2][2] * first.f[14] > .99f) c.push_back(a + o); } });
        // Only whole sets of four, in order.
        std::vector<uint64_t> g; for (size_t i = 0; i + 4 <= c.size() && g.size() < 8;) { bool row = true; for (int k = 0; k < 4 && row; k++) { uint8_t b[CAMERA]; Step s; int n = -1; float z; row = lists::take(b, c[i + k], CAMERA) && camera_from(b, s, n, z) && n == k; } if (row) { for (int k = 0; k < 4; k++) g.push_back(c[i + k]); i += 4; } else i++; }
        QueryPerformanceCounter(&t1); { std::lock_guard k(mx_); kept_ = !nt || g.size() < 4; if (nt) { n_table_ = nt; memcpy(table_, t, sizeof(uint64_t) * nt); } if (g.size() >= 4) { n_cam_ = (int)g.size(); for (size_t i = 0; i < g.size(); i++) cam_[i] = g[i]; } } // places that were right once are only given up for better ones
        char b[200]; if (nt && g.size() >= 4) { snprintf(b, 200, "the game's sun was found in %.1f s: light table in %d places, shadow cameras in %d", double(t1.QuadPart - t0.QuadPart) / q.QuadPart, nt, (int)g.size() / 4); note(b); told_none_ = false; }
        else if (!told_none_) { told_none_ = true; snprintf(b, 200, nt ? first.f[3] > 0 ? "the game's light table was found, but not its shadow cameras: no sun or moon in the smoke" : "the game has switched the moonlight off here: none in the smoke either" : "the game's light table was not found: no sun or moon in the smoke"); note(b); }
    }
    void work() { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); int wait = 0, step = 20; while (!quit_) { Sleep(100); if (!wanted) continue; bool have; { std::lock_guard g(mx_); have = n_table_ && n_cam_ >= 4; } if (have && !lost_) { if (!kept_) { step = 20; wait = 0; } continue; } if (wait-- > 0) continue; lost_ = false; look(); wait = step; step = std::min(step * 2, 200); } }
};

// ---- the images on the graphics card. The game announces every hand-over of an image through one function of its command lists (entry 26 and 80 of the function table in Microsoft's d3d12.h).
// The call goes on untouched first; then, only for three images, a copy is added in the state just announced, and the image is put back into it.
using BarrierFn = void(STDMETHODCALLTYPE*)(ID3D12GraphicsCommandList*, UINT, const D3D12_RESOURCE_BARRIER*); using Barrier7Fn = void(STDMETHODCALLTYPE*)(ID3D12GraphicsCommandList7*, UINT32, const D3D12_BARRIER_GROUP*);
class Images {
public:
    std::function<void(const std::string&)> note = [](const std::string&) {}; std::function<void()> drawn = [] {}; // drawn: the shadow image has just been handed over, on the game's thread that records it
    std::atomic<bool> wanted{false}, broken{false}; static inline Images* me = nullptr; static inline thread_local int inside = 0;
    bool hook(ID3D12GraphicsCommandList* l) {
        if (slot26_ || broken) return !broken; me = this; slot26_ = *(void***)l + 26; barrier0_ = (BarrierFn)*slot26_; ComPtr<ID3D12GraphicsCommandList7> l7; if (SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&l7)))) { slot80_ = *(void***)l7.Get() + 80; barrier7_ = (Barrier7Fn)*slot80_; }
        if (FAILED(l->GetDevice(IID_PPV_ARGS(&dev_))) || !swap(slot26_, (void*)&on0, (void*)barrier0_)) { slot26_ = slot80_ = nullptr; broken = true; note("the game's shadow images cannot be watched: no sun or moon in the smoke"); return false; }
        if (slot80_ && !swap(slot80_, (void*)&on7, (void*)barrier7_)) slot80_ = nullptr; return true;
    }
    // If another program has hooked in after this one, the way back leads through here for good: then the mod stays in memory and only passes on.
    void unhook() { wanted = false; if (!slot26_) return; bool out = swap(slot26_, (void*)barrier0_, (void*)&on0); if (slot80_) out &= swap(slot80_, (void*)barrier7_, (void*)&on7); slot26_ = slot80_ = nullptr; if (!out) { HMODULE m; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)&on0, &m); } else Sleep(100); /* calls that are still inside get out */ }
    // Once for every picture, when DLSS starts: what the graphics card has finished by now is read.
    void next_frame() { std::lock_guard g(mx_); frame_++; for (auto* b : {&air_, &mean_}) for (auto& s : b->s) if (s.at && frame_ >= s.at + 6) { void* m = nullptr; D3D12_RANGE all{0, b->bytes}, none{0, 0}; if (SUCCEEDED(s.r->Map(0, &all, &m))) { b == &air_ ? take_air((const uint8_t*)m) : take_mean((const float*)m); s.r->Unmap(0, &none); } s.at = 0; } for (size_t i = 0; i < old_.size();) if (frame_ > old_[i].second + 60) old_.erase(old_.begin() + i); else i++; }
    // The last two hand-overs. The game hands the image over twice for most pictures, once still empty, and records on several threads at once: which one the graphics card sees last cannot be told here. The shader takes the one that fits the picture.
    int maps(ID3D12Resource* (&m)[2]) { std::lock_guard g(mx_); int n = 0; for (int i = 0; i < 2; i++) { m[i] = map_[i] && frame_ < map_at_[i] + 60 ? map_[i].Get() : nullptr; n += !!m[i]; } if (n == 1) m[0] = m[1] = m[0] ? m[0] : m[1]; return n ? last_ : -1; }
    bool mean(float& v) { std::lock_guard g(mx_); v = mean_v_; return mean_at_ && frame_ < mean_at_ + 60; }
    // What the air lets through of a light that stands at this height (sine), from the game's own table. The table is laid out in the usual way for skies like this: ground at 6360 km, end of the air at 6460 km. Tested on the ground in the recordings.
    bool air(float mu, float km, float (&o)[3]) {
        std::lock_guard g(mx_); if (table_.empty() || !(mu > 0)) return false; const double Rb = 6360, Rt = 6460, H = std::sqrt(Rt * Rt - Rb * Rb), r = Rb + std::clamp(km, .001f, 5.f), rho = std::sqrt(r * r - Rb * Rb), d = -r * mu + std::sqrt(r * r * (mu * mu - 1.) + Rt * Rt), x = (d - (Rt - r)) / (rho + H - (Rt - r)), y = rho / H, u = std::clamp(x, 0., 1.) * 255, v = std::clamp(y, 0., 1.) * 63;
        const int i = std::min(int(u), 254), j = std::min(int(v), 62); const double a = u - i, b = v - j; for (int c = 0; c < 3; c++) { auto t = [&](int q, int w) { return double(table_[q * 256 + w] >> c * 10 & 1023) / 1023; }; o[c] = float((t(j, i) * (1 - a) + t(j, i + 1) * a) * (1 - b) + (t(j + 1, i) * (1 - a) + t(j + 1, i + 1) * a) * b); } return true; }
private:
    struct Back { struct S { ComPtr<ID3D12Resource> r; uint64_t at = 0; } s[8]; size_t bytes = 0; uint64_t last = 0; } air_, mean_; std::mutex mx_; ComPtr<ID3D12Device> dev_; ComPtr<ID3D12Resource> map_[2]; int last_ = 0; uint64_t frame_ = 1, map_at_[2]{}, mean_at_ = 0; std::vector<uint32_t> table_; float mean_v_ = 0; std::vector<std::pair<ComPtr<ID3D12Resource>, uint64_t>> old_; void **slot26_ = nullptr, **slot80_ = nullptr; BarrierFn barrier0_ = nullptr; Barrier7Fn barrier7_ = nullptr;
    static bool swap(void** at, void* to, void* expected) { DWORD o; if (!VirtualProtect(at, 8, PAGE_READWRITE, &o)) return false; const bool ok = InterlockedCompareExchangePointer(at, to, expected) == expected; VirtualProtect(at, 8, o, &o); return ok; }
    void take_air(const uint8_t* p) { std::vector<uint32_t> t(256 * 64); for (int y = 0; y < 64; y++) memcpy(&t[y * 256], p + y * 1024, 1024); const uint32_t c = t[63 * 256]; if ((c & 1023) < 1000 || (c >> 10 & 1023) < 1000 || (c >> 20 & 1023) < 1000 || (t[0] >> 20 & 1023) > (t[0] & 1023)) return; /* at the end of the air, straight up: everything comes through */ if (table_.empty()) note("the game's table of the air was read"); table_.swap(t); }
    void take_mean(const float* f) { if (f[3] == 1 && f[0] > 0 && f[1] >= 0 && f[1] <= f[0] * 1.001f && f[0] <= f[2] * 1.001f && f[2] < 1e9f) { mean_v_ = f[0]; mean_at_ = frame_; } }
    static bool writes(UINT s, bool modern) { return modern ? s == D3D12_BARRIER_LAYOUT_UNORDERED_ACCESS || s == D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_UNORDERED_ACCESS || s == D3D12_BARRIER_LAYOUT_COMPUTE_QUEUE_UNORDERED_ACCESS || s == D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_WRITE : s == D3D12_RESOURCE_STATE_UNORDERED_ACCESS || s == D3D12_RESOURCE_STATE_DEPTH_WRITE; }
    static bool reads(UINT s, bool modern) {
        if (!modern) { const UINT known = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_COPY_SOURCE; return s & known && !(s & ~known); }
        return s == D3D12_BARRIER_LAYOUT_GENERIC_READ || s == D3D12_BARRIER_LAYOUT_SHADER_RESOURCE || s == D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_READ || s == D3D12_BARRIER_LAYOUT_COPY_SOURCE || s == D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_GENERIC_READ || s == D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_SHADER_RESOURCE || s == D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_COPY_SOURCE || s == D3D12_BARRIER_LAYOUT_COMPUTE_QUEUE_GENERIC_READ || s == D3D12_BARRIER_LAYOUT_COMPUTE_QUEUE_SHADER_RESOURCE || s == D3D12_BARRIER_LAYOUT_COMPUTE_QUEUE_COPY_SOURCE;
    }
    // The game's image into a state to copy from, and back.
    void turn(ID3D12GraphicsCommandList* l, ID3D12GraphicsCommandList7* l7, ID3D12Resource* r, UINT state, bool modern, bool back) {
        if (!modern) { if (state == D3D12_RESOURCE_STATE_COPY_SOURCE) return; D3D12_RESOURCE_BARRIER o{}; const auto s = (D3D12_RESOURCE_STATES)state, c = D3D12_RESOURCE_STATE_COPY_SOURCE; o.Transition = {r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, back ? c : s, back ? s : c}; barrier0_(l, 1, &o); return; }
        D3D12_TEXTURE_BARRIER t{D3D12_BARRIER_SYNC_ALL, D3D12_BARRIER_SYNC_COPY, D3D12_BARRIER_ACCESS_COMMON, D3D12_BARRIER_ACCESS_COPY_SOURCE, (D3D12_BARRIER_LAYOUT)state, D3D12_BARRIER_LAYOUT_COPY_SOURCE, r, {}, D3D12_TEXTURE_BARRIER_FLAG_NONE}; t.Subresources.IndexOrFirstMipLevel = 0xffffffff; if (back) { std::swap(t.SyncBefore, t.SyncAfter); std::swap(t.AccessBefore, t.AccessAfter); std::swap(t.LayoutBefore, t.LayoutAfter); }
        D3D12_BARRIER_GROUP g{D3D12_BARRIER_TYPE_TEXTURE, 1}; g.pTextureBarriers = &t; barrier7_(l7, 1, &g);
    }
    void saw(ID3D12GraphicsCommandList* l, ID3D12GraphicsCommandList7* l7, ID3D12Resource* r, UINT before, UINT after, bool modern) {
        const auto d = r->GetDesc(); if (d.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D || d.DepthOrArraySize != 1 || d.MipLevels != 1 || d.SampleDesc.Count != 1) return; const auto type = l->GetType();
        const bool shade = d.Width >= 1024 && d.Width <= 4096 && d.Height == d.Width * 4 && d.Flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL && type == D3D12_COMMAND_LIST_TYPE_DIRECT, uav = d.Flags & D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS && (type == D3D12_COMMAND_LIST_TYPE_DIRECT || type == D3D12_COMMAND_LIST_TYPE_COMPUTE);
        const bool sky = uav && d.Width == 256 && d.Height == 64 && d.Format == DXGI_FORMAT_R10G10B10A2_UNORM, mean = uav && d.Width == 5 && d.Height == 1 && d.Format == DXGI_FORMAT_R32G32B32A32_FLOAT; if (!shade && !sky && !mean) return;
        if (shade) {
            const DXGI_FORMAT f = d.Format == DXGI_FORMAT_R16_TYPELESS || d.Format == DXGI_FORMAT_D16_UNORM ? DXGI_FORMAT_R16_UNORM : d.Format == DXGI_FORMAT_R32_TYPELESS || d.Format == DXGI_FORMAT_D32_FLOAT ? DXGI_FORMAT_R32_FLOAT : DXGI_FORMAT_UNKNOWN; if (f == DXGI_FORMAT_UNKNOWN) return;
            { std::lock_guard g(mx_); if (map_[0]) { const auto m = map_[0]->GetDesc(); if (m.Width != d.Width || m.Format != f) for (auto& x : map_) if (x) { old_.push_back({x, frame_}); x.Reset(); } }
              last_ ^= 1; auto& map = map_[last_];
              if (!map) { D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT}; D3D12_RESOURCE_DESC n{}; n.Dimension = d.Dimension; n.Width = d.Width; n.Height = d.Height; n.DepthOrArraySize = n.MipLevels = 1; n.Format = f; n.SampleDesc.Count = 1; if (FAILED(dev_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &n, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&map)))) { broken = true; return; } if (!map_[last_ ^ 1]) { char b[120]; snprintf(b, 120, "the game's shadow image: %u x %u", (unsigned)d.Width, (unsigned)d.Height); note(b); } }
              D3D12_RESOURCE_BARRIER o{}; o.Transition = {map.Get(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST}; barrier0_(l, 1, &o); turn(l, l7, r, after, modern, false);
              D3D12_TEXTURE_COPY_LOCATION to{map.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}, from{r, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; to.SubresourceIndex = from.SubresourceIndex = 0; l->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr); turn(l, l7, r, after, modern, true); std::swap(o.Transition.StateBefore, o.Transition.StateAfter); barrier0_(l, 1, &o); map_at_[last_] = frame_; }
            drawn(); return; }
        std::lock_guard g(mx_); Back& b = sky ? air_ : mean_; if (b.last && frame_ < b.last + (sky ? 40 : 1)) return; auto& s = b.s[frame_ % 8]; if (s.at) return; D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{}; UINT64 bytes = 0; dev_->GetCopyableFootprints(&d, 0, 1, 0, &fp, nullptr, nullptr, &bytes); if (sky && fp.Footprint.RowPitch != 1024) return; b.bytes = (size_t)bytes;
        if (!s.r) { D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_READBACK}; D3D12_RESOURCE_DESC n{}; n.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; n.Width = bytes; n.Height = n.DepthOrArraySize = n.MipLevels = 1; n.SampleDesc.Count = 1; n.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR; if (FAILED(dev_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &n, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&s.r)))) return; }
        turn(l, l7, r, after, modern, false); D3D12_TEXTURE_COPY_LOCATION to{s.r.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}, from{r, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; to.PlacedFootprint = fp; from.SubresourceIndex = 0; l->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr); turn(l, l7, r, after, modern, true); s.at = b.last = frame_;
    }
    void see(ID3D12GraphicsCommandList* l, UINT n, const D3D12_RESOURCE_BARRIER* b) { for (UINT i = 0; i < n; i++) if (b[i].Type == D3D12_RESOURCE_BARRIER_TYPE_TRANSITION && b[i].Flags != D3D12_RESOURCE_BARRIER_FLAG_BEGIN_ONLY && b[i].Transition.pResource && writes(b[i].Transition.StateBefore, false) && reads(b[i].Transition.StateAfter, false)) saw(l, nullptr, b[i].Transition.pResource, b[i].Transition.StateBefore, b[i].Transition.StateAfter, false); }
    void see7(ID3D12GraphicsCommandList7* l, UINT32 n, const D3D12_BARRIER_GROUP* b) { for (UINT i = 0; i < n; i++) if (b[i].Type == D3D12_BARRIER_TYPE_TEXTURE) for (UINT k = 0; k < b[i].NumBarriers; k++) { auto& t = b[i].pTextureBarriers[k]; if (t.pResource && t.SyncAfter != D3D12_BARRIER_SYNC_SPLIT && writes(t.LayoutBefore, true) && reads(t.LayoutAfter, true)) saw(l, l, t.pResource, t.LayoutBefore, t.LayoutAfter, true); } }
    template <class F> static bool guarded(F f) { __try { f(); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
    static void failed() { me->broken = true; me->wanted = false; }
    static void STDMETHODCALLTYPE on0(ID3D12GraphicsCommandList* l, UINT n, const D3D12_RESOURCE_BARRIER* b) { me->barrier0_(l, n, b); if (me->wanted && !me->broken && !inside) { inside++; if (!guarded([&] { me->see(l, n, b); })) failed(); inside--; } }
    static void STDMETHODCALLTYPE on7(ID3D12GraphicsCommandList7* l, UINT32 n, const D3D12_BARRIER_GROUP* b) { me->barrier7_(l, n, b); if (me->wanted && !me->broken && !inside) { inside++; if (!guarded([&] { me->see7(l, n, b); })) failed(); inside--; } }
};

// Both together: everything the smoke needs for one picture.
class Source {
public:
    Reader numbers; Images images; std::function<void(const std::string&)> note = [](const std::string&) {};
    void start(HMODULE self) { numbers.note = images.note = note; images.drawn = [this] { Cameras c[2]; if (!numbers.cameras(c)) return; std::lock_guard g(mx_); if (memcmp(c, now_, sizeof c)) { memcpy(was_, now_, sizeof was_); memcpy(now_, c, sizeof now_); } have_ = true; }; numbers.start(self); }
    void want(bool w) { numbers.wanted = w; images.wanted = w; }
    void end() { images.unhook(); numbers.end(); }
    // As the game has it now. When something cannot be read for a moment, the last reading holds, so the light does not blink; after 1.5 s it is called old and fades out.
    Light read(float height_m) {
        Light o = fresh(height_m); const uint64_t t = GetTickCount64(); if (o.on) { good_ = o; good_at_ = t; return o; } if (o.why == 2) good_.on = false; /* the game itself has it off: nothing to hold */ if (!good_.on || t > good_at_ + 4000 || o.newest < 0) return o;
        Light k = good_; k.why = o.why; k.old = t > good_at_ + 2500; k.average = o.average; k.average_ok = o.average_ok; k.newest = o.newest; for (int i = 0; i < 2; i++) k.maps[i] = o.maps[i]; { std::lock_guard g(mx_); for (int i = 0; i < 2; i++) k.cams[i] = now_[i], k.cams[2 + i] = was_[i].ok ? was_[i] : now_[i]; } return k;
    }
    Light fresh(float height_m) {
        Light o; o.average_ok = images.mean(o.average); sun_table::Table t; o.newest = images.maps(o.maps); if (!numbers.table(t)) { o.why = 1; return o; } if (!(t.f[3] > 0)) { o.why = 2; return o; } { std::lock_guard g(mx_); if (!have_) { o.why = 3; return o; } for (int i = 0; i < 2; i++) o.cams[i] = now_[i], o.cams[2 + i] = was_[i].ok ? was_[i] : now_[i]; }
        const float* f = t.f; o.moon = f[12] * f[8] + f[13] * f[9] + f[14] * f[10] > f[12] * f[4] + f[13] * f[5] + f[14] * f[6]; for (int i = 0; i < 3; i++) o.to[i] = f[12 + i], o.tint[i] = f[i]; o.lux = f[29]; o.factor = f[3];
        // The color comes from the way through the air at the true height, not from where the game holds a low sun for its shadows. The tint counts as strength only: noon and moonlight on the same ground show that.
        o.height = o.moon ? f[10] : f[6]; float a[3]; if (!images.air(o.height, height_m / 1000, a)) { o.why = 5; return o; } const float p = f[29] * f[3] * (.2126f * f[0] + .7152f * f[1] + .0722f * f[2]); for (int i = 0; i < 3; i++) o.power[i] = p * a[i]; o.on = o.newest >= 0 && (o.cams[0].ok || o.cams[1].ok) && p > 0; if (!o.on) o.why = o.newest < 0 ? 4 : 3; return o;
    }
private:
    std::mutex mx_; Cameras now_[2], was_[2]; bool have_ = false; Light good_; uint64_t good_at_ = 0;
};
}
