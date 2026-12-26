// roofs_test.cpp: are ceilings found and kept when the game answers late, rarely, or not at all? Real code: rays.hpp, air.hpp, walls.hpp. Made up: the game that answers and the buildings.
#include "../src/air.hpp"
#include "../src/rays.hpp"
#include <cstdio>
#include <map>
#include <functional>
#include <string>
using namespace smoke;
struct Box { V a, b; bool on = true; float lean = 0; }; // lean: rises along x, m per m
static std::vector<Box> world; static int bad = 0; static bool quiet = false;
static std::optional<RayHit> hit(V a, V b)
{
    const V d = b - a; float best = 2; V n{};
    for (auto& x : world) {
        if (!x.on) continue;
        if (x.lean != 0) { // a leaning slab: its lower and its upper side
            for (float side : {x.a.z, x.b.z}) { const float da = a.z - side - x.lean * (a.x - x.a.x), dd = d.z - x.lean * d.x; if (std::abs(dd) < 1e-6f) continue; const float t = -da / dd; const V p = a + d * t; if (t > 0 && t < 1 && t < best && p.x > x.a.x && p.x < x.b.x && p.y > x.a.y && p.y < x.b.y) { const float l = std::sqrt(1 + x.lean * x.lean); best = t, n = {-x.lean / l, 0, 1 / l}; } }
            continue; }
        float t0 = 0, t1 = 1; int ax = -1; const float A[3]{a.x, a.y, a.z}, D[3]{d.x, d.y, d.z}, lo[3]{x.a.x, x.a.y, x.a.z}, hi[3]{x.b.x, x.b.y, x.b.z}; bool h = true;
        for (int i = 0; i < 3 && h; i++) { if (std::abs(D[i]) < 1e-6f) { h = A[i] > lo[i] && A[i] < hi[i]; continue; } float p = (lo[i] - A[i]) / D[i], q = (hi[i] - A[i]) / D[i]; if (p > q) std::swap(p, q); if (p > t0) t0 = p, ax = i; t1 = std::min(t1, q); h = t0 <= t1; }
        if (h && ax >= 0 && t0 < best) best = t0, n = {ax == 0 ? (d.x > 0 ? -1.f : 1.f) : 0, ax == 1 ? (d.y > 0 ? -1.f : 1.f) : 0, ax == 2 ? (d.z > 0 ? -1.f : 1.f) : 0};
    }
    if (best > 1) return std::nullopt; return RayHit{a + d * best, n};
}
static void slab(V a, V b, float lean = 0) { world.push_back({a, b, true, lean}); }
static void room(float x0, float y0, float x1, float y1, float h, float roof = .3f, float z = 0) { slab({x0 - .2f, y0 - .2f, z}, {x0, y1 + .2f, z + h}); slab({x1, y0 - .2f, z}, {x1 + .2f, y1 + .2f, z + h}); slab({x0, y0 - .2f, z}, {x1, y0, z + h}); slab({x0, y1, z}, {x1, y1 + .2f, z + h}); slab({x0 - .2f, y0 - .2f, z + h}, {x1 + .2f, y1 + .2f, z + h + roof}); }
// How the game answers.
struct Game { int frames = 0; /* until an answer is ready */ float fail = 0, refuse = 0; bool dead = false; int only = -1; /* the one way of asking that works */ unsigned seed = 1; std::map<int, std::pair<int, std::optional<RayHit>>> asked; int next = 1, frame = 0; long total = 0;
    float dice() { seed = seed * 1664525u + 1013904223u; return (seed >> 8 & 0xffff) / 65536.f; } } game;
