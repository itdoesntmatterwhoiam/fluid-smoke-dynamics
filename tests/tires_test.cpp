// The whole way from the wheels of a simulated car to the smoke of each tire: wheel spin, steering angle, weight, heat, smoke. Without the game and without a graphics card.
// With OLD_WHEELS set to the wheels.hpp of an older version it does the same with that one and prints both.
#ifdef OLD_WHEELS
#define smoke smoke_old
#include OLD_WHEELS
#undef smoke
#endif
#include "../src/wheels.hpp"
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
using std::function; using smoke::V;
constexpr float G = 9.81f, DEG = 57.29578f;
enum Fault { NONE, LATE, OLD_PICTURE, WRONG, JUMPS };
struct Drive { // what the car does, by time. body: angle between where it goes and where it points, rad, above 0: it goes to the right of its nose. tread: how fast each tread turns, m/s, below 0: as the road
    std::string name; float time = 8; function<float(float)> speed, body = [](float) { return 0.f; }, turn = [](float) { return 0.f; }, steer = [](float) { return 0.f; };
    function<float(int, float, float)> tread = [](int, float, float rolls) { return rolls; }; float camber = 0; Fault fault = NONE; bool burn = false; float radius = .34f; };
struct Out { float sum[4]{}, peak[4]{}, after = 0, laid = 0, later = 0; float axle(int a) const { return sum[a * 2] + sum[a * 2 + 1]; } float most() const { return std::max(std::max(peak[0], peak[1]), std::max(peak[2], peak[3])); } };
static V bone(float heading, double turned, float camber) // angles of a wheel as the game gives them
{
    const float c = float(std::cos(turned)), s = float(std::sin(turned)); const V R{std::cos(heading), std::sin(heading), 0}, F0{-std::sin(heading), std::cos(heading), 0}, up{0, 0, 1};
    const V R1 = R * std::cos(camber) + up * std::sin(camber), U1 = up * std::cos(camber) - R * std::sin(camber), F = F0 * c + U1 * s, U = U1 * c - F0 * s;
    return {std::asin(std::clamp(F.z, -1.f, 1.f)), std::atan2(-R1.z, U.z), std::atan2(-F.x, F.y)};
}
static const float X[4] = {-.78f, .78f, -.78f, .78f}, Y[4] = {1.35f, 1.35f, -1.35f, -1.35f};
#ifdef OLD_WHEELS
struct OldTire { smoke_old::TireHeat h; float time = 0, out = 0; // as in rendu.hpp of 4.1.4, line 146 on, dry asphalt
    void step(float g, float spin, float scuff, float rub, float speed, float dt) {
        dt = std::min(dt, .05f); if (scuff > g) g = scuff, spin = std::max(spin, rub);
        h.step(g > .02f ? spin * g : 0, 1, speed, 0, 1.8f, dt); const float q = h.smoke_old(), to = g > .02f ? g * std::pow(q, 1.25f) * smoke_old::TireHeat::amount(spin) : 0;
        out += (to - out) * (1 - std::exp(-dt / (to > out ? .55f : .33f))); if (out < .004f && to <= 0) out = 0; if (to <= 0) out = std::max(0.f, out - dt * .12f); } };
