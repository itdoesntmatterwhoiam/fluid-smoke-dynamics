// Wheels of every size, from a scooter to a tractor: rolling is never wheelspin, also before the size of a wheel is known, and real burnouts still smoke.
// Compiles against 4.0 as well (without V41), so the fault can be shown before and after its repair.
#include "../src/wheels.hpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using namespace smoke;
static int bad = 0;
static void say(const char* what, bool ok) { printf("%s %s\n", ok ? "OK    " : "FAILED", what); bad += !ok; }
// How the mod gets to know the wheel in this run.
struct How { const char* name; bool record, bones, hub; float hub_off; };
static const How HOWS[] = {{"record, height known", true, false, true, 1}, {"record, height not known", true, false, false, 1}, {"record, height 15 % off", true, false, true, 1.15f},
                           {"bones only, height known", false, true, true, 1}, {"bones only, height not known", false, true, false, 1}};
// A vehicle on wheels that really roll. slip: how much faster the driven wheels turn than the road asks for (a pulling tire always slips a little).
struct Ride {
    int n = 4; float r[2]{.34f, .34f}; How how = HOWS[0]; float fps = 60, yaw = .6f, lean = 0; // r: front, rear. lean: radians, to the right
    std::vector<Wheel> w; std::vector<Slip> s; std::vector<double> an; std::vector<TireHeat> heat; std::vector<float> time; SpinSource src; unsigned rng = 1;
    float most = 0, smoke = 0, hot = 0; int frames = 0, wrong = 0;
    Ride(int n, float front, float rear, How how, float fps = 60) : n(n), how(how), fps(fps), w(n), s(n), an(n), heat(n), time(n) { r[0] = front; r[1] = rear; if (how.bones) src.good = true; }
    float rnd() { rng = rng * 1664525 + 1013904223; return float(rng >> 16) / 65536 - .5f; }
    void clear() { most = smoke = hot = 0; frames = wrong = 0; }
    // tread[i]: speed of the tread of wheel i, m/s. side: sideways speed of the contact patch.
    void step(float v, float yawRate, float side, const std::vector<float>& tread, bool burn = false)
    {
        const float dt = 1 / fps * (1 + .1f * rnd());
        yaw += yawRate * dt;
        const V f{-std::sin(yaw), std::cos(yaw), 0}, ri{f.y, -f.x, 0}, vel = f * v + ri * side;
        for (int i = 0; i < n; i++) {
            const float R = r[i / 2 > 0], full = R - .28f * R * (1 - std::cos(lean)), turn = tread[i] / full * (1 + .004f * rnd()); // a leaning tire rolls on its shoulder, where it is smaller
            an[i] -= turn * dt;
            const float c = float(std::cos(an[i])), sn = float(std::sin(an[i]));
            const V A{ri.x * std::cos(lean), ri.y * std::cos(lean), -std::sin(lean)}, U0 = cross(A, f), F = f * c + U0 * sn, U = U0 * c - f * sn;
            const V e{std::asin(std::clamp(F.z, -1.f, 1.f)), std::atan2(-A.z, U.z), std::atan2(-F.x, F.y)};
#ifdef V41
            w[i].hub = how.hub ? R * how.hub_off : 0;
            w[i].upright = std::cos(lean);
#endif
            s[i] = wheel_slip(w[i], src, how.bones ? &e : nullptr, ri, f, vel, i < 2, burn, .75f, dt, how.record ? &turn : nullptr);
            heat[i].step(s[i].speed, 1, std::abs(v), 0, 1.8f, dt);
            time[i] = s[i].amount > .02f ? std::min(1.f, time[i] + dt * (.45f + .55f * s[i].amount) / 1.8f) : std::max(0.f, time[i] - dt * .8f);
            most = std::max(most, s[i].amount); hot = std::max(hot, heat[i].smoke());
            smoke = std::max(smoke, s[i].amount * time[i] * time[i] * (3 - 2 * time[i]));
            wrong += s[i].amount > .02f;
        }
        frames += n;
    }
    // Rolls at v while speeding up by a (m/s2): the driven rear tires slip a little more the harder they pull, braking slips all of them the other way.
    void roll(float v, float a = 0, float yawRate = 0, float side = 0)
    {
        std::vector<float> t(n);
        for (int i = 0; i < n; i++) t[i] = (v + yawRate * (n == 2 ? 0 : i & 1 ? .75f : -.75f)) * (1 + (a > 0 ? (i > 1 || n == 2 ? .010f * a : 0) : .012f * a));
        step(v, yawRate, side, t);
    }
    void burnout(float v, float tread, int from) { std::vector<float> t(n, v); for (int i = from; i < n; i++) t[i] = tread * (1 + .05f * rnd()); step(v, 0, 0, t); }
    void locked(float v) { step(v, 0, 0, std::vector<float>(n, 0.f)); }
};
static const float SIZES[] = {.15f, .18f, .2f, .23f, .26f, .3f, .34f, .4f, .5f, .6f, .7f, .8f};
int main()
{
    // ---- rolling: nothing may count as sliding, not even for one frame
    struct Roll { const char* name; void (*go)(Ride&); };
    static const Roll ROLLS[] = {
        {"10 to 120 km/h, each speed as the first thing ever seen", [](Ride& a) { const Ride fresh = a; for (float kmh = 10; kmh <= 121; kmh += 10) { Ride b = fresh; for (int i = 0; i < int(b.fps * 2); i++) b.roll(kmh / 3.6f); a.wrong += b.wrong; a.frames += b.frames; a.most = std::max(a.most, b.most); a.smoke = std::max(a.smoke, b.smoke); a.hot = std::max(a.hot, b.hot); } }},
        {"hard acceleration, 0 to 120 km/h", [](Ride& a) { float v = 0; for (int i = 0; i < int(a.fps * 8); i++) { v = std::min(33.3f, v + 4.5f / a.fps); a.roll(v, 4.5f); } }},
        {"gentle braking from 120 km/h", [](Ride& a) { float v = 33.3f; for (int i = 0; i < int(a.fps * 11); i++) { v = std::max(0.f, v - 3 / a.fps); a.roll(v, -3); } }},
        {"stop and go", [](Ride& a) { for (int i = 0; i < int(a.fps * 12); i++) { const float t = i / a.fps, v = std::max(0.f, 6 * std::sin(t * 1.3f)); a.roll(v, 6 * 1.3f * std::cos(t * 1.3f)); } }},
        {"turning", [](Ride& a) { for (int i = 0; i < int(a.fps * 8); i++) { const float v = 9; a.roll(v, 0, .8f * std::sin(i / a.fps * .9f), .02f * v); } }},
        {"rolling backwards", [](Ride& a) { for (int i = 0; i < int(a.fps * 4); i++) a.roll(-std::min(5.f, i / a.fps * 2.5f)); }},
    };
    for (auto& x : ROLLS) {
        printf("-- %s\n", x.name);
        for (auto& h : HOWS) {
            int wrong = 0, frames = 0; float smoke = 0, hot = 0; std::string which; char b[80];
            for (float r : SIZES) for (float fps : {30.f, 60.f, 144.f}) {
                Ride a(4, r, r, h, fps); x.go(a); wrong += a.wrong; frames += a.frames; smoke = std::max(smoke, a.smoke); hot = std::max(hot, a.hot);
                if (a.wrong && fps == 60) { snprintf(b, sizeof b, " %.2f m (%.0f %%)", r, 100.f * a.wrong / a.frames); which += b; }
            }
            char t[400]; snprintf(t, sizeof t, "%s: %.2f %% of the time taken for sliding, smoke up to %.2f, with Tire Heat %.2f%s%s", h.name, 100.f * wrong / frames, smoke, hot, which.empty() ? "" : ", at radius", which.c_str());
            say(t, wrong == 0);
        }
    }
    puts("-- two wheels: leaning left and right through turns, up to 45 degrees");
    for (auto& h : HOWS) for (float r : {.2f, .23f, .3f, .33f}) {
        Ride a(4, r, r, h); float last = 0; // two pairs of wheels in one place, as the mod sees a bike
        for (int i = 0; i < 60 * 12; i++) {
            const float t = i / 60.f, v = 12; a.lean = .785f * std::sin(t * 1.6f);
            const float rate = 9.81f * std::tan(a.lean) / v, tip = (a.lean - last) * 60; last = a.lean; (void)tip;
            a.roll(v, 0, -rate * .8f, .04f * v * std::sin(a.lean));
        }
        char t[160]; snprintf(t, sizeof t, "%s, radius %.2f m: %.2f %% of the time taken for sliding", h.name, r, 100.f * a.wrong / a.frames); say(t, a.wrong == 0);
    }
    // ---- real sliding: found for every size, also before the size is known
    puts("-- burnout from standstill, the first thing ever seen");
    for (auto& h : HOWS) for (bool two : {false, true}) {
        float least = 9, late = 0, lo = 99, hi = 0;
        for (float r : SIZES) { Ride a(4, r, r, h); a.src.good = true; float v = 0; int first = -1; for (int i = 0; i < 90; i++) { v = std::min(two ? 15.f : 9.f, v + 40 / 60.f); a.burnout(0, v, 2); if (first < 0 && a.s[2].amount > .95f) first = i; }
            least = std::min({least, a.s[2].amount, a.s[3].amount}); late = std::max(late, first < 0 ? 99 : first / 60.f); const float q = a.s[2].speed / (two ? 15.f : 9.f); lo = std::min(lo, q); hi = std::max(hi, q); }
        char t[220]; snprintf(t, sizeof t, "%s, tread %d m/s: counts %.2f at least, after %.2f s at most; speed of the skid %.2f to %.2f of the real one", h.name, two ? 15 : 9, least, late, lo, hi); say(t, least > .95f && late < .5f);
    }
    puts("-- burnout launch: standstill to 40 km/h with the rear tires spinning at 60, the first thing ever seen");
    for (auto& h : HOWS) for (bool proven : {true, false}) {
        if (proven && !h.hub) continue;
        float share = 1, creep = 1, usual = 1;
        for (float r : SIZES) {
            Ride a(4, r, r, h); a.src.good = true;
#ifdef V41
            if (proven) a.src.right = 9;
#endif
            float v = 0; int on = 0, all = 0, on2 = 0, all2 = 0;
            for (int i = 0; i < 180; i++) { v = std::min(11.f, v + 4 / 60.f); a.burnout(v, 16.7f, 2); if (i <= 20) continue; const bool y = a.s[2].amount > .5f; all++; on += y; if (v < 2.5f) all2++, on2 += y; }
            share = std::min(share, float(on) / all); creep = std::min(creep, float(on2) / all2); if (r > .28f && r < .41f) usual = std::min(usual, float(on) / all);
        }
        char t[200]; snprintf(t, sizeof t, "%s%s: smokes %.0f %% of the way, up to 9 km/h %.0f %%, usual car wheels %.0f %% of the way", h.name, proven ? ", heights have proven right" : "", share * 100, creep * 100, usual * 100);
        say(t, creep > .97f && share > (proven ? .97f : h.hub ? .75f : 0) && usual > (proven ? .97f : h.hub ? .75f : .4f));
    }
    puts("-- wheels locked at 60 km/h, the first thing ever seen, and after rolling");
    for (auto& h : HOWS) for (bool known : {false, true}) { float least = 9; for (float r : SIZES) { Ride a(4, r, r, h); a.src.good = true; if (known) for (int i = 0; i < 120; i++) a.roll(16.7f); for (int i = 0; i < 40; i++) a.locked(16.7f); for (auto& q : a.s) least = std::min(least, q.amount); }
        char t[160]; snprintf(t, sizeof t, "%s, size %s: counts %.2f at least", h.name, known ? "known" : "not known yet", least); say(t, least > .95f); }
    puts("-- drives, then spins its rear tires at 30 km/h");
    for (auto& h : HOWS) { float least = 9, off = 0; for (float r : SIZES) { Ride a(4, r, r, h); for (int i = 0; i < 240; i++) a.roll(4 + i / 60.f * 1.5f); for (int i = 0; i < 60; i++) a.burnout(8.3f, 18, 2); least = std::min(least, a.s[2].amount); off = std::max(off, std::abs(a.s[2].speed / 9.7f - 1)); for (int i = 0; i < 2; i++) least = std::min(least, 1 - a.s[i].amount); }
        char t[180]; snprintf(t, sizeof t, "%s: rear %.2f at least, front 0; speed of the skid off by %.0f %% at most", h.name, least, off * 100); say(t, least > .95f && off < .12f); }
#ifdef V41
    puts("-- what is learned");
    for (auto& h : HOWS) { float off = 0, late = 0; for (float r : SIZES) { Ride a(4, r, r * 1.2f, h); int n = 0; for (; n < 60 * 20; n++) { a.roll(8 + 3 * std::sin(n / 60.f * .8f)); bool all = true; for (auto& q : a.w) all &= q.radius > 0; if (all) break; } late = std::max(late, n / 60.f); for (int i = 0; i < 4; i++) off = std::max(off, std::abs(a.w[i].radius / a.r[i / 2 > 0] - 1)); }
        char t[180]; snprintf(t, sizeof t, "%s: sizes known after %.1f s at most, off by %.1f %% at most", h.name, late, off * 100); say(t, late < (h.hub ? 1.5f : 6) && off < .04f); }
    puts("-- how much of the tire rubs the road, compared with a normal car");
    {
        struct T { const char* name; Make m; float r; int wheel; float wide[2], load[2]; }; // from .. to
        const Make bike{true}, bicycle{false, true}, quad{false, false, true}, truck{false, false, false, 20, 9000, 2.5f, 8.6f, 6}, bus{false, false, false, 17, 0, 2.5f, 11, 4}, van{false, false, false, 12, 2600, 2.f, 5.6f, 4}, kart{false, false, false, 23, 160, 1.2f, 1.8f, 4}, small{false, false, false, 0, 800, 1.5f, 3.3f, 4}, car{}, sports{false, false, false, 7, 1450, 2.f, 4.5f, 4}, pickup{false, false, false, 29, 2900, 2.1f, 6.1f, 4}, tractor{false, false, false, 11, 4200, 2.2f, 4, 4};
        const T all[] = {{"bicycle", bicycle, .34f, 2, {.1f, .25f}, {.02f, .1f}}, {"scooter", bike, .2f, 2, {.2f, .3f}, {.15f, .25f}}, {"scooter, size not known", bike, 0, 2, {.2f, .5f}, {.15f, .45f}}, {"motorbike, rear", bike, .32f, 2, {.4f, .5f}, {.35f, .5f}}, {"motorbike, front", bike, .3f, 0, {.3f, .42f}, {.3f, .4f}},
                         {"quad", quad, .27f, 2, {.7f, .9f}, {.3f, .5f}}, {"kart", kart, .14f, 2, {.5f, .7f}, {.25f, .4f}}, {"small old car", small, .26f, 2, {.85f, 1}, {.8f, 1}}, {"car", car, .33f, 2, {1, 1}, {1, 1}}, {"car, size not known", car, 0, 2, {1, 1}, {1, 1}}, {"sports car", sports, .36f, 2, {1, 1}, {1, 1}}, {"van", van, .35f, 2, {1, 1}, {1, 1}}, {"pickup", pickup, .41f, 2, {1, 1}, {1, 1}},
                         {"truck, front", truck, .52f, 0, {1.3f, 1.5f}, {1.9f, 2.3f}}, {"truck, twins", truck, .52f, 2, {2.6f, 3}, {3.8f, 4.6f}}, {"truck, third axle", truck, .52f, 4, {2.6f, 3}, {3.8f, 4.6f}}, {"bus, twins, weight not known", bus, .5f, 3, {2.6f, 3}, {3.8f, 4.6f}}, {"tractor, rear", tractor, .8f, 2, {1.8f, 2.3f}, {2, 2.4f}}};
        for (auto& x : all) { const Patch p = tire_patch(x.m, x.r, x.wheel); char t[200]; snprintf(t, sizeof t, "%-29s %.2f wide, %.2f long, %.2f of the smoke, wheel %.2f", x.name, p.wide, p.length, p.load, p.size); say(t, p.wide >= x.wide[0] && p.wide <= x.wide[1] && p.load >= x.load[0] && p.load <= x.load[1] && (x.wide[0] != 1 || (p.length == 1 && p.size == 1))); }
        // while a wheel is still being measured its size changes a little: the plume must not jump
        float jump = 0; for (auto& m : {bike, quad, kart, small, car, truck, tractor}) for (int w : {0, 2}) { Patch o = tire_patch(m, .1f, w); for (float r = .102f; r < .9f; r += .002f) { const Patch p = tire_patch(m, r, w); jump = std::max({jump, std::abs(p.wide - o.wide), std::abs(p.load - o.load), std::abs(p.size - o.size)}); o = p; } }
        char t[120]; snprintf(t, sizeof t, "a wheel 2 mm larger never changes the plume by more than %.3f", jump); say(t, jump < .16f);
    }
#endif
    if (bad) printf("\n%d FAILED\n", bad); else puts("\nALL GOOD");
    return bad;
}
