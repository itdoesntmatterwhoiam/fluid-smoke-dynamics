// A simulated car: checks that exactly the skidding tires are found, for any drivetrain and number of wheels.
#include "../src/wheels.hpp"
#include "../src/wheel_memory.hpp"
#include <cstdio>
#include <vector>
using namespace smoke;
struct Sim {
    int n; float radius; std::vector<double> an; std::vector<Wheel> w; std::vector<Slip> r; SpinSource src; float yaw = .6f, steer = 0; bool dead = false, degrees = false, record = false; unsigned rng = 1;
    Sim(int n, float rad = .34f) : n(n), radius(rad), an(n), w(n), r(n) {}
    float rnd() { rng = rng * 1664525 + 1013904223; return float(rng >> 16) / 65536 - .5f; }
    void run(float sec, V vloc, std::vector<float> tread, float fps = 60, bool burn = false) // vloc: x to the right, y forward
    {
        for (int f = 0; f < int(sec * fps); f++) {
            const float dt = 1 / fps * (1 + .1f * rnd());
            const V fw{-std::sin(yaw), std::cos(yaw), 0}, ri{fw.y, -fw.x, 0}, vel = ri * vloc.x + fw * vloc.y;
            for (int i = 0; i < n; i++) {
                if (!dead) an[i] -= tread[i] / radius * dt;
                const float h = yaw + (i < 2 ? steer : 0), c = float(std::cos(an[i])), s = float(std::sin(an[i]));
                const V R{std::cos(h), std::sin(h), 0}, F0{-std::sin(h), std::cos(h), 0}, U0{0, 0, 1}, F = F0 * c + U0 * s, U = U0 * c - F0 * s;
                const float k = degrees ? 57.29577951f : 1, rate = tread[i] / radius;
                const V e{std::asin(std::clamp(F.z, -1.f, 1.f)) * k, std::atan2(-R.z, U.z) * k, std::atan2(-F.x, F.y) * k};
                r[i] = wheel_slip(w[i], src, &e, ri, fw, vel, i < 2, burn, 1, dt, record ? &rate : nullptr);
            }
        }
    }
};
int bad = 0;
void check(const char* what, const Sim& s, std::vector<int> want)
{
    bool ok = true;
    for (int i = 0; i < s.n; i++) ok &= want[i] ? s.r[i].amount > .5f : s.r[i].amount < .02f;
    printf("%s %s:", ok ? "OK    " : "FAILED", what);
    for (auto& x : s.r) printf(" %.2f", x.amount);
    puts("");
    bad += !ok;
}
// What the game's record of a wheel looks like to the finder: mostly junk, some numbers that nearly fit, and somewhere the turning speed.
struct Record {
    std::vector<float> f = std::vector<float>(SpinFinder::N);
    void write(unsigned seed, int at, float turn, float v, float radius, float time)
    {
        unsigned r = seed * 7919 + 13;
        auto rnd = [&] { r = r * 1664525 + 1013904223; return float(r >> 16) / 65536; };
        for (int i = 0; i < SpinFinder::N; i++) { const float a = rnd() * 80 - 40, b = rnd(); f[i] = b < .5f ? 0 : b < .8f ? a : a * std::sin(time * a) ; }
        f[10] = v;                                    // speed of the car itself
        f[11] = std::fmod(turn * time, 6.28f);        // angle
        f[12] = turn * .5f + 9;                       // goes with it, but not in proportion
        f[13] = std::sqrt(std::abs(v)) * 9;
        f[14] = NAN;
        f[300] = v / radius;                          // looks like the turning speed until the wheel spins
        f[at] = turn;
    }
};
void finder_tests(void (*say)(const char*, bool))
{
    for (int at : {77, 701}) for (int side : {0, 1}) {
        SpinFinder fi; Record rec; float t = 0, need = 0;
        auto left_right = [&](int i) { return side && (i & 1) ? -1.f : 1.f; };
        auto drive = [&](float v, std::vector<float> tread) {
            for (int i = 0; i < 4; i++) { rec.write(i + 1, at, tread[i] / .34f * left_right(i), v, .34f * left_right(i), t);
                if (fi.wants(100 + i, v)) fi.look(100 + i, i & 1, v, rec.f.data());
                if (fi.found()) { float x[8]; for (size_t k = 0; k < fi.places.size(); k++) x[k] = rec.f[fi.places[k].field] * fi.places[k].sign[i & 1]; fi.compare(x, v); } }
            t += 1 / 60.f; };
        for (int n = 0; n < 60 * 8 && !fi.found(); n++) { const float v = std::min(20.f, n / 60.f * 4); drive(v, {v, v, v * 1.02f, v * 1.02f}); need = n / 60.f; }
        printf("      found after %.1f s of pulling away, %d matching\n", need, (int)fi.places.size());
        say("the turning speed is found in the record", fi.found());
        for (int n = 0; n < 90 && fi.found(); n++) drive(0, {0, 0, 18, 18});
        say("and told apart from the speed of the car", fi.found() && fi.places[fi.best()].field == at && fi.places[fi.best()].sign[0] == 1 && fi.places[fi.best()].sign[1] == (side ? -1 : 1));
    }
    SpinFinder none; Record rec;
    for (int n = 0; n < 60 * 60; n++) { const float v = 12 + 8 * std::sin(n / 90.f); for (int i = 0; i < 4; i++) { rec.write(i + 1, 77, 5, v, .34f, n / 60.f); rec.f[300] = 3; if (none.wants(i, v)) none.look(i, i & 1, v, rec.f.data()); } }
    say("no turning speed in the record: nothing is made up", !none.found());
    SpinFinder w; w.use({40}); bool lost = false;
    for (int n = 0; n < 4000 && !lost; n++) lost = w.check(3, 15);
    say("a place that no longer matches is dropped", lost && !w.found());
}
// A stand-in for the game in memory: the same header, the same first bytes of the three functions, vehicles and wheels as VISE's reference describes them.
void memory_tests(void (*say)(const char*, bool))
{
    { WheelMemory none; uintptr_t w[10]; say("another program: the records are left alone", !none.open() && none.wheels({1, 1}, w) == 0); }
    auto* b = (uint8_t*)VirtualAlloc(nullptr, 0x0B06D000, MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    auto page = [&](size_t at) { VirtualAlloc(b + at, 0x1000, MEM_COMMIT, PAGE_EXECUTE_READWRITE); return b + at; };
    auto* d = (IMAGE_DOS_HEADER*)page(0); d->e_magic = IMAGE_DOS_SIGNATURE; d->e_lfanew = 0x80;
    auto* n = (IMAGE_NT_HEADERS64*)(b + 0x80); n->Signature = IMAGE_NT_SIGNATURE; n->FileHeader.TimeDateStamp = 0x6AF783D4; n->OptionalHeader.SizeOfImage = 0x0B06D000;
    std::vector<uint8_t> vehicle(0x200), part(0x400); std::vector<std::vector<uint8_t>> wheels(6, std::vector<uint8_t>(0x1300)); std::vector<uint8_t*> list;
    for (auto& w : wheels) { *(uint8_t**)&w[0x1160] = vehicle.data(); list.push_back(w.data()); }
    *(uint32_t*)&vehicle[0x9C] = 0x40007; *(uint32_t*)&part[0x94] = 6; *(uint8_t***)&part[0x98] = list.data();
    memset(&part[0xC8], 0xFF, 22); const uint8_t order[] = {0, 1, 4, 5, 2, 3}; memcpy(&part[0xC8], order, 6); // stored front, middle, rear
    page(0x00D35000); page(0x00437000); uint8_t* f = b + 0x00D35050;
    const uint8_t resolve[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x76, 0x22, 0x70, 0xFF, 0x48, 0x85, 0xC0, 0x48, 0x83, 0xC4, 0x20, 0x5E, 0xC3}; memcpy(f, resolve, sizeof resolve);
    uint8_t* g = f + 10 + *(int32_t*)(resolve + 6); page(size_t(g - b) & ~size_t(0xFFF)); // where that call goes
    const uint8_t give[] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xC3}; memcpy(g, give, sizeof give); *(void**)(g + 2) = vehicle.data();
    f = page(0x0515D000) + 0x910; const uint8_t comp[] = {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x04, 0x00}; memcpy(f, comp, sizeof comp); memcpy(f + 12, give, sizeof give); *(void**)(f + 14) = part.data();
    f = page(0x0552A000) + 0xCC0;
    const uint8_t wheel[] = {0x41, 0x89, 0xD0, 0x41, 0x8D, 0x40, 0xE2, 0x83, 0xF8, 0x15, 0x77, 0x21, 0x0F, 0xB6, 0x84, 0x01, 0xC8, 0, 0, 0, 0x3C, 0xFF, 0x74, 0x15, 0x48, 0x8B, 0x89, 0x98, 0, 0, 0, 0x48, 0x8B, 0x04, 0xC1, 0xC3};
    memcpy(f, wheel, sizeof wheel); f[0x2D] = 0x31; f[0x2E] = 0xC0; f[0x2F] = 0xC3;
    WheelMemory m; uintptr_t w[10]; say("the game is found in memory", m.open());
    say("all six wheels of a truck, in the right places", m.wheels({1, 1}, w) == 6 && w[0] == (uintptr_t)list[0] && w[2] == (uintptr_t)list[4] && w[4] == (uintptr_t)list[2] && !w[6]);
    *(float*)(list[4] + 77 * 4) = 52.5f; float x = 0; say("a number is read from a wheel", m.number(w[2], 77, x) && x == 52.5f);
    *(void**)&wheels[1][0x1160] = nullptr; say("a wheel that belongs to something else is not used", m.wheels({1, 1}, w) == 5 && !w[1]);
    list[0] = (uint8_t*)0x7770000; m.new_frame(); say("a pointer to nowhere does no harm", m.wheels({1, 1}, w) == 4 && !m.number(0x7770000, 5, x));
    { // the game keeps its things in blocks of gigabytes: reading there has to be as quick as anywhere
        const size_t big = size_t(1) << 30; auto* g = (uint8_t*)VirtualAlloc(nullptr, big, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (!g) say("1 GB for the timing", false);
        else {
            for (size_t i = 0; i < big; i += 4096) g[i] = 1;
            LARGE_INTEGER f, from, to; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&from); bool ok = true;
            for (int n = 0; n < 200; n++) { m.new_frame(); for (int k = 0; k < 80; k++) ok = ok && m.number((uintptr_t)g + size_t(k) * 0x1400, 4, x); }
            QueryPerformanceCounter(&to); const double ms = double(to.QuadPart - from.QuadPart) * 1000 / f.QuadPart / 200;
            printf("  80 wheels in a block of 1 GB: %.3f ms per frame\n", ms); say("reading in a huge block is quick", ok && ms < .5); VirtualFree(g, 0, MEM_RELEASE);
        }
    }
    say("front and rear exactly alike: carried along", carried_along(12.1f, 12.1f, .35f, .35f) && carried_along(10, 9, .36f, .4f));
    say("real wheelspin, a locked brake and ABS are not", !carried_along(5, 40, .35f, .35f) && !carried_along(0, 0, .35f, .35f) && !carried_along(0, 20, .35f, .35f) && !carried_along(20.3f, 19.1f, .35f, .35f));
    b[0x0552ACC0] ^= 1; WheelMemory other; say("changed game code: the records are left alone", !other.open());
}
// A car with real tire behaviour (grip peaks at about 9 degrees, then drops), driven through turns. What the wheels do is worked out, then the mod has to judge it.
struct TurnCar {
    V vel{}; float yaw = .6f, rate = 0, steer = 0; bool record = true, bones = true; double an[4]{}; Wheel w[4]; Slip r[4]; SpinSource src; TireHeat h[4]; float time[4]{}, most[2]{}, heat = 0, angle = 0, smoke = 0, speed = 0; // smoke: with Tire Heat off
    static float grip(float a) { return std::sin(1.5f * std::atan(12 * a)); }
    void step(float drive, float rearTread, float frontTread, bool forced = false, V vl = {}) // tread < -900: rolls
    {
        const float dt = 1 / 60.f; const int sub = 8;
        for (int k = 0; k < sub && !forced; k++) {
            const float d = dt / sub; const V f{-std::sin(yaw), std::cos(yaw), 0}, ri{f.y, -f.x, 0}; const float vx = dot(vel, f), vy = dot(vel, ri), sp = std::max(1.f, std::abs(vx));
            const float af = std::atan2(vy - 1.3f * rate, sp) + steer, ar = std::atan2(vy + 1.4f * rate, sp); // rate > 0 turns left
            const float g = 9.81f, locked = rearTread > -900 ? std::hypot(vx - rearTread, vy + 1.4f * rate) : 0;
            const float Ff = -grip(af) * .97f * g * .52f, Fr = locked > 1.5f ? -.75f * g * .48f * (vy + 1.4f * rate) / locked : -grip(ar) * g * .48f, Bx = locked > 1.5f ? -.75f * g * .48f * (vx - rearTread) / locked : 0;
            vel = vel + (ri * (Ff * std::cos(steer) + Fr) + f * (Bx + drive * (len(vel) < speed ? 6.f : 0.f))) * d;
            rate += (-Ff * 1.3f + Fr * 1.4f) / 1.7f * d; yaw += rate * d;
        }
        const V f{-std::sin(yaw), std::cos(yaw), 0}, ri{f.y, -f.x, 0}; if (forced) vel = ri * vl.x + f * vl.y;
        for (int i = 0; i < 4; i++) {
            const V at = ri * (i & 1 ? .78f : -.78f) + f * (i < 2 ? 1.3f : -1.4f), v = vel + cross(V{0, 0, rate}, at); const float hd = yaw + (i < 2 ? steer : 0); const V F0{-std::sin(hd), std::cos(hd), 0}, R{std::cos(hd), std::sin(hd), 0}, U0{0, 0, 1};
            const float want = i < 2 ? frontTread : rearTread, tread = want > -900 ? want : dot(v, F0) * 1.02f, rt = tread / .34f; an[i] -= rt * dt;
            const float c = float(std::cos(an[i])), s = float(std::sin(an[i])); const V F = F0 * c + U0 * s, U = U0 * c - F0 * s; const V e{std::asin(std::clamp(F.z, -1.f, 1.f)), std::atan2(-R.z, U.z), std::atan2(-F.x, F.y)};
            r[i] = wheel_slip(w[i], src, bones ? &e : nullptr, ri, f, v, i < 2, false, .75f, dt, record ? &rt : nullptr);
            h[i].step(r[i].speed, 1, len(vel), 0, 1.8f, dt); time[i] = r[i].amount > .02f ? std::min(1.f, time[i] + dt * (.45f + .55f * r[i].amount)) : std::max(0.f, time[i] - dt * .8f);
            most[i / 2] = std::max(most[i / 2], r[i].amount); heat = std::max(heat, h[i].smoke()); smoke = std::max(smoke, r[i].amount * time[i] * time[i] * (3 - 2 * time[i])); if (i > 1) angle = std::max(angle, std::abs(std::atan2(dot(v, ri), std::abs(dot(v, f)))) * 57.3f);
        }
    }
    void roll(float v) { speed = v; vel = V{-std::sin(yaw), std::cos(yaw), 0} * v; for (int i = 0; i < 180; i++) step(1, -999, -999); clear(); }
    void clear() { most[0] = most[1] = heat = angle = smoke = 0; }
};
void turn_tests(void (*say)(const char*, bool))
{
    auto line = [](const char* n, const TurnCar& c) { printf("      %-46s rear slip angle up to %4.1f deg, front %.2f, rear %.2f, smoke %.2f, with Tire Heat %.2f, sliding %.1f m/s\n", n, c.angle, c.most[0], c.most[1], c.smoke, c.heat, c.r[2].speed); };
    for (float kmh : {50.f, 70.f, 90.f}) for (int how = 0; how < 3; how++) for (bool thrown : {false, true}) {
        TurnCar c; c.record = how != 2; c.bones = how == 0; const float v = kmh / 3.6f; c.roll(v); const float to = 2.7f * 9.4f / (v * v) + .035f;
        for (int i = 0; i < 60 * 5; i++) { const float t = i / 60.f; c.steer = t < 2.5f || !thrown ? std::min(1.f, t / .35f) * to : std::max(-1.f, 1 - (t - 2.5f) / .35f) * to; c.step(1, -999, -999); } // hard left; thrown: then straight to hard right
        char n[90]; snprintf(n, sizeof n, "%.0f km/h%s, %s", kmh, thrown ? " left-right" : "", how == 0 ? "all measured" : how == 1 ? "steering unknown" : "nothing measured"); line(n, c); snprintf(n, sizeof n, thrown ? "thrown left-right at %.0f km/h: smoke only if the tires really slide" : "a sharp turn at %.0f km/h makes no smoke", kmh);
        say(n, c.angle > 5 && ((c.most[0] < .02f && c.most[1] < .02f) || (thrown && c.angle > 12)));
    }
    { TurnCar c; c.roll(20); c.steer = .12f; for (int i = 0; i < 20; i++) c.step(1, -999, -999); for (int i = 0; i < 90; i++) c.step(0, 0, -999); line("handbrake spin-out", c); say("a spin-out smokes", c.angle > 40 && c.most[1] > .95f && c.smoke > .8f); }
    { TurnCar c; c.roll(20); for (int i = 0; i < 70; i++) c.step(0, 0, 0, true, {0, 20 - i * .12f, 0}); line("locked wheels", c); say("locked wheels smoke", c.most[0] > .95f && c.most[1] > .95f); }
    { TurnCar c; c.roll(12); for (int i = 0; i < 120; i++) c.step(0, 18, 0, true, {}); line("burnout", c); say("a burnout smokes", c.most[1] > .95f && c.most[0] < .02f && c.heat > .9f); }
    for (float deg : {20.f, 25.f, 37.f, 55.f}) for (float over : {0.f, 5.f}) for (float v : {9.f, 15.f, 22.f}) {
        TurnCar c; c.roll(12); const float a = deg / 57.3f; c.steer = -a; c.rate = v > 20 ? .4f : .6f; c.yaw += 0; for (int i = 0; i < 90; i++) { c.yaw += c.rate / 60; c.step(0, v * std::cos(a) + over, -999, true, {v * std::sin(a), v * std::cos(a), 0}); }
        char n[90]; snprintf(n, sizeof n, "drift %.0f deg, %.0f m/s, wheelspin %.0f", deg, v, over); line(n, c); snprintf(n, sizeof n, "a drift at %.0f degrees smokes", deg); say(n, c.r[2].amount > .85f && c.r[2].speed > .8f * v * std::sin(a)); }
}
int main()
{
    for (float fps : {30.f, 60.f, 144.f}) {
        printf("%.0f frames per second\n", fps);
        auto roll = [&](Sim& s, float v = 12) { s.run(3, {0, v, 0}, std::vector<float>(s.n, v), fps); };
        { Sim s(4); roll(s); check("rolling", s, {0, 0, 0, 0}); for (int v = 13; v <= 50; v++) s.run(.2f, {0, float(v), 0}, std::vector<float>(4, float(v)), fps); check("rolling at 180 km/h", s, {0, 0, 0, 0}); }
        { Sim s(4); roll(s); s.run(2, {}, {0, 0, 18, 18}, fps, true); check("burnout, rear drive", s, {0, 0, 1, 1}); }
        { Sim s(4); roll(s); s.run(2, {}, {18, 18, 0, 0}, fps, true); check("burnout, front drive", s, {1, 1, 0, 0}); }
        { Sim s(4); roll(s); s.run(2, {0, 3, 0}, {16, 16, 16, 16}, fps); check("launch, all wheel drive", s, {1, 1, 1, 1}); }
        { Sim s(4); roll(s); s.run(2, {}, {0, 0, 18, 0}, fps, true); check("one wheel spins (open differential)", s, {0, 0, 1, 0}); }
        { Sim s(4); roll(s); s.run(1, {0, 15, 0}, {0, 0, 0, 0}, fps); check("all brakes locked", s, {1, 1, 1, 1}); }
        { Sim s(4); roll(s); s.run(1, {0, 15, 0}, {15, 15, 0, 0}, fps); check("handbrake", s, {0, 0, 1, 1}); }
        { Sim s(4); roll(s); s.steer = -std::atan2(6.f, 10.f); const float f = std::sqrt(136.f); s.run(1, {6, 10, 0}, {f, f, 18, 18}, fps); check("drift, steering into it", s, {0, 0, 1, 1}); }
        { Sim s(4); roll(s); s.run(2, {}, {18, 18, 0, 0}, fps); s.run(3, {0, 12, 0}, {12, 12, 12, 12}, fps); check("rolling again after a burnout", s, {0, 0, 0, 0}); }
        { Sim s(6, .52f); roll(s); check("truck rolling", s, {0, 0, 0, 0, 0, 0}); s.run(2, {}, {0, 0, 15, 15, 15, 15}, fps, true); check("truck, two driven axles", s, {0, 0, 1, 1, 1, 1}); }
        { Sim s(4); roll(s); s.run(2, {}, {-9, -9, 0, 0}, fps, true); check("front drive, reverse burnout", s, {1, 1, 0, 0}); if (s.r[0].way != -1) { puts("FAILED direction"); bad++; } }
    }
    { Sim s(4); s.run(1, {0, 6, 0}, {6, 6, 12, 12}); s.run(6, {0, 12, 0}, {12, 12, 12, 12}); check("first seen while it was spinning", s, {0, 0, 0, 0}); s.run(2, {}, {0, 0, 18, 18}); check("then a burnout", s, {0, 0, 1, 1}); }
    for (bool deg : {false, true}) { Sim s(4); s.degrees = deg; s.run(3, {0, 12, 0}, std::vector<float>(4, 12.f)); printf("%s angles in %s are understood (way %d)\n", s.src.good ? "OK    " : "FAILED", deg ? "degrees" : "radians", s.src.which); bad += !s.src.good; }
    for (bool burn : {false, true}) { // the game's own record alone, bones that do not turn
        auto sim = [&](std::vector<float> tread, V v, const char* what, std::vector<int> want) { Sim s(4); s.dead = s.record = true; s.run(3, {0, 12, 0}, std::vector<float>(4, 12.f)); s.run(2, v, tread, 60, burn); check(what, s, want); };
        sim({18, 18, 0, 0}, {}, "record: front drive burnout", {1, 1, 0, 0}); sim({0, 0, 18, 18}, {}, "record: rear drive burnout", {0, 0, 1, 1}); sim({18, 18, 18, 18}, {0, 2, 0}, "record: all wheel drive", {1, 1, 1, 1});
        sim({12, 12, 12, 12}, {0, 12, 0}, "record: rolling, even if the game still says burnout", {0, 0, 0, 0}); sim({14, 14, 0, 0}, {0, 14, 0}, "record: handbrake", {0, 0, 1, 1});
    }
    { Sim s(4); s.record = s.dead = true; s.run(1, {}, {18, 18, 0, 0}, 60, true); check("record: burnout as the very first thing", s, {1, 1, 0, 0}); }
    { Sim s(4); s.dead = true; s.run(4, {0, 12, 0}, {12, 12, 12, 12}); printf("%s wheels that do not turn are not trusted\n", s.src.good ? "FAILED" : "OK    "); bad += s.src.good; s.run(1, {}, {0, 0, 0, 0}, 60, true); check("then burnouts use the rear tires", s, {0, 0, 1, 1}); }
    {
        auto run = [](float wet, float ground, float speed, float skid, float sec) { for (int i = 0; i < int(sec * 60); i++) wet = tire_wet(wet, ground, speed, skid, 1 / 60.f); return wet; };
        auto say = [](const char* what, bool ok) { printf("%s %s\n", ok ? "OK    " : "FAILED", what); bad += !ok; };
        finder_tests(say); memory_tests(say); turn_tests(say);
        auto heat = [](TireHeat& h, float slip, float speed, float sec, float hold = 1, float wet = 0) { for (int i = 0; i < int(sec * 60); i++) h.step(slip, hold, speed, wet, 1.8f, 1 / 60.f); return h.smoke(); };
        { TireHeat a; say("half a second of wheelspin does not smoke yet", heat(a, 15, 0, .5f) == 0); say("a normal burnout smokes fully within two seconds or so", heat(a, 15, 0, 1.6f) > .9f);
          say("rolling away it is cool within seconds", heat(a, 0, 12, 4) == 0); TireHeat c; heat(c, 15, 0, .5f); heat(a, 15, 0, .5f); say("tires that were hot heat up sooner", a.skin > c.skin); }
        { TireHeat a; say("a gentle slide never smokes", heat(a, 2, 10, 20) == 0); TireHeat b2; say("spinning on loose ground gives no tire smoke for a long time", heat(b2, 12, 5, 4, .3f) == 0); TireHeat w; say("wet tires stay cold", heat(w, 15, 0, 5, .2f, 1) == 0); }
        { TireHeat a, c; heat(a, 25, 0, .8f); heat(c, 10, 0, .8f); say("harder spin heats faster", a.skin > c.skin * 1.4f); } // up to 3.9 twice as fast: light skids never smoked
        {
            auto play = [](float speed, bool burn, float fps, auto turn) { Wheel w; int yes = 0; const int n = int(fps * 4); for (int i = 0; i < n; i++) { w.turn = turn(i / fps, i); if (wheel_believed(w, speed, burn, 1 / fps) && std::abs(w.turn) > 1) yes++; } return float(yes) / n; };
            unsigned r = 5; auto rnd = [&] { r = r * 1664525 + 1013904223; return float(r >> 16) / 65536; };
            for (float fps : {30.f, 60.f, 144.f, 600.f}) { // 600: also slow motion, a tenth of the speed at 60
                say("stuck at 20 rad/s, standing: not believed", play(0, false, fps, [](float, int) { return 20.f; }) < .01f);
                say("stuck at 50 rad/s, driving: not believed for long", play(12, false, fps, [](float, int) { return 50.f; }) < .1f);
                say("jumping about, standing: not believed", play(0, false, fps, [&](float, int) { return rnd() * 80 - 40; }) < .01f);
                float held = 0; say("jumping now and then, standing: not believed", play(0, false, fps, [&](float, int i) { if (i % 20 == 0) held = rnd() * 80 - 40; return held; }) < .01f);
                say("a standing start is believed after a tenth of a second", play(0, false, fps, [&](float t, int) { return std::min(50.f, t * 75) + .1f * rnd(); }) > .92f);
                say("a burnout is believed at once, also when a limiter holds it", play(0, true, fps, [&](float t, int) { return std::min(50.f, 1.5f + t * 90); }) > .98f);
                say("a hard drift is always believed", play(15, false, fps, [&](float t, int) { return 45 + 20 * std::sin(t * 5) + .1f * rnd(); }) > .98f);
            }
        }
        say("wet road wets the tire", run(0, 1, 10, 0, 3) > .95f);
        say("spinning on a wet road does not dry it", run(1, 1, 0, 20, 10) == 1);
        say("standing under a bridge it stays wet, however long", run(1, 0, 0, 0, 600) == 1);
        say("spinning under a bridge dries it in a few seconds", run(1, 0, 0, 20, .5f) > .5f && run(1, 0, 0, 20, 2) == 0);
        say("harder spin dries faster", run(1, 0, 0, 25, .8f) < run(1, 0, 0, 8, .8f));
    }
    if (bad) printf("\n%d FAILED\n", bad); else puts("\nALL GOOD");
    return bad;
}
