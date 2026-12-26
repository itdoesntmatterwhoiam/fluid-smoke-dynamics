// air_test.cpp: does the map of roofs and openings (src/air.hpp) find the right wind, rain and air change in made-up buildings?
#include "../src/air.hpp"
#include <cstdio>
#include <functional>
#include <string>
using namespace smoke;
struct Box { V a, b; bool on = true; };
static std::vector<Box> world; static int bad = 0; static long all_rays = 0;
static std::optional<RayHit> ray(V a, V b)
{
    all_rays++; const V d = b - a; float best = 2; V n{};
    for (auto& x : world) {
        if (!x.on) continue;
        float t0 = 0, t1 = 1; int ax = -1; const float A[3]{a.x, a.y, a.z}, D[3]{d.x, d.y, d.z}, lo[3]{x.a.x, x.a.y, x.a.z}, hi[3]{x.b.x, x.b.y, x.b.z}; bool hit = true;
        for (int i = 0; i < 3 && hit; i++) {
            if (std::abs(D[i]) < 1e-6f) { hit = A[i] > lo[i] && A[i] < hi[i]; continue; }
            float p = (lo[i] - A[i]) / D[i], q = (hi[i] - A[i]) / D[i]; if (p > q) std::swap(p, q);
            if (p > t0) t0 = p, ax = i; t1 = std::min(t1, q); hit = t0 <= t1;
        }
        if (hit && ax >= 0 && t0 < best) best = t0, n = {ax == 0 ? (d.x > 0 ? -1.f : 1.f) : 0, ax == 1 ? (d.y > 0 ? -1.f : 1.f) : 0, ax == 2 ? (d.z > 0 ? -1.f : 1.f) : 0};
    }
    if (best > 1) return std::nullopt; return RayHit{a + d * best, n};
}
static std::optional<float> ground(V p) { auto h = ray(p, p + V{0, 0, -40}); if (h) return h->p.z; return 0.f; }
static void wall(V a, V b) { world.push_back({a, b}); }
// a room: walls 20 cm thick, roof on top
static void room(float x0, float y0, float x1, float y1, float h) { wall({x0 - .2f, y0 - .2f, 0}, {x0, y1 + .2f, h}); wall({x1, y0 - .2f, 0}, {x1 + .2f, y1 + .2f, h}); wall({x0, y0 - .2f, 0}, {x1, y0, h}); wall({x0, y1, 0}, {x1, y1 + .2f, h}); wall({x0 - .2f, y0 - .2f, h}, {x1 + .2f, y1 + .2f, h + .3f}); }
struct See { float wind, closed, rain; bool roof; };
static AirMap m; static double now_ = 0;
static void look(V seed, V wind, float s) { if (!m.any) m.center(seed); for (int i = 0; i < int(s * 60); i++) { now_ += 1 / 60.; m.update({seed}, wind, 12, now_, ray, ground); } }
static See at(V p) { See r{99, 0, 1, false}; if (!m.out) return {-1, 0, 1, false}; const int x = int(std::floor((p.x - m.out->x) / 3)), y = int(std::floor((p.y - m.out->y) / 3)); if (x < 0 || y < 0 || x > 23 || y > 23) return {-1, 0, 1, false}; auto& c = m.out->c[y * 24 + x]; if (c.closed < 0 || p.z > c.ceil) return {-1, 0, 1, false}; return {std::hypot(c.wx, c.wy), c.closed, c.rain, true}; }
static void say(const char* w, bool ok, See s) { printf("%s %-62s roof %d wind %5.2f closed %.2f rain %.2f\n", ok ? "OK    " : "FAILED", w, s.roof, s.wind, s.closed, s.rain); bad += !ok; }
static void fresh() { world.clear(); wall({-200, -200, -1}, {200, 200, 0}); m = AirMap{}; }
int main()
{
    const V wind{8, 0, 0}; See s;
    fresh(); look({1, 1, 0}, wind, 4); s = at({1, 1, 1}); say("open field", !s.roof, s);
    fresh(); for (int i = 0; i < 9; i++) { const float x = -8.f + 5.1f * float(i % 3), y = -7.f + 5.3f * float(i / 3); wall({x, y, 0}, {x + .4f, y + .4f, 5}); wall({x - .8f, y - .3f, 3.f + float(i % 4) * .9f}, {x + .9f, y + .8f, 3.2f + float(i % 4) * .9f}); } look({1, 1, 0}, wind, 4); s = at({1, 1, 1}); say("under trees and signs", m.roofed <= 1, s);
    fresh(); room(-4, -6, 5, 6, 3); look({0, 0, 0}, wind, 6); s = at({0, 0, 1}); say("closed building", s.roof && s.wind < .05f && s.closed > .9f && s.rain < .01f, s); { auto& c = m.out->c; int walls = 0; for (auto& q : c) walls += (q.wallE >= 0) + (q.wallN >= 0); printf("       air replaced every %.0f s, %d pieces of wall, %d squares\n", 1 / m.exchange, walls, m.roofed); }
    { world[1].b.y = -2; wall({-4.2f, 2, 0}, {-4, 6.2f, 3}); look({0, 0, 0}, wind, 6); s = at({0, 0, 1}); say("its door opens", s.roof && s.wind < 1 && s.closed < .7f, s); printf("       air replaced every %.0f s\n", 1 / m.exchange); }
    fresh(); room(-6, -6, 6, 6, 3.5f); look({0, 0, 0}, wind, 6); const float shut = at({0, 0, 1}).closed;
    // a window of 1.5 x 1.2 m in the west, then one in the east as well
    auto hole = [&](int w, float x0, float x1) { world[w].on = false; wall({x0, -6.2f, 0}, {x1, -.75f, 3.5f}); wall({x0, .75f, 0}, {x1, 6.2f, 3.5f}); wall({x0, -.75f, 0}, {x1, .75f, .9f}); wall({x0, -.75f, 2.1f}, {x1, .75f, 3.5f}); };
    hole(1, -6.2f, -6); look({0, 0, 0}, wind, 8); s = at({0, 0, 1}); say("a window breaks", s.wind < .3f && s.closed < shut - .03f && s.closed > .3f, s); const See one = s; hole(2, 6, 6.2f); look({0, 0, 0}, wind, 8); s = at({-4, 0, 1}); say("a window on the other side breaks as well: wind blows through", s.wind > .3f && s.closed < one.closed, s);
    fresh(); wall({-10, -8, 5}, {10, 8, 5.5f}); for (int i = 0; i < 4; i++) wall({i & 1 ? 8.f : -8.f, i & 2 ? 6.f : -6.f, 0}, {i & 1 ? 8.4f : -7.6f, i & 2 ? 6.4f : -5.6f, 5}); look({0, 0, 0}, wind, 6); s = at({0, 0, 1}); say("gas station: almost all of the wind, no rain", s.wind > 5.5f && s.closed < .1f && s.rain < .01f, s); s = at({0, 0, 7}); say("on top of its roof: outside", !s.roof, s);
    fresh(); wall({-60, -30, 3}, {60, 30, 3.4f}); look({0, 0, 0}, wind, 14); s = at({0, 0, 1}); const float middle = s.wind; say("parking deck, open sides, in the middle", s.roof && s.closed < .35f && s.rain < .01f, s); m = AirMap{}; look({-52, 0, 0}, wind, 14); s = at({-59, 0, 1}); say("at its edge: more wind, some rain", s.wind > middle && s.rain > .1f, s); m = AirMap{}; look({0, 0, 3.4f}, wind, 4); s = at({0, 0, 4.4f}); say("on its top level: outside", !s.roof, s);
    fresh(); room(-30, -30, 30, 30, 3.2f); world[1].b.y = -3; wall({-30.2f, 3, 0}, {-30, 30.2f, 3.2f}); look({-3, 0, 0}, wind, 16); s = at({0, 0, 1}); say("underground, deep inside", s.wind < .1f && s.closed > .5f && s.rain < .01f, s); s = at({-29, 1, 1}); say("underground, at the ramp", s.wind < 4 && s.rain > 0, s);
    fresh(); room(-20, -20, 20, 20, 9); look({0, 0, 0}, wind, 14); s = at({0, 0, 1}); say("big closed hall", s.wind < .05f && s.closed > .9f, s);
    fresh(); wall({-30, -5.2f, 0}, {30, -5, 5}); wall({-30, 5, 0}, {30, 5.2f, 5}); wall({-30, -5.2f, 5}, {30, 5.2f, 5.6f}); look({0, 0, 0}, wind, 10); s = at({0, 0, 1}); say("tunnel along the wind", s.roof && s.wind > 1 && s.rain < .01f, s); look({0, 0, 0}, {0, 8, 0}, 1); s = at({0, 0, 1}); say("tunnel across the wind", s.roof && s.wind < .5f, s);
    fresh(); wall({-6, -60, 6}, {6, 60, 7}); look({0, 0, 0}, wind, 10); s = at({0, 0, 1}); say("under a bridge", s.wind > 5 && s.rain < .01f && s.closed < .1f, s);
    { fresh(); room(-6, -6, 6, 6, 3); all_rays = 0; double t = 0; int need = 0; m.center({0, 0, 0}); for (; need < 900; need++) { t += 1 / 60.; m.update({{0, 0, 0}}, wind, 12, t, ray, ground); if (m.out && m.closedness > .9f && m.roofed >= 16) break; } printf("       a new building is known after %.1f s and %ld rays\n", need / 60.f, all_rays); all_rays = 0; for (int i = 0; i < 600; i++) { t += 1 / 60.; m.update({{0, 0, 0}}, wind, 12, t, ray, ground); } printf("       from then on %.1f rays a frame\n", all_rays / 600.f); }
    printf(bad ? "%d FAILED\n" : "ALL GOOD\n", bad); return bad;
}