#endif
// quiet: from this moment on every tire grips again; Out::after is how long smoke still comes, s
static Out run(const Drive& d, float fps, float slow, bool old, float quiet = 1e9f, bool far_ = false)
{
    using namespace smoke; SpinSource src; src.good = true; src.which = 2; Wheel w[4]; Rubber rb[4]; Steering aim; Weight weight; const V at[4] = {{X[0], Y[0], 0}, {X[1], Y[1], 0}, {X[2], Y[2], 0}, {X[3], Y[3], 0}}; const bool there[4] = {true, true, true, true};
#ifdef OLD_WHEELS
    smoke_old::SpinSource os; os.good = true; os.which = 2; smoke_old::Wheel ow[4]; OldTire ot[4]; for (auto& x : ow) x.radius = d.radius, x.from = 1;
#endif
    weight.place(at, there, 4, 1.35f); for (auto& x : w) x.radius = d.radius, x.from = 1; Out o; float yaw = .4f; double an[4]{}; V was[4], seen[4]; int n = 0;
    const float dt = slow / fps; for (double t = 0; t < d.time; t += dt, n++) {
        const float T = float(t), v = d.speed(T), b = d.body(T), tr = d.turn(T); yaw += tr * dt; const V fw{-std::sin(yaw), std::cos(yaw), 0}, ri{fw.y, -fw.x, 0}, vel = fw * (v * std::cos(b)) + ri * (v * std::sin(b));
        weight.step(vel, dt); float rate[4]; V rot[4], vw[4];
        for (int i = 0; i < 4; i++) {
            const float st = i < 2 ? d.steer(T) : 0; vw[i] = vel + cross(V{0, 0, tr}, ri * X[i] + fw * Y[i]); const V x = ri * std::cos(st) + fw * std::sin(st), f{-x.y, x.x, 0}; const float rolls = dot(vw[i], f), tread = d.tread(i, T, rolls);
            rate[i] = tread / d.radius; an[i] -= rate[i] * dt; V now = bone(yaw + st, an[i], i & 1 ? d.camber : -d.camber);
            if (d.fault == WRONG && i < 2) now = bone(yaw + st + .44f, an[i], 0); if (d.fault == JUMPS && i < 2) now = bone(yaw + st + ((n / 3) % 2 ? .6f : -.6f), an[i], 0);
            if (d.fault == LATE) { const V k = n ? was[i] : now; was[i] = now; now = k; } if (d.fault == OLD_PICTURE) { if (T < 1.f || !n) seen[i] = now; now = seen[i]; } rot[i] = now;
        }
        float smoke_[4];
        if (!old) {
            for (int i = 0; i < 2; i++) w[i].aimed = true;
            if (!far_) aim.look(&rot[0], &rot[1], &rot[2 + (n & 1)], 1, ri, tr, std::max(std::abs(w[0].turn), std::abs(w[1].turn)), dt); for (int i = 0; i < 2; i++) w[i].steer = aim.angle[i], w[i].trust = aim.believed(len(weight.a));
            for (int i = 0; i < 4; i++) { const Slip q = wheel_slip(w[i], src, nullptr, ri, fw, vw[i], i < 2, d.burn, 1, dt, &rate[i]); Rubber::In x; x.slides = q.amount; x.speed = q.speed; x.scuffs = q.scuff; x.rub = q.rub; x.load = weight.on(at[i], ri, fw, false); x.road = v; o.laid += rb[i].step(x, dt) * dt; smoke_[i] = rb[i].out; }
        }
#ifdef OLD_WHEELS
        else for (int i = 0; i < 4; i++) { const auto u = [](V a) { return smoke_old::V{a.x, a.y, a.z}; }; const smoke_old::V e = u(rot[i]); const auto q = smoke_old::wheel_slip(ow[i], os, i < 2 && v > 2.5f ? &e : nullptr, u(ri), u(fw), u(vw[i]), i < 2, d.burn, 1, dt, &rate[i]); ot[i].step(q.amount, q.speed, q.scuff, q.rub, v, dt); smoke_[i] = ot[i].out; }
#endif
        for (int i = 0; i < 4; i++) { o.sum[i] += smoke_[i] * dt; o.peak[i] = std::max(o.peak[i], smoke_[i]); if (T > 5.5f) o.later = std::max(o.later, smoke_[i]); if (T > quiet && smoke_[i] > .01f) o.after = T - quiet; }
    }
    return o;
}
static int bad = 0;
static void must(bool ok, const char* what) { if (!ok) { bad++; printf("   FAILED: %s\n", what); } }
int main()
{
    const auto k = [](float x) { return [x](float) { return x; }; }; const auto during = [](float a, float from, float to, float ease) { return [=](float t) { return a * smoke::eased(from, from + ease, t) * (1 - smoke::eased(to, to + ease, t)); }; };
    const auto wheels = [](std::vector<int> which, float extra) { return [=](int i, float t, float r) { for (int x : which) if (x == i) return r + extra * smoke::eased(0, .5f, t); return r; }; };
    std::vector<Drive> all; const auto add = [&](Drive d) { all.push_back(d); return int(all.size()) - 1; };
    Drive d; d.speed = k(22); d.name = "straight, 80 km/h"; const int straight = add(d);
    d.name = "straight, angle 25 deg wrong"; d.fault = WRONG; add(d); d.name = "straight, angle jumps"; d.fault = JUMPS; add(d); d.name = "straight, angle a frame late"; d.fault = LATE; add(d); d.name = "straight, 10 deg camber"; d.fault = NONE; d.camber = .17f; const int cam = add(d); d.camber = 0;
    d.name = "around a corner, angle of an old picture"; d.fault = OLD_PICTURE; d.speed = k(14); d.turn = during(.5f, 1, 4, .4f); d.steer = during(.12f, 1, 4, .4f); d.time = 12; const int corner_old = add(d);
    // a car that turns at yaw rate w has its rear axle go outward: side slip of the body from the geometry plus a few degrees of tire slip
    d = {}; d.name = "fast corner, .9 g"; d.speed = k(25); d.turn = during(-.35f, 1, 6, .5f); d.body = [&, f = during(-.045f, 1, 6, .5f)](float t) { return f(t); }; d.steer = during(-.06f, 1, 6, .5f); const int fast = add(d);
    d.name = "corner at the limit, scuffs at 13 deg"; d.body = during(-.215f, 1, 6, .5f); d.steer = during(.02f, 1, 6, .5f); d.speed = k(18); const int limit = add(d);
    d = {}; d.name = "hot tires, slight corner drift 15 deg, then grip"; d.speed = k(16); d.time = 14; { const auto a = during(-.5f, .5f, 4, .4f), b = during(-.23f, 5.6f, 8, .3f), c = during(-.45f, .5f, 4, .4f), e = during(-.4f, 5.6f, 8, .3f); d.body = [=](float t) { return a(t) + b(t); }; d.turn = [=](float t) { return c(t) + e(t); }; d.steer = [=](float t) { return -.85f * (a(t) + b(t)); }; } const int slight = add(d);
    d = {}; d.name = "long drift 35 deg, countersteer"; d.speed = k(16); d.time = 10; d.body = during(-.62f, 1, 9.5f, .6f); d.turn = during(-.5f, 1, 9.5f, .6f); d.steer = during(.52f, 1, 9.5f, .6f); d.tread = [](int i, float t, float r) { return i > 1 ? r + 8 * smoke::eased(1, 1.6f, t) : r; }; const int drift = add(d);
    d = {}; d.name = "understeer, front 30 deg over"; d.speed = [](float t) { return 20 - 1.2f * t; }; d.time = 7; d.steer = during(.55f, 1, 6, .4f); d.turn = during(.15f, 1, 6, .4f); const int under = add(d);
    d = {}; d.name = "front lockup from 110 km/h"; d.speed = [](float t) { return std::max(0.f, 30 - 8.5f * std::max(0.f, t - .5f)); }; d.time = 5; d.tread = [](int i, float t, float r) { return i < 2 && t > .5f ? 0 : r; }; const int lock = add(d);
    d = {}; d.name = "burnout, front drive"; d.speed = k(0); d.burn = true; d.tread = wheels({0, 1}, 15); const int fwd = add(d); d.name = "burnout, rear drive"; d.tread = wheels({2, 3}, 15); const int rwd = add(d); d.name = "burnout, all wheels"; d.tread = wheels({0, 1, 2, 3}, 15); const int awd = add(d);
    d = {}; d.name = "burnout 4 s, then grip"; d.time = 7; d.speed = k(0); d.tread = [](int i, float t, float r) { return i > 1 && t < 4 ? 15 * smoke::eased(0, .5f, t) : r; }; const int stop = add(d);
    d = {}; d.name = "donut, 1.8 rad/s"; d.speed = k(5); d.turn = k(1.8f); d.body = k(.5f); d.steer = k(-.4f); d.tread = wheels({2, 3}, 14); const int donut = add(d);
    std::vector<Out> r; puts("smoke of each tire, summed over the drive (left, right): front | rear; most at once; how long after gripping again");
    for (size_t i = 0; i < all.size(); i++) {
        const float q = int(i) == slight ? 8.3f : int(i) == stop ? 4 : int(i) == drift ? 1e9f : 1e9f; const Out n = run(all[i], 60, 1, false, q); r.push_back(n);
        const auto show = [&](const char* w, const Out& o) { printf("  %-4s %5.2f %5.2f | %5.2f %5.2f  most %.2f%s", w, o.sum[0], o.sum[1], o.sum[2], o.sum[3], o.most(), q < 1e8f ? "" : "\n"); if (q < 1e8f) printf("  most after 5.5 s: %.2f, ends after %.2f s\n", o.later, o.after); };
        printf("%s\n", all[i].name.c_str());
#ifdef OLD_WHEELS
        show("old", run(all[i], 60, 1, true, q));
#endif
        show("new", n);
    }
    puts("checks"); for (int i = straight; i <= corner_old; i++) must(r[i].most() < .001f, all[i].name.c_str()); must(r[cam].most() < .001f, "camber"); must(r[fast].most() < .001f, "a fast corner smokes"); must(r[limit].most() < .05f, "scuffing gives more than a wisp");
    must(r[slight].later < .06f, "slight drift: more than a wisp"); must(r[slight].after < .5f, "slight drift: smoke goes on"); must(r[stop].after < .55f, "smoke goes on after a burnout"); must(r[drift].axle(1) > 4 * r[drift].axle(0), "drift: front too strong"); must(r[drift].axle(1) > 5, "drift: rear too weak");
    must(r[under].axle(0) > .8f && r[under].axle(1) < .05f, "understeer"); must(r[lock].axle(0) > .8f && r[lock].axle(1) < .05f, "front lockup"); must(r[fwd].axle(0) > 6 && r[fwd].axle(1) < .01f, "front drive"); must(r[rwd].axle(1) > 6 && r[rwd].axle(0) < .01f, "rear drive"); must(r[awd].axle(0) > 6 && r[awd].axle(1) > 6, "all wheels");
    puts("the same at other frame rates and in slow motion: smoke of front and rear axle"); struct R { float fps, slow; };
    for (size_t i = 0; i < all.size(); i++) { const bool none = r[i].most() < .001f; std::string l; char b[60];
        for (R x : {R{15, 1}, R{20, 1}, R{30, 1}, R{120, 1}, R{60, .2f}}) { const Out o = run(all[i], x.fps, x.slow, false); snprintf(b, 60, "  %5.2f/%5.2f", o.axle(0), o.axle(1)); l += b; for (int a = 0; a < 2; a++) must(none ? o.most() < .001f : std::abs(o.axle(a) - r[i].axle(a)) < .12f * std::max(r[i].axle(a), 1.f), (all[i].name + (x.slow < 1 ? ", slow motion" : ", at " + std::to_string(int(x.fps)))).c_str()); }
        if (!none) printf("  %-48s 60: %5.2f/%5.2f  15,20,30,120,slow:%s\n", all[i].name.c_str(), r[i].axle(0), r[i].axle(1), l.c_str()); }
    // Far cars are not asked where their front wheels point. Everything but a dragged front wheel stays the same.
    for (int i : {straight, fast, drift, lock, fwd, rwd, awd, donut}) { const Out f = run(all[i], 20, 1, false, 1e9f, true); printf("  far away: %-40s front %5.2f rear %5.2f\n", all[i].name.c_str(), f.axle(0), f.axle(1)); must(std::abs(f.axle(1) - r[i].axle(1)) < .15f * std::max(1.f, r[i].axle(1)), "far away differs"); }
    // A wheel that seems to spin without pushing, as a scooter at a steady 32 km/h did.
    { using namespace smoke; Wheel w; Slip q; q.why = SPINS; bool no = false; for (int i = 0; i < 30; i++) no = spins_for_nothing(w, q, 8.9f, 0, 0, false, 1 / 18.f); must(no, "a spin that pushes nothing is believed"); Wheel u; no = false; for (int i = 0; i < 60; i++) no |= spins_for_nothing(u, q, 8.9f, 0, 3, false, 1 / 18.f); must(!no, "a real wheelspin is not believed"); }
    puts(bad ? "FAILED" : "ALL GOOD"); return bad != 0;
}