static Rays rays; static AirMap m; static double t_ = 0; static float fps = 60; static int per_frame = 16; static bool weak_ = false; static long most_ = 0;
static Looked ask(Rays::Use u, V a, V b, double after)
{
    return rays.ask(u, a, b, after, [&](const Rays::Way& w, V a_, V b_) -> int32_t { game.total++; if (game.dead || (game.only >= 0 && &w != &Rays::WAYS[game.only]) || game.dice() < game.refuse) return 0; game.asked[game.next] = {game.frame + game.frames, hit(a_, b_)}; return game.next++; },
        [&](int32_t id, Looked& got) -> int { auto i = game.asked.find(id); if (i == game.asked.end()) return 0; if (game.frame < i->second.first) return 1; const auto r = i->second.second; game.asked.erase(i); if (game.dice() < game.fail) return 0; got = Looked(r); return 2; });
}
static std::optional<float> ground(V p) { auto h = hit(p, p + V{0, 0, -40}); if (h) return h->p.z; return 0.f; }
// the same way as in module.cpp
static long lookups = 0;
static Looked above(V a, V b) { if (std::abs(b.z - a.z) < 1) return Looked(std::nullopt); return climb(a, [&](float h) { lookups++; const V p{a.x, a.y, a.z + h}; for (auto& x : world) if (x.on && x.lean == 0 && p.x > x.a.x && p.x < x.b.x && p.y > x.a.y && p.y < x.b.y && p.z > x.a.z && p.z < x.b.z) return -1e9f; auto r = hit(p, p + V{0, 0, -60}); return r && r->p.z > a.z + .2f ? r->p.z : -1e9f; }); }
static void step(V car, V wind = {3, 0, 0})
{
    t_ += 1 / fps; game.frame++; if (!m.any || std::abs((m.ox + 12) * 3 - car.x) > 9 || std::abs((m.oy + 12) * 3 - car.y) > 9) m.center(car); rays.now = t_; rays.use[0].left = per_frame; const long was = game.total;
    if (rays.silent(Rays::ROOFS)) { m.weak = weak_ = true; ask(Rays::ROOFS, car + V{0, 0, 1.7f}, car + V{0, 0, 46.7f}, t_ - .25); m.update({car}, wind, per_frame, t_, above, ground); }
    else { if (weak_) m.weak = weak_ = false, m.sure(); m.update({car}, wind, per_frame, t_, [&](V a, V b) { return ask(Rays::ROOFS, a, b, m.fresh); }, ground); }
    most_ = std::max(most_, game.total - was);
}
static void start() { world.clear(); slab({-300, -300, -1}, {300, 300, 0}); m = AirMap{}; rays = Rays{}; game = Game{}; t_ += 100; fps = 60; per_frame = 16; weak_ = false; most_ = 0; }
static float until(V car, float s, std::function<bool()> ok) { for (int i = 0; i < int(s * fps); i++) { step(car); if (ok()) return (i + 1) / fps; } return -1; }
static void say(const std::string& w, bool ok, const std::string& more = "") { if (!ok || !quiet) printf("%s %-78s %s\n", ok ? "OK    " : "FAILED", w.c_str(), more.c_str()); bad += !ok; }
static std::string num(float a, const char* e = "") { char b[40]; snprintf(b, sizeof b, "%.2f%s", a, e); return b; }
static bool roof(V p, float h) { const auto z = m.ceiling(p); return z && std::abs(*z - h) < .6f; }
int main()
{
    const V o{0, 0, 0};
    // ---- places
    struct Place { const char* name; std::function<void()> build; V car; float height; }; // height below 0: open air
    const std::vector<Place> places{
        {"open field", [] {}, {1, 1, 0}, -1},
        {"building with a thin sheet roof of 2 cm", [] { room(-6, -6, 6, 6, 2.6f, .02f); }, o, 2.6f},
        {"hall 14 m high", [] { room(-20, -20, 20, 20, 14); }, o, 14},
        {"hall 32 m high", [] { room(-25, -25, 25, 25, 32); }, o, 32},
        {"parking deck, 3 floors, lowest", [] { for (int i = 1; i < 4; i++) slab({-30, -30, i * 3.f}, {30, 30, i * 3.f + .3f}); }, o, 3},
        {"parking deck, 3 floors, middle", [] { for (int i = 1; i < 4; i++) slab({-30, -30, i * 3.f}, {30, 30, i * 3.f + .3f}); }, {0, 0, 3.3f}, 6},
        {"parking deck, on its top", [] { for (int i = 1; i < 4; i++) slab({-30, -30, i * 3.f}, {30, 30, i * 3.f + .3f}); }, {0, 0, 9.3f}, -1},
        {"ramp with a leaning ceiling, 15 %", [] { world.clear(); slab({-30, -4, -1}, {30, 4, 0}, .15f); slab({-30, -4, 3}, {30, 4, 3.3f}, .15f); }, {1.5f, 1.5f, 4.73f}, 3 + .15f * 31.5f},
        {"tunnel", [] { slab({-60, -5.2f, 0}, {60, -5, 5}); slab({-60, 5, 0}, {60, 5.2f, 5}); slab({-60, -5.2f, 5}, {60, 5.2f, 9}); }, o, 5},
        {"bridge 6 m above", [] { slab({-6, -60, 6}, {6, 60, 7}); }, {1, 1, 0}, 6},
        {"high bridge, 25 m", [] { slab({-9, -60, 25}, {9, 60, 26}); }, {1, 1, 0}, 25},
        {"gas station", [] { slab({-10, -8, 5}, {10, 8, 5.5f}); for (int i = 0; i < 4; i++) slab({i & 1 ? 8.f : -8.f, i & 2 ? 6.f : -6.f, 0}, {i & 1 ? 8.4f : -7.6f, i & 2 ? 6.4f : -5.6f, 5}); }, o, 5},
        {"hall with beams every 2 m and hanging lamps", [] { room(-9, -9, 9, 9, 6); for (int i = -4; i < 5; i++) slab({-9, i * 2.f - .3f, 5.1f}, {9, i * 2.f + .3f, 6}); slab({.7f, .7f, 3.6f}, {1.1f, 1.1f, 3.8f}); }, o, 5.6f},
        {"building inside a tall house: the ceiling, not the roof", [] { room(-8, -8, 8, 8, 3.2f); slab({-8, -8, 12}, {8, 8, 12.4f}); }, o, 3.2f},
        {"under the leaves of a tree", [] { slab({-6, -6, 3}, {0, 0, 3.1f}, .9f); slab({0, -6, 4}, {6, 0, 4.1f}, -.8f); slab({-6, 0, 5.5f}, {0, 6, 5.6f}, -1.f); slab({0, 0, 3.4f}, {6, 6, 3.5f}, 1.2f); }, {1.5f, 1.5f, 0}, -1},
        {"under a tree and a sign", [] { slab({.2f, .2f, 2.6f}, {1.2f, 1.2f, 3}); slab({2, 2, 5}, {2.9f, 2.9f, 6}); }, {1, 1, 0}, -1}};
    struct Way { const char* name; std::function<void()> set; float s; };
    const std::vector<Way> ways{
        {"answers at once", [] {}, 1}, {"answers 1 frame later", [] { game.frames = 1; }, 1.5f}, {"answers 3 frames later", [] { game.frames = 3; }, 2.5f}, {"every fifth answer fails", [] { game.fail = .2f; }, 2}, {"half of the answers fail", [] { game.fail = .5f; }, 3},
        {"every third ray refused, answers 2 frames later", [] { game.refuse = .33f; game.frames = 2; }, 3.f}, {"only the later kind answers", [] { game.only = 4; game.frames = 1; }, 6}, {"only the way of the game's story answers", [] { game.only = 3; }, 6}, {"no answers at all", [] { game.dead = true; }, 3.5f}, {"script time used up: 4 rays a frame", [] { per_frame = 4; }, 2.5f}};
    for (auto& w : ways) for (float f : {60.f, 15.f, 7.f}) { int ok = 0; float slowest = 0; std::string wrong; for (auto& p : places) { start(); p.build(); fps = f; w.set(); const float limit = w.s * (f < 10 ? 2.2f : 1); const V at = p.car + V{0, 0, 1};
            if (p.height < 0) { bool clean = true; for (int i = 0; i < int(limit * f); i++) { step(p.car); clean &= !m.ceiling(at); } ok += clean; if (!clean) wrong += std::string(" ") + p.name; continue; }
            const float s = until(p.car, limit, [&] { const auto z = m.ceiling(at); return z && std::abs(*z - p.height) < (w.name[0] == 'n' ? 4.6f : .7f); }); if (s < 0) wrong += std::string(" ") + p.name; else ok++, slowest = std::max(slowest, s); }
        say(std::string(w.name) + ", " + std::to_string(int(f)) + " FPS: all " + std::to_string(places.size()) + " places", ok == (int)places.size(), "slowest " + num(slowest, " s") + (wrong.empty() ? "" : " wrong:" + wrong)); }
    // ---- a ceiling once found stays
    for (float f : {60.f, 15.f, 7.f}) { const std::string at = ", " + std::to_string(int(f)) + " FPS"; start(); room(-6, -6, 6, 6, 3); fps = f; until(o, 8, [] { return false; }); const int had = m.known; game.dead = true; bool stays = true; for (int i = 0; i < int(90 * f); i++) { step(o); stays &= roof({0, 0, 1}, 3) && m.known >= had && m.out; } say("no answers for 90 s: the ceiling stays" + at, stays && had >= 12, std::to_string(had) + " squares");
        game.dead = false; const float s = until(o, 10, [] { return !weak_; }); until(o, 8, [] { return false; }); say("then answers again" + at, s >= 0 && s < 1.5f && roof({0, 0, 1}, 3) && m.closedness > .5f, num(s, " s") + " closed " + num(m.closedness));
        world.back().on = false; const float gone = until(o, 20, [&] { return !m.ceiling({0, 0, 1}); }); say("the roof is really gone: forgotten" + at, gone > 0 && gone < 9, num(gone, " s"));
        world.back().on = true; until(o, 12, [] { return false; }); bool blink = false; game.fail = .3f; game.refuse = .3f; for (int i = 0; i < int(40 * f); i++) { step(o); blink |= !m.ceiling({0, 0, 1}); } say("every second answer lost for 40 s: never blinks" + at, !blink); }
    // ---- first none, then answers
    for (float f : {60.f, 15.f, 7.f}) { start(); room(-6, -6, 6, 6, 3); fps = f; game.dead = true; until(o, 1, [] { return false; }); game.dead = false; const float s = until(o, 5, [&] { return roof({0, 0, 1}, 3); }); say("no answers in the first second, " + std::to_string(int(f)) + " FPS", s > 0 && s < 1.5f, num(s, " s later")); }
    // ---- floors
    { start(); for (int i = 1; i < 3; i++) slab({-30, -30, i * 3.f}, {30, 30, i * 3.f + .3f}); until(o, 6, [] { return false; }); const V up{0, 0, 3.3f}; const float s = until(up, 3, [&] { return roof({0, 0, 4.3f}, 6); }); until(up, 5, [] { return false; }); const auto l = m.ceiling({0, 0, 1}); say("one floor up: the ceiling there, and the one below stays for the smoke left there", s > 0 && l && std::abs(*l - 3) < .3f && m.lows > 3, num(s, " s, ") + std::to_string(m.lows) + " squares below"); { const auto& a = *m.out; int wrong = 0; for (int i = 0; i < 576; i++) if (a.low[i].top > -1e8f && a.low[i].top > 3.3f) wrong++; say("the lower ceiling does not reach into the floor above", !wrong); }
      const float b = until(o, 2, [&] { return roof({0, 0, 1}, 3) && m.ceiling({0, 0, 4.3f}); }); say("back down: known at once", b > 0 && b < .3f, num(b, " s")); }
    { start(); room(-6, -6, 6, 6, 3); until(o, 6, [] { return false; }); const int had = m.known; world[1].on = false; V car = o; for (int i = 0; i < 180; i++) { car.x -= .1f; step(car); } say("the car leaves, the smoke stays: its ceiling as well", m.known >= had - 4 && roof({0, 0, 1}, 3) && m.out, std::to_string(m.known) + " of " + std::to_string(had)); for (int i = 0; i < 900; i++) { car.x -= .1f; step(car); } say("far away: forgotten", !m.ceiling({0, 0, 1}) && !m.known); }
    // ---- walls
    for (int k = 0; k < 3; k++) { start(); slab({3, -20, 0}, {3.3f, 20, 4}); WallFinder f; game.frames = k == 1 ? 3 : 0; game.fail = k == 2 ? .3f : 0; const auto go = [&](int n) { for (int i = 0; i < n; i++) { t_ += 1 / 15.; game.frame++; rays.now = t_; rays.use[1].left = 32; f.sweep([&](V a, V b) { return ask(Rays::WALLS, a, b, f.again ? -1e9 : t_); }, o, 0, {}, 8); } int c = 0; for (auto& w : f.all) c += std::hypot(w.p.x, w.p.y) < 14; return c; /* a ray reaches 15 m, so a piece right at that limit can be found but not checked */ }; const int had = go(80); game.dead = true; const int then = go(300); game.dead = false; world.back().on = false; game.frames = 0; game.fail = 0; const int gone = go(180);
        say(std::string("walls, ") + (k == 0 ? "at once" : k == 1 ? "3 frames late" : "a third fails") + ": found, kept without answers, gone when gone", had >= 12 && then == had && gone == 0, std::to_string(had) + " " + std::to_string(then) + " " + std::to_string(gone)); }
    { start(); game.only = 1; for (int i = 0; i < 60; i++) { step(o); rays.use[1].left = 4; ask(Rays::WALLS, {0, 0, .5f}, {9, 0, .5f + i * .001f}, t_); } say("walls get answers one way: roofs change to it", rays.use[0].way == 1); }
    // ---- everything solid around, without any ceiling and in any light of the rays. share: how much of what a car could drive into was found
    { const auto share = [&](const WallFinder& f, const std::vector<std::array<float, 4>>& lines, float z) { int n = 0, k = 0; for (auto& l : lines) { const float len_ = std::hypot(l[2] - l[0], l[3] - l[1]); for (float a = .15f; a < len_; a += .3f) { const V p{l[0] + (l[2] - l[0]) * a / len_, l[1] + (l[3] - l[1]) * a / len_, z}; if (std::hypot(p.x, p.y) > 14) continue; n++; for (auto& w : f.all) { const V r = p - w.p; if (std::abs(dot(r, w.n)) < .3f && std::abs(r.x * -w.n.y + r.y * w.n.x) < w.half + .2f && z > w.bottom && z < w.top) { k++; break; } } } } return n ? float(k) / n : 1.f; };
      struct Spot { const char* name; std::function<void()> build; std::vector<std::array<float, 4>> lines; float z, least; };
      const std::vector<Spot> spots{
          {"building 18 x 12 m, closed", [] { room(-9, -6, 9, 6, 3.2f); }, {{-9, -6, 9, -6}, {-9, 6, 9, 6}, {-9, -6, -9, 6}, {9, -6, 9, 6}}, 1, .97f},
          {"the same without a roof", [] { room(-9, -6, 9, 6, 3.2f); world.back().on = false; }, {{-9, -6, 9, -6}, {-9, 6, 9, 6}, {-9, -6, -9, 6}, {9, -6, 9, 6}}, 1, .97f},
          {"a single wall", [] { slab({4, -10, 0}, {4.3f, 10, 3}); }, {{4, -10, 4, 10}}, 1, .97f},
          {"round the pillars of a bridge, 60 cm", [] { for (int i = 0; i < 5; i++) for (float x : {-8.f, 5.f}) slab({x, i * 6.f - 12, 0}, {x + .6f, i * 6.f - 11.4f, 5}); }, {{-7.4f, -6, -7.4f, -5.4f}, {-7.4f, 0, -7.4f, .6f}, {5, 0, 5, .6f}, {5, 6, 5, 6.6f}, {5, -6, 5, -5.4f}}, 1, .95f},
          {"a low barrier", [] { slab({-10, 3, 0}, {10, 3.2f, .9f}); }, {{-10, 3, 10, 3}}, .5f, .95f},
          {"an overhang that begins at 2.4 m", [] { slab({4, -8, 2.4f}, {9, 8, 6}); }, {{4, -8, 4, 8}}, 3, .9f}};
      struct How { const char* name; std::function<void()> set; float s; };
      const std::vector<How> hows{{"at once", [] {}, 6}, {"2 frames late", [] { game.frames = 2; }, 8}, {"a third fails", [] { game.fail = .33f; }, 12}};
      for (auto& h : hows) for (float f_ : {60.f, 15.f}) { std::string wrong; float worst = 1; for (auto& p : spots) { start(); p.build(); h.set(); fps = f_; WallFinder f; for (int i = 0; i < int(h.s * f_); i++) { t_ += 1 / fps; game.frame++; rays.now = t_; const int n = i < 24 ? 8 : 1 + int(30 / fps); rays.use[1].left = n * 4; f.sweep([&](V a, V b) { return ask(Rays::WALLS, a, b, f.again ? -1e9 : t_); }, o, 0, {}, n); } const float q = share(f, p.lines, p.z); worst = std::min(worst, q); if (q < p.least) wrong += std::string(" ") + p.name + " " + num(q); if (p.z > 2) { for (auto& w : f.all) if (w.bottom < 1.6f) { wrong += " closed-below"; break; } } }
          say(std::string("walls, answers ") + h.name + ", " + std::to_string(int(f_)) + " FPS: all " + std::to_string(spots.size()) + " places", wrong.empty(), "least found " + num(worst) + wrong); }
      { start(); game.dead = true; room(-9, -6, 9, 6, 3.2f); WallFinder f; for (int i = 0; i < 300; i++) { t_ += 1 / 60.; rays.now = t_; rays.use[1].left = 32; f.sweep([&](V a, V b) { return ask(Rays::WALLS, a, b, f.again ? -1e9 : t_); }, o, 0, {}, 8); } say("walls, no answers at all: nothing is invented", f.all.empty()); }
      { start(); room(-9, -6, 9, 6, 3.2f); WallFinder f; fps = 60; const auto go = [&](V c, int n) { for (int i = 0; i < n; i++) { t_ += 1 / 60.; game.frame++; rays.now = t_; rays.use[1].left = 32; f.sweep([&](V a, V b) { return ask(Rays::WALLS, a, b, f.again ? -1e9 : t_); }, c, 0, {}, 4); f.leave(c, c); } }; go(o, 200); go({6, 0, 0}, 40); const float q = share(f, {{-9, -6, -9, 6}}, 1); say("the car drives on: the walls found before stay", q > .95f, num(q)); world[2].on = false; go({6, 0, 0}, 400); int left = 0; for (auto& w : f.all) left += std::abs(w.p.x - 9) < .3f && std::abs(w.p.y) < 5; say("a door opens: that wall is gone, the others stay", !left && share(f, {{-9, -6, -9, 6}}, 1) > .95f, std::to_string(left) + " pieces left"); } }
    // ---- two decks of a highway with a gap, beams under them, seen from below
    for (float f_ : {60.f, 15.f}) for (int silent = 0; silent < 2; silent++) { start(); fps = f_; game.dead = silent; slab({-17, -70, 6}, {4.9f, 70, 7.2f}); slab({9.1f, -70, 6}, {27, 70, 7.2f}); for (int k = -9; k < 10; k++) for (int j = 0; j < 2; j++) slab({j ? 9.5f : -17.f, k * 7.f - .3f, 5.2f}, {j ? 27.f : 4.5f, k * 7.f + .3f, 6}); until(o, 12, [] { return false; }); int holes = 0, a = 0, shut = 0, b = 0; for (int x = -4; x <= 4; x++) for (int y = -4; y <= 4; y++) { if (x * x + y * y > 13) continue; const V p{x * 3 + 1.5f, y * 3 + 1.5f, 1}; const bool z = bool(m.ceiling(p)); if (p.x > 6 && p.x < 9) b++, shut += z; else if (p.x < 4) a++, holes += !z; } say(std::string("under a highway: both decks without holes, the gap open") + (silent ? ", rays silent" : "") + ", " + std::to_string(int(f_)) + " FPS", !holes && !shut, std::to_string(holes) + " of " + std::to_string(a) + " missing, " + std::to_string(shut) + " of " + std::to_string(b) + " closed"); }
    { start(); room(4, -8, 14, 8, 3); game.dead = false; until(o, 8, [] { return false; }); say("beside a building: its ceiling is known, the car stays outside", m.known > 6 && !m.roofed && m.closedness == 0, std::to_string(m.known) + " squares"); }
    // ---- cost
    for (float f : {60.f, 15.f}) { start(); room(-15, -15, 15, 15, 4); fps = f; until(o, 25, [] { return false; }); const long a = game.total; until(o, 60, [] { return false; }); say("rays for a big building once it is known, " + std::to_string(int(f)) + " FPS", (game.total - a) / (60 * f) < (f > 30 ? 9 : 16), num((game.total - a) / (60 * f), " a frame, at most ") + std::to_string(most_)); }
    { start(); until({1, 1, 0}, 5, [] { return false; }); const long a = game.total; until({1, 1, 0}, 60, [] { return false; }); say("rays in the open, once it is known", (game.total - a) / 3600.f < .15f, num((game.total - a) / 3600.f, " a frame")); }
    printf(bad ? "%d FAILED\n" : "ALL GOOD\n", bad); return bad;
}
