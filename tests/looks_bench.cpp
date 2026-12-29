// A long burnout in one lit scene, played by a finished .asi in the pretend game: for comparing looks, also with the original 2.3.
//   looks_bench <plugin file> <day|night> <picture.ppm> [seconds] [scene]      settings: the file beside the plugin
// scene: burnout (standing, as ever), scuff (13.5 degrees sideways, still gripping), angle (straight on, the front wheels report a wrong angle), drift (32 degrees, rear wheels spin), after (a drift, then 1.2 s of grip), front (front wheels spin). The camera goes along.
//   looks_bench <plugin file> day <pictures.rgb> 60 drive     one drive: driving, corner, drift, donut, burnout, braking. DRIVE_FPS: uneven pictures a second, DRIVE_BAD=1: about one wrong or missing wheel reading a second. Writes 640x360 pictures, 30 a second, and <pictures.rgb>.csv
#define main other_main_
#include "fake_game.cpp"
#undef main
static int hour_ = 14; static float false_angle = 0; static int bad_now = 0; // bad_now: 1 the wheel bones give another angle, 2 none
static vise_status_t VISE_CALL inv2(void* u, uint64_t h, vise_native_ctx_v1* c)
{
    auto& n = rev[h];
    if (n.find("CLOCK_HOURS") != n.npos) { ri(c, hour_); return VISE_OK; }
    if (n.find("_GET_LIGHTS_STATE") != n.npos) { ri(c, 0); return VISE_OK; }
    if (n.find("GET_WIND_SPEED") != n.npos) { ri(c, v2(1, 0)); return VISE_OK; }
    if (bad_now == 2 && n.find("ROTATION_OF_ENTITY_BONE") != n.npos) return vise_status_t(1);
    if (bad_now == 1 && n.find("ROTATION_OF_ENTITY_BONE") != n.npos) { rv(c, V{.7f, 2.1f, std::atan2(-av.x, av.y)}); return VISE_OK; }
    if (false_angle != 0 && n.find("WORLD_ROTATION_OF_ENTITY_BONE") != n.npos && int(c->args[2]) - 10 < 2) { // a front wheel that seems to point elsewhere
        const float k = std::cos(false_angle), q = std::sin(false_angle), a = ang[std::max(0, int(c->args[2]) - 10)], f = std::cos(a), z = std::sin(a); const V dr{av.y, -av.x, 0}, x = dr * k + av * q, y{-x.y, x.x, 0}, F = y * f + V{0, 0, z}, U = V{0, 0, f} - y * z;
        rv(c, V{std::asin(std::clamp(F.z, -1.f, 1.f)), std::atan2(-x.z, U.z), std::atan2(-F.x, F.y)}); return VISE_OK;
    }
    return inv(u, h, c);
}
static uint16_t half_(float f) { uint32_t x; memcpy(&x, &f, 4); int e = int((x >> 23) & 255) - 112; uint32_t m = (x >> 13) & 1023; if (e <= 0) return 0; if (e > 30) return 31743; return uint16_t(((x >> 16) & 0x8000) | (e << 10) | m); }
static float unhalf_(uint16_t h) { int e = (h >> 10) & 31; float m = (h & 1023) / 1024.f, v = e ? std::ldexp(1 + m, e - 15) : std::ldexp(m, -14); return h & 0x8000 ? -v : v; }
struct Box_ { V at, r, f, e, paint; };
static bool box_hit(const Box_& b, V o, V d, float& t, V& n)
{
    V q = o - b.at; const V ax[3] = {b.r, b.f, {0, 0, 1}}; const float e[3] = {b.e.x, b.e.y, b.e.z}; float lo = 0, hi = 1e9f; int k = -1; float sg = 1;
    for (int i = 0; i < 3; i++) { float a = dot(q, ax[i]), s = dot(d, ax[i]); if (std::abs(s) < 1e-7f) { if (std::abs(a) > e[i]) return false; continue; } float u = (-e[i] - a) / s, v = (e[i] - a) / s; if (u > v) std::swap(u, v); if (u > lo) { lo = u; k = i; sg = s > 0 ? -1.f : 1.f; } hi = std::min(hi, v); }
    if (k < 0 || lo > hi) return false; t = lo; n = ax[k] * sg; return true;
}
int main(int ac, char** av_)
{
    setvbuf(stdout, nullptr, _IONBF, 0); SetUnhandledExceptionFilter(on_crash); if (ac < 4) return 2;
    const bool night = av_[2][0] == 'n'; const double seconds = ac > 4 ? atof(av_[4]) : 7; hour_ = night ? 23 : 14; const int W = 1280, H = 720;
    ComPtr<IDXGIFactory6> fa; CreateDXGIFactory1(IID_PPV_ARGS(&fa)); ComPtr<IDXGIAdapter1> ad; fa->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&ad)); ComPtr<ID3D12Device> dev; D3D12CreateDevice(ad.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&dev));
    ComPtr<ID3D12CommandQueue> q; D3D12_COMMAND_QUEUE_DESC qd{}; dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&q)); ComPtr<ID3D12CommandAllocator> al; dev->CreateCommandAllocator(qd.Type, IID_PPV_ARGS(&al)); ComPtr<ID3D12GraphicsCommandList> l; dev->CreateCommandList(0, qd.Type, al.Get(), nullptr, IID_PPV_ARGS(&l)); ComPtr<ID3D12Fence> fe; dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fe)); UINT64 fv = 0; HANDLE evn = CreateEvent(0, 0, 0, 0);
    auto run = [&] { l->Close(); ID3D12CommandList* ls[] = {l.Get()}; q->ExecuteCommandLists(1, ls); q->Signal(fe.Get(), ++fv); fe->SetEventOnCompletion(fv, evn); WaitForSingleObject(evn, INFINITE); al->Reset(); l->Reset(al.Get(), nullptr); };
    const auto R = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, UA = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    auto mk = [&](DXGI_FORMAT f, D3D12_RESOURCE_STATES s, D3D12_RESOURCE_FLAGS fl) { ComPtr<ID3D12Resource> r; D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT}; D3D12_RESOURCE_DESC d{}; d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = W; d.Height = H; d.DepthOrArraySize = d.MipLevels = 1; d.Format = f; d.SampleDesc.Count = 1; d.Flags = fl; dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, s, nullptr, IID_PPV_ARGS(&r)); return r; };
    auto buf = [&](D3D12_HEAP_TYPE t, UINT64 n) { ComPtr<ID3D12Resource> r; D3D12_HEAP_PROPERTIES hp{t}; D3D12_RESOURCE_DESC d{}; d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; d.Width = n; d.Height = d.DepthOrArraySize = d.MipLevels = 1; d.SampleDesc.Count = 1; d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR; dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, t == D3D12_HEAP_TYPE_UPLOAD ? D3D12_RESOURCE_STATE_GENERIC_READ : D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&r)); return r; };
    const auto F16 = DXGI_FORMAT_R16G16B16A16_FLOAT; const auto CD = D3D12_RESOURCE_STATE_COPY_DEST, CS = D3D12_RESOURCE_STATE_COPY_SOURCE;
    auto col = mk(F16, CD, {}), alb = mk(F16, CD, {}), nor = mk(F16, CD, {}), dep = mk(DXGI_FORMAT_R32_FLOAT, CD, {}), out = mk(F16, UA, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
    // ---- the scene: the car stands, its rear tires spin. A wall behind it, sun from the side, or one street lamp.
    pos = {3000, 5000, 20.55f}; av = {0, 1, 0}; const float gz = 20; campos = pos + V{-6.8f, -8.2f, 1.9f}; V f = pos + V{0, -1.6f, .75f} - campos; f = f * (1 / len(f)); V r = cross(f, V{0, 0, 1}); r = r * (1 / len(r)); const V u = cross(r, f); const float py = 1.9f, px = py * H / W, ne = .1f, fr = 9000;
    const Box_ B[] = {{pos + V{0, 0, .05f}, {1, 0, 0}, {0, 1, 0}, {.92f, 2.25f, .32f}, {.35f, .04f, .03f}}, {pos + V{0, -.25f, .55f}, {1, 0, 0}, {0, 1, 0}, {.72f, 1.1f, .26f}, {.05f, .05f, .06f}}, {pos + V{7.5f, 3, 1.2f}, {1, 0, 0}, {0, 1, 0}, {.25f, 14, 1.75f}, {.42f, .38f, .34f}},
                      {pos + V{-.8f, -1.35f, -.22f}, {1, 0, 0}, {0, 1, 0}, {.13f, .33f, .33f}, {.03f, .03f, .03f}}, {pos + V{.8f, -1.35f, -.22f}, {1, 0, 0}, {0, 1, 0}, {.13f, .33f, .33f}, {.03f, .03f, .03f}}, {pos + V{-.8f, 1.35f, -.22f}, {1, 0, 0}, {0, 1, 0}, {.13f, .33f, .33f}, {.03f, .03f, .03f}}, {pos + V{.8f, 1.35f, -.22f}, {1, 0, 0}, {0, 1, 0}, {.13f, .33f, .33f}, {.03f, .03f, .03f}}};
    V sun{-.45f, -.35f, .82f}; sun = sun * (1 / len(sun)); const V lamp = pos + V{-3.5f, 2.5f, 5.5f};
    auto shut = [&](V o, V d, float far_) { float t; V n; for (auto& b : B) if (box_hit(b, o, d, t, n) && t > 0 && t < far_) return true; return false; };
    auto light = [&](V p, V n) { if (!night) { const float s = std::max(0.f, dot(n, sun)); V e = V{.16f, .2f, .27f} * (.65f + .35f * n.z); if (s > 0 && !shut(p + n * .01f, sun, 60)) e = e + V{1, .95f, .86f} * s; return e; }
        V e{.0025f, .003f, .0045f}, d = lamp - p; const float r2 = dot(d, d), q_ = std::sqrt(r2); d = d * (1 / q_); const float c = std::max(0.f, dot(n, d)); if (c > 0 && !shut(p + n * .01f, d, q_)) e = e + V{1, .72f, .42f} * (.9f * c / r2); return e; };
    std::vector<uint16_t> pc(W * H * 4), pa_(W * H * 4), pn(W * H * 4); std::vector<float> pz(W * H);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        const V d = f + r * (((x + .5f) / W * 2 - 1) / px) + u * ((1 - (y + .5f) / H * 2) / py); float t = 1e9f; V n{0, 0, 1}, a{}, c = night ? V{.0012f, .0016f, .003f} : V{.35f, .5f, .8f};
        if (d.z < 0) { t = (gz - campos.z) / d.z; const V w = campos + d * t; float k = .13f * (.9f + .1f * std::sin(w.x * 9) * std::sin(w.y * 7)); if (std::abs(w.x - pos.x + 3) < .07f && std::fmod(std::abs(w.y), 6.f) < 3) k = .55f; a = {k, k, k}; }
        for (auto& b : B) { float t2; V n2; if (box_hit(b, campos, d, t2, n2) && t2 < t) { t = t2; n = n2; a = b.paint; } }
        const size_t i = size_t(y * W + x) * 4; if (t < 900) { const V e = light(campos + d * t, n); c = {a.x * e.x, a.y * e.y, a.z * e.z}; } else { t = 5000; a = {}; }
        const float C[4] = {c.x, c.y, c.z, 1}, A[4] = {a.x, a.y, a.z, 1}, N[4] = {n.x, n.y, n.z, .85f}; for (int k = 0; k < 4; k++) { pc[i + k] = half_(C[k]); pa_[i + k] = half_(A[k]); pn[i + k] = half_(N[k]); } pz[y * W + x] = (-ne * t + ne * fr) / (fr - ne) / t;
    }
    std::vector<ComPtr<ID3D12Resource>> hold; auto put = [&](ID3D12Resource* t, const void* s, int bytes) { const UINT pitch = (W * bytes + 255) & ~255u; auto b = buf(D3D12_HEAP_TYPE_UPLOAD, UINT64(pitch) * H); uint8_t* m; b->Map(0, nullptr, (void**)&m); for (int y = 0; y < H; y++) memcpy(m + size_t(y) * pitch, (const uint8_t*)s + size_t(y) * W * bytes, W * bytes); b->Unmap(0, nullptr); D3D12_TEXTURE_COPY_LOCATION A{t, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}, B2{b.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}; B2.PlacedFootprint.Footprint = {t->GetDesc().Format, W, H, 1, pitch}; l->CopyTextureRegion(&A, 0, 0, 0, &B2, nullptr); D3D12_RESOURCE_BARRIER x{}; x.Transition = {t, 0xffffffff, CD, R}; l->ResourceBarrier(1, &x); hold.push_back(b); };
    put(col.Get(), pc.data(), 8); put(alb.Get(), pa_.data(), 8); put(nor.Get(), pn.data(), 8); put(dep.Get(), pz.data(), 4); run();
    // ---- the plugin, connected to the pretend DLSS as in fake_game.cpp
    HMODULE ng = LoadLibraryW(L"_nvngx.dll"); if (!ng) { printf("FAILED fake dlss\n"); return 1; } auto ev = (unsigned (*)(void*, const void*, void*, void*))GetProcAddress(ng, "NVSDK_NGX_D3D12_EvaluateFeature"); void** view_ = (void**)GetProcAddress(ng, "last_color");
    const char* nm[] = {"GetCapabilityParameters", "AllocateParameters", "DestroyParameters", "CreateFeature", "EvaluateFeature", "ReleaseFeature"}; auto* e_ = (uint8_t*)ev; DWORD o_; VirtualProtect(e_, 16, PAGE_EXECUTE_READWRITE, &o_); octet0 = e_[0]; for (int i = 0; i < 6; i++) table[i + 1] = (void*)GetProcAddress(ng, (std::string("NVSDK_NGX_D3D12_") + nm[i]).c_str()); e_[0] = 0xE2;
    char full_[1024]; GetFullPathNameA(av_[1], 1024, full_, nullptr); /* a bare name would find the plugin beside this program first */ HMODULE m = LoadLibraryA(full_); if (!m) { printf("FAILED loading the plugin %lu\n", GetLastError()); return 1; } vise_host_api_v1 api{sizeof(api), 1, 1, nullptr, lg, rt, ut, cap, ru, ut, inv2, ii, resol}; vise_plugin_info_v1 inf{sizeof inf}; if (((vise_plugin_entry_fn)GetProcAddress(m, "vise_plugin_init"))(&api, &inf) != VISE_OK || !tickfn) { printf("FAILED the plugin does not start\n"); return 1; } Sleep(900); e_[0] = octet0;
    void* vt[17]{}; vt[1] = (void*)sr; vt[0] = (void*)sr; vt[8] = (void*)gr; vt[9] = (void*)gr; vt[12] = (void*)gu; Params pa{vt}; float a[16] = {r.x, u.x, f.x, 0, r.y, u.y, f.y, 0, r.z, u.z, f.z, 0, -dot(r, campos), -dot(u, campos), -dot(f, campos), 1}, b[16] = {px, 0, 0, 0, 0, py, 0, 0, 0, 0, -ne / (fr - ne), 1, 0, 0, ne * fr / (fr - ne), 0};
    pa.r = {{"Color", col.Get()}, {"Depth", dep.Get()}, {"Output", out.Get()}, {"WorldToViewMatrix", a}, {"ViewToClipMatrix", b}, {"DLSS.Input.DiffuseAlbedo", alb.Get()}, {"GBuffer.Normals", nor.Get()}}; pa.u = {{"DLSS.Render.Subrect.Dimensions.Width", W}, {"DLSS.Render.Subrect.Dimensions.Height", H}, {"DLSS.Roughness.Mode", 1}};
    auto frame = [&](double& next) { ang2 = std::fmod(ang2 - 5 / .34f / 60, 6.2831853f); /* the other car rolls too */ for (int i = 0; i < 4; i++) ang[i] = std::fmod(ang[i] - (tread[i] != 0 ? tread[i] : dot(speed_, av)) / .34f / 60, 6.2831853f); while (clock() * 1. / CLOCKS_PER_SEC < next) Sleep(1); next = std::max(next + 1 / 60., clock() * 1. / CLOCKS_PER_SEC); tickfn(nullptr, 1 / 60.); ((unsigned (*)(void*, const void*, void*, void*))table[5])(l.Get(), (void*)1, &pa, nullptr); };
    double next = 0; for (double end = clock() * 1. / CLOCKS_PER_SEC + 60; stock_replaced.size() < 6 && clock() * 1. / CLOCKS_PER_SEC < end;) { frame(next); run(); } for (int i = 0; i < 90; i++) { frame(next); run(); }
    const std::string scene = ac > 5 ? av_[5] : "burnout"; const auto motion = [&](float t) { // where the car goes and how its tires turn
        const auto go = [&](float v, float deg, float spin) { const float a = deg / 57.29578f; speed_ = av * (v * std::cos(a)) + V{1, 0, 0} * (v * std::sin(a)); burn = false; tread[0] = tread[1] = 0; tread[2] = tread[3] = spin > 0 ? spin : 0; };
        if (t < 0) go(6 + 4 * (t + 4), 0, 0); /* first a stretch straight on, so the mod learns how the wheels turn */ else if (scene == "scuff") go(16, -13.5f, 0); else if (scene == "angle") go(22, 0, 0), false_angle = .44f; else if (scene == "drift") go(14, -32, 22), false_angle = .5f; /* steered into the slide */ else if (scene == "after") { if (t < seconds - 1.2) go(14, -32, 22), false_angle = .5f; else go(14, 0, 0), false_angle = 0; } else if (scene == "front") speed_ = {}, burn = false, tread[0] = tread[1] = 18; else burn = true, tread[2] = tread[3] = 18;
        if (scene != "burnout") { const V d = speed_ * (1 / 60.f); pos = pos + d; campos = campos + d; a[12] = -dot(r, campos); a[13] = -dot(u, campos); a[14] = -dot(f, campos); } };
    if (scene == "drive") {
        const double fps = getenv("DRIVE_FPS") ? atof(getenv("DRIVE_FPS")) : 60; const bool bad = getenv("DRIVE_BAD") != nullptr; const V r0 = r, f0 = f, u0 = u, off = campos - pos; float yaw = 0, v = 8, body = 0, turns = 0, spin = 0, front = 0; double t = -5; uint32_t seed = 7; const auto rnd = [&] { seed = seed * 1664525 + 1013904223; return (seed >> 8) / 16777216.f; };
        const int w2 = W / 2, h2 = H / 2; std::vector<uint8_t> shot(size_t(w2) * h2 * 3), tone(65536); for (int i = 0; i < 65536; i++) { float x = std::max(0.f, unhalf_(uint16_t(i))) * 1.5f; x = x * (2.51f * x + .03f) / (x * (2.43f * x + .59f) + .14f); tone[i] = uint8_t(255 * std::pow(std::clamp(x, 0.f, 1.f), 1 / 2.2f) + .5f); }
        auto back = buf(D3D12_HEAP_TYPE_READBACK, UINT64(W * 8) * H); uint8_t* mp; back->Map(0, nullptr, (void**)&mp); FILE *o = fopen(av_[3], "wb"), *g = fopen((std::string(av_[3]) + ".csv").c_str(), "w"); fprintf(g, "time,part,smoke in the picture,picture has smoke\n"); int slot = 0, none = 0, n = 0, bads = 0; double due = clock() * 1. / CLOCKS_PER_SEC;
        while (t < seconds) {
            const float dt = float((fps < 40 ? .55 + .9 * rnd() : 1) / fps); t += dt; const float k = 1 - std::exp(-dt / .25f); const char* part; float V_ = 14, B_ = 0, Y_ = 0, S_ = 0, F_ = 0; bool locks = false; burn = false;
            if (t < 10) part = "driving"; else if (t < 17) part = "corner", V_ = 16, B_ = -4, Y_ = -.4f; else if (t < 27) part = "drift", B_ = 32, S_ = 22, F_ = -.5f, Y_ = .45f; else if (t < 30) part = "driving"; else if (t < 40) part = "donut", V_ = 5, B_ = 35, S_ = 16, Y_ = 1.6f, F_ = -.5f; else if (t < 43) part = "stops", V_ = 0; else if (t < 52) part = "burnout", V_ = 0, S_ = 18, burn = true; else if (t < 55) part = "driving", V_ = 20; else if (t < 57.5) part = "locked brakes", V_ = 0, locks = true; else part = "driving", V_ = 10;
            if (locks) v = std::max(0.f, v - 8 * dt); else v += std::clamp(V_ - v, -7 * dt, 8 * dt); body += (B_ - body) * k; turns += (Y_ - turns) * k; spin = S_ > 0 ? spin + (S_ - spin) * (1 - std::exp(-dt / .3f)) : 0; front += (F_ - front) * k; false_angle = std::abs(front) > .01f ? front : 0; yaw += turns * dt;
            const float c = std::cos(yaw), z = std::sin(yaw), a_ = body / 57.29578f; const auto at = [&](V x) { return V{x.x * c - x.y * z, x.x * z + x.y * c, x.z}; };
            av = at({0, 1, 0}); const V ri = at({1, 0, 0}); speed_ = av * (v * std::cos(a_)) + ri * (v * std::sin(a_)); pos = pos + speed_ * dt; campos = pos + at(off); r = at(r0); f = at(f0); const V up_ = at(u0);
            const float A[16] = {r.x, up_.x, f.x, 0, r.y, up_.y, f.y, 0, r.z, up_.z, f.z, 0, -dot(r, campos), -dot(up_, campos), -dot(f, campos), 1}; memcpy(a, A, 64);
            const float roll = v * std::cos(a_); tread[0] = tread[1] = locks ? 1e-6f : 0; tread[2] = tread[3] = locks ? 1e-6f : S_ > 0 ? std::max(spin, roll) : 0;
            for (int i = 0; i < 4; i++) ang[i] = std::fmod(ang[i] - (tread[i] != 0 ? tread[i] : roll) / .34f * dt, 6.2831853f); ang2 = std::fmod(ang2 - 5 / .34f * dt, 6.2831853f);
            bad_now = bad && t > 0 && rnd() < dt ? 1 + (rnd() < .5f) : 0; bads += bad_now > 0; due += dt; while (clock() * 1. / CLOCKS_PER_SEC < due) Sleep(1); if (clock() * 1. / CLOCKS_PER_SEC > due + .2) due = clock() * 1. / CLOCKS_PER_SEC;
            tickfn(nullptr, dt); ((unsigned (*)(void*, const void*, void*, void*))table[5])(l.Get(), (void*)1, &pa, nullptr); auto* x_ = (ID3D12Resource*)*view_; const bool with = x_ != col.Get();
            const bool wanted = t >= 0; if (wanted) { D3D12_RESOURCE_BARRIER x{}; x.Transition = {x_, 0xffffffff, R, CS}; l->ResourceBarrier(1, &x); D3D12_TEXTURE_COPY_LOCATION P{back.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}, Q{x_, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; P.PlacedFootprint.Footprint = {F16, UINT(W), UINT(H), 1, UINT(W * 8)}; l->CopyTextureRegion(&P, 0, 0, 0, &Q, nullptr); std::swap(x.Transition.StateBefore, x.Transition.StateAfter); l->ResourceBarrier(1, &x); }
            run(); if (!wanted) continue; n++; none += !with; double sum = 0; const bool save = t * 30 >= slot;
            for (int y = 0; y < h2; y++) { const uint16_t* q_ = (uint16_t*)(mp + size_t(y * 2) * W * 8); const uint16_t* c0 = &pc[size_t(y * 2) * W * 4]; uint8_t* d = &shot[size_t(y) * w2 * 3]; for (int x = 0; x < w2; x++, q_ += 8, c0 += 8, d += 3) { sum += std::abs(int(tone[q_[1]]) - int(tone[c0[1]])); d[0] = tone[q_[0]]; d[1] = tone[q_[1]]; d[2] = tone[q_[2]]; } }
            fprintf(g, "%.3f,%s,%.4f,%d\n", t, part, sum / (w2 * h2), with); while (save && slot <= t * 30 && slot < seconds * 30) fwrite(shot.data(), 1, shot.size(), o), slot++;
        }
        fclose(o); fclose(g); printf("%s: %d pictures, %d without smoke, %d bad readings, %d pictures saved\n", av_[1], n, none, bads, slot); ExitProcess(0);
    }
    const int lead = scene == "burnout" ? 0 : 240, N = int(seconds * 60) + lead; int with = 0; auto back = buf(D3D12_HEAP_TYPE_READBACK, UINT64((W * 8 + 255) & ~255u) * H); DXGI_FORMAT seen = F16;
    for (int i = 0; i < N; i++) { motion((i - lead) / 60.f); frame(next); auto* v = (ID3D12Resource*)*view_; with += v != col.Get(); if (i == N - 1) { seen = v->GetDesc().Format; D3D12_RESOURCE_BARRIER x{}; x.Transition = {v, 0xffffffff, R, CS}; l->ResourceBarrier(1, &x); D3D12_TEXTURE_COPY_LOCATION A{back.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}, B2{v, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; A.PlacedFootprint.Footprint = {seen, W, H, 1, UINT((W * 8 + 255) & ~255u)}; l->CopyTextureRegion(&A, 0, 0, 0, &B2, nullptr); std::swap(x.Transition.StateBefore, x.Transition.StateAfter); l->ResourceBarrier(1, &x); } run(); }
    if (seen != F16) { printf("FAILED picture format %d\n", int(seen)); ExitProcess(1); }
    uint8_t* mp; back->Map(0, nullptr, (void**)&mp); FILE* o = fopen(av_[3], "wb"); fprintf(o, "P6 %d %d 255\n", W, H); double changed = 0, lum = 0, was = 0; const float ex = night ? 55.f : 1.5f;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const uint16_t* s = (uint16_t*)(mp + size_t(y) * ((W * 8 + 255) & ~255u)) + x * 4; const uint16_t* c0 = &pc[size_t(y * W + x) * 4]; float v[3], w[3]; for (int k = 0; k < 3; k++) { v[k] = unhalf_(s[k]); w[k] = unhalf_(c0[k]); float t = v[k] * ex; t = t * (2.51f * t + .03f) / (t * (2.43f * t + .59f) + .14f); fputc(int(255 * std::pow(std::clamp(t, 0.f, 1.f), 1 / 2.2f) + .5f), o); }
        const double A = .2126 * v[0] + .7152 * v[1] + .0722 * v[2], C = .2126 * w[0] + .7152 * w[1] + .0722 * w[2]; if (std::abs(A - C) > .06 * C + 1e-5) { changed++; lum += A; was += C; } }
    fclose(o); printf("%s %s: smoke in %d of %d frames, covers %.1f %% of the picture, brightness there %.4f (without smoke %.4f)\n", av_[1], av_[2], with, N, 100 * changed / (W * H), lum / std::max(changed, 1.), was / std::max(changed, 1.)); ExitProcess(0);
}
