// The game's own lights, read from its memory. Only reads, and only through ReadProcessMemory: memory that is gone by then answers "no", it cannot crash the game.
//
//   short list   lights of vehicles: place, direction, color, strength, reach, angle. Read at the moment a picture is lit, so it is never behind.
//   long list    all lights around, street lamps and canopies too, in many copies. Lamps have a number that counts down all the time, so a copy
//                that is still written changes from frame to frame. Copies that stand still are old and are not used.
//
// Both are found by their form after every start, by a thread of lowest priority. Nothing found, or something that makes no sense: share() goes to 0
// within half a second and the smoke gets no light from lamps, only what the scene around it throws back.
#pragma once
#include "light_lists.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
namespace real {
struct P3 { float x = 0, y = 0, z = 0; };
inline P3 sub(P3 a, P3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline float dot3(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len3(P3 a) { return std::sqrt(dot3(a, a)); }
struct Light { P3 pos, dir, color; float strength = 0, reach = 0, angle = 0; bool car = false; float weight = 1; bool moves = false; }; // reach 0: not known. angle: the number in the list, 0: none. weight: 0-1, see pick
struct Told { P3 cam; bool lit = false; P3 head[2]; float speed = 0; };                                          // what the game itself says: the camera, and the own headlights if they are on
inline double clock_s() { static const double f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return 1. / q.QuadPart; }(); LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart * f; }

inline bool from_short(const uint8_t* p, Light& l) {
    if (!lists::short_ok(p)) return false; float f[20]; uint32_t u[20]; memcpy(f, p, 80); memcpy(u, p, 80); const uint32_t a = u[3] >> 16;
    if (a > 180 || f[10] > 1e6f || f[12] > 1000) return false; l = {{f[0], f[1], f[2]}, {f[4], f[5], f[6]}, {(u[9] & 255) / 255.f, (u[9] >> 8 & 255) / 255.f, (u[9] >> 16 & 255) / 255.f}, f[10], f[12], float(a), true}; return true;
}
inline bool from_long(const uint8_t* p, Light& l) {
    if (!lists::long_ok(p)) return false; float f[12]; memcpy(f, p, 48); if (f[11] > 1e6f || f[8] > 4 || f[9] > 4 || f[10] > 4) return false; l = {{f[0], f[1], f[2]}, {f[4], f[5], f[6]}, {f[8], f[9], f[10]}, f[11], 0, 0, false}; return true;
}
inline bool same(const Light& a, const Light& b) { return len3(sub(a.pos, b.pos)) < .3f && dot3(a.dir, b.dir) > .98f && std::abs(a.color.x - b.color.x) + std::abs(a.color.y - b.color.y) + std::abs(a.color.z - b.color.z) < .1f; }

// The same lamp, a moment earlier or later: the color and about the strength fit, the place does not have to.
inline bool alike(const Light& a, const Light& b) { return len3(sub(a.pos, b.pos)) < 3 && std::abs(a.color.x - b.color.x) + std::abs(a.color.y - b.color.y) + std::abs(a.color.z - b.color.z) < .15f && std::abs(a.strength - b.strength) < .3f * std::max(a.strength, b.strength) + 1; }

// Which lights are already there? Sorted by x, so that each one is compared only with those next to it and not with all others.
class Known {
    std::vector<std::pair<float, uint32_t>> by_;
public:
    void build(const std::vector<Light>& v) { by_.clear(); by_.reserve(v.size()); for (size_t i = 0; i < v.size(); i++) by_.push_back({v[i].pos.x, (uint32_t)i}); std::sort(by_.begin(), by_.end()); }
    template <class F> bool any(float x, F&& f, float r = .3f) const { for (auto i = std::lower_bound(by_.begin(), by_.end(), std::pair<float, uint32_t>{x - r, 0u}); i != by_.end() && i->first <= x + r; ++i) if (f(i->second)) return true; return false; }
};
// The long list is always a little behind. A car's lights stand up to a meter back in it at speed, look like lights of their own there and count twice, now and then:
// seen in the recording in more than half of all looks above 5 m/s. So a light that moves in the long list only counts if the short list, which is in step with the picture, has none like it within 3 m.
class Still {
    struct S { Light l; double since; }; std::vector<S> had_; double started_ = -1; // since: when a light was first seen at this place
public:
    void mark(std::vector<Light>& v, double now) {
        Known k; std::vector<Light> h; for (auto& s : had_) h.push_back(s.l); k.build(h); std::vector<S> next; 
        for (auto& l : v) { double since = now; k.any(l.pos.x, [&](uint32_t i) { if (same(h[i], l) && len3(sub(h[i].pos, l.pos)) < .02f) { since = std::min(since, had_[i].since); return true; } return false; }); next.push_back({l, since}); l.moves = now - since <= .1; }
        // Cars that are only in the long list: of lamps that are the same and stand in line, the one that came last is the lamp, the others are where it was. Only for lights that are new themselves: a row of street lamps stays.
        if (started_ < 0) started_ = now; if (now - started_ > 3) { std::vector<uint8_t> gone(v.size()); Known a; a.build(v); for (size_t i = 0; i < v.size(); i++) if (now - next[i].since < 2.6) gone[i] = a.any(v[i].pos.x, [&](uint32_t j) { if (next[j].since <= next[i].since || now - next[j].since > .15 || std::abs(v[i].strength - v[j].strength) > .3f * v[j].strength || std::abs(v[i].color.x - v[j].color.x) + std::abs(v[i].color.y - v[j].color.y) + std::abs(v[i].color.z - v[j].color.z) > .05f || dot3(v[i].dir, v[j].dir) < .95f) return false; const P3 q = sub(v[j].pos, v[i].pos); const float r = len3(q), along = dot3(q, v[j].dir); return r > .02f && r < 12 && r * r - along * along < .35f * .35f; }, 12.f); size_t n = 0; for (size_t i = 0; i < v.size(); i++) if (!gone[i]) v[n++] = v[i]; v.resize(n); }
        had_.swap(next);
    }
};
// The long list keeps a driving car's lamps at places where the car was up to 2.6 s ago, up to ten of them in a row behind it. Until 4.1.8 each of them lit the smoke, and together they pushed street lamps out of
// the 16 that count: seen in the pictures of 2026-12-26, one car driving past. So the way of every vehicle lamp is kept: the short list shows where it stands in this very picture, and all it has left behind is
// known to be old. The last place of a lamp never counts as left behind: a car that only drops out of the short list, which does not hold all cars, keeps its light.
class Former {
    struct Spot { P3 pos, dir, color; double at; }; struct Lamp { Light l; P3 laid; }; std::vector<Lamp> lamps_; std::unordered_map<uint64_t, std::vector<Spot>> spots_; double last_ = -100, swept_ = 0;
    static uint64_t cell(int x, int y) { return uint64_t(uint32_t(x)) << 32 | uint32_t(y); } static int at_(float v) { return (int)std::floor(v); }
public:
    static constexpr double SPAN = 5; static constexpr float END = .35f;
    void step(const std::vector<Light>& cars, P3 cam, double now) {
        if (now - last_ > .25) lamps_.clear(); last_ = now; std::vector<Light> old; old.reserve(lamps_.size()); for (auto& a : lamps_) old.push_back(a.l); Known k; k.build(old); std::vector<Lamp> next;
        for (auto& l : cars) { if (len3(sub(l.pos, cam)) > 100) continue; int best = -1; float d = 3; k.any(l.pos.x, [&](uint32_t i) { const P3 v = sub(l.pos, old[i].pos); const float r = len3(v), along = dot3(v, l.dir); if (r < d && alike(old[i], l) && dot3(old[i].dir, l.dir) > .9f && r * r - along * along < .35f * .35f + .04f * r * r) { d = r; best = (int)i; } return false; }, 3.f);
            Lamp n{l, l.pos}; if (best >= 0) { n.laid = lamps_[best].laid; for (;;) { const P3 v = sub(l.pos, n.laid); const float r = len3(v); if (r < END + .2f) break; if (r > 6) { n.laid = l.pos; break; } spots_[cell(at_(n.laid.x), at_(n.laid.y))].push_back({n.laid, l.dir, l.color, now}); const float s = .2f / r; n.laid = {n.laid.x + v.x * s, n.laid.y + v.y * s, n.laid.z + v.z * s}; } } next.push_back(n); }
        lamps_.swap(next); if (now - swept_ > 1) { swept_ = now; for (auto i = spots_.begin(); i != spots_.end();) { std::erase_if(i->second, [&](auto& s) { return now - s.at > SPAN; }); i = i->second.empty() ? spots_.erase(i) : std::next(i); } }
    }
    bool left(const Light& l) const { for (int x = at_(l.pos.x - .3f); x <= at_(l.pos.x + .3f); x++) for (int y = at_(l.pos.y - .3f); y <= at_(l.pos.y + .3f); y++) if (auto i = spots_.find(cell(x, y)); i != spots_.end()) for (auto& s : i->second) if (last_ - s.at < SPAN && len3(sub(s.pos, l.pos)) < .3f && dot3(s.dir, l.dir) > .95f && std::abs(s.color.x - l.color.x) + std::abs(s.color.y - l.color.y) + std::abs(s.color.z - l.color.z) < .1f) return true; return false; }
};
// Both lists as one: every lamp once.
inline void together(std::vector<Light>& cars, const std::vector<Light>& rest, Known& k) { k.build(cars); const size_t n = cars.size(); cars.reserve(n + rest.size()); for (auto& l : rest) if (!k.any(l.pos.x, [&](uint32_t i) { return same(cars[i], l) || (l.moves && alike(cars[i], l)); }, l.moves ? 3.f : .3f)) cars.push_back(l); }
// Which lights matter most for the smoke in a ball around "at", at most "most" of them. Each gets a weight that runs smoothly down to 0 at the point where a stronger
// light would take its place, so nothing pops in or out while driving. A light that is switched on or off still does so at once.
inline float matters(const Light& l, P3 at, float radius) {
    const P3 v = sub(at, l.pos); const float d0 = len3(v), d = std::max(0.f, d0 - radius); float s = l.strength * (.2126f * l.color.x + .7152f * l.color.y + .0722f * l.color.z) / (d * d + 1);
    if (l.reach > 0) { const float q = std::min(1.f, d / l.reach); s *= (1 - q * q * q * q) * (1 - q * q * q * q); }
    if (l.angle > 0 && l.angle < 180 && d > 0) { const float past = std::acos(std::clamp(dot3(v, l.dir) / d0, -1.f, 1.f)) - std::asin(std::min(1.f, radius / d0)) - l.angle * .01745329f; const float k = std::clamp(1 - past * std::min(1.f, d / radius) / .5f, 0.f, 1.f); s *= k * k; /* close to the lamp the ball reaches around it */ } return s;
}
// Headlights whose beam the game describes. Their beams are on hold: they light the road, not the smoke.
inline bool headlight(const Light& l) { return l.car && l.strength >= 1000 && l.reach > 20 && l.angle > 0 && l.angle <= 60; }
inline void pick_some(std::vector<Light>& v, P3 at, float radius, size_t most) {
    std::vector<std::pair<float, size_t>> s; for (size_t i = 0; i < v.size(); i++) if (const float m = matters(v[i], at, radius); m > 1e-4f) s.push_back({m, i}); std::sort(s.begin(), s.end(), std::greater<>());
    const float cut = s.size() > most ? s[most].first : 1e-4f; /* the least that counts at all */ std::vector<Light> r; for (size_t i = 0; i < s.size() && i < most; i++) { Light l = v[s[i].second]; l.weight = std::clamp((s[i].first / cut - 1) / .6f, 0.f, 1.f); if (l.weight > 0) r.push_back(l); } v.swap(r);
}

// Only the short list tells how far a lamp reaches and how wide its beam is (checked on 6838 pairs of the drive of 2026-12-25: the long list has neither). A car that drops out of the short list is still in the long one,
// and up to 4.1.9 its headlights turned into half a ball of light there, and back when it returned. So every vehicle lamp is followed, and keeps what the game has said about this very lamp.
// A lamp that has moved and that the game has never described gives no light: its shape would be made up.
class Beams {
    enum What { NEW, FIXED, CAR, TOLD }; struct Lamp { Light l; P3 from; What what; double since, at; bool used; }; std::vector<Lamp> lamps_; std::vector<Light> old_; std::vector<int> mine_; Known k_;
    static bool like(const Light& a, const Light& b) { return dot3(a.dir, b.dir) > .9f && std::abs(a.strength - b.strength) <= .05f * a.strength && std::abs(a.color.x - b.color.x) + std::abs(a.color.y - b.color.y) + std::abs(a.color.z - b.color.z) < .05f; }
public:
    // v: both lists as one, those of the short list first ("own" of them). cam: only lamps within 100 m are followed, others cannot reach the smoke.
    void step(std::vector<Light>& v, size_t own, P3 cam, double now) {
        std::erase_if(lamps_, [&](auto& a) { return now - a.at > 5; }); old_.clear(); for (auto& a : lamps_) old_.push_back(a.l), a.used = false; k_.build(old_); mine_.assign(v.size(), -2);
        // First those that stand where they stood, then those that came from somewhere near: so no lamp takes the place of its neighbor.
        for (int pass = 0; pass < 2; pass++) for (size_t n = 0; n < v.size(); n++) { if (mine_[n] >= 0) continue; const Light& l = v[n]; if (!pass) { if (len3(sub(l.pos, cam)) > 100) continue; mine_[n] = -1; } else if (mine_[n] == -2) continue;
            int best = -1; float d = pass ? 3.f : .05f; k_.any(l.pos.x, [&](uint32_t i) { const float r = len3(sub(l.pos, old_[i].pos)); if (r < d && !lamps_[i].used && (!pass || now - lamps_[i].at < .3) && like(old_[i], l)) { d = r; best = (int)i; } return false; }, d); if (best >= 0) mine_[n] = best, lamps_[best].used = true; }
        size_t left = 0; for (size_t n = 0; n < v.size(); n++) {
            Light l = v[n]; if (mine_[n] == -2) { if (n < own || !l.moves) v[left++] = l; continue; }
            if (mine_[n] < 0) { mine_[n] = (int)lamps_.size(); lamps_.push_back({l, l.pos, l.moves ? NEW : FIXED, now, now, true}); } Lamp& a = lamps_[mine_[n]];
            if (n < own) a.what = TOLD; else { if (a.what == TOLD) l.reach = a.l.reach, l.angle = a.l.angle, l.car = true; else if (len3(sub(l.pos, a.from)) > .3f) a.what = CAR; else if (a.what == NEW && now - a.since > .3) a.what = FIXED; }
            a.l = l; a.at = now; if (a.what == TOLD || a.what == FIXED) v[left++] = l;
        } v.resize(left);
    }
};

// Headlights have places of their own. Up to 4.1.9 they shared them with all other lamps, and each car that came or went changed the weight of every street lamp.
inline void pick(std::vector<Light>& v, P3 at, float radius, size_t most, size_t heads) {
    std::vector<Light> h; size_t n = 0; for (auto& l : v) if (headlight(l)) h.push_back(l); else v[n++] = l; v.resize(n); pick_some(v, at, radius, most - heads); pick_some(h, at, radius, heads); v.insert(v.end(), h.begin(), h.end());
}

class Reader {
public:
    std::function<void(const std::string&)> note = [](const std::string&) {};
    enum State { WAITING, SEARCHING, FOUND, NOTHING };
    std::atomic<int> state{WAITING};
    float share() const { return share_; }          // how much of the light in the smoke comes from here, 0-1
    bool start(HMODULE self) { self_ = self; find_ = lists::mine(lists::PIECE + lists::PAGE); short_ = lists::mine(SHORT_MOST); long_ = lists::mine(GRAIN + lists::PAGE); if (!find_ || !short_ || !long_) return false; quit_ = false; thread_ = std::thread([this] { try { work(); } catch (...) { broken_ = true; } }); return true; }
    void end() { quit_ = true; lists::stop = true; if (thread_.joinable()) thread_.join(); }
    ~Reader() { end(); }
    void tell(const Told& t) { std::lock_guard g(told_mx_); told_ = t; }
    // For one picture. dt: seconds since the last one. Fills "out"; false: nothing is known now (what is still in "out" fades with share()).
    bool lights(std::vector<Light>& out, float dt) {
        const Told t = told(); std::vector<Light> cars, rest; const bool good = !broken_ && state == FOUND && read_short(t, cars); { std::lock_guard g(long_mx_); if (clock_s() - long_at_ < 1) rest = long_lights_; }
        const bool ok = good; if (ok) { former_.step(cars, t.cam, clock_s()); std::erase_if(rest, [&](const Light& l) { return former_.left(l); }); const size_t own = cars.size(); together(cars, rest, known_); beams_.step(cars, own, t.cam, clock_s()); last_.swap(cars); }
        share_ = std::clamp(share_ + (ok ? 2.f : -2.f) * std::min(dt, .1f), 0.f, 1.f); if (!ok && share_ <= 0) last_.clear(); out = last_; if (ok != was_) { was_ = ok; note(ok ? "the game's own lights are read: they light the smoke" : "the game's own lights cannot be read now: lamps do not light the smoke"); } return share_ > 0;
    }
private:
    static constexpr size_t GRAIN = 65536, SHORT_MOST = 262144; /* 3276 lights; the real game had more than 409 */ struct Block { uint64_t at; uint32_t first; bool counted = false; }; static constexpr uint32_t COUNT_MOST = 1600; /* counted: the first light stands at "at", and how many follow stands 12 bytes before it */ struct Grain { uint64_t hash = 0; double changed = -100, seen = 0; std::vector<Light> lights; };
    HMODULE self_{}; uint8_t *find_{}, *short_{}, *long_{}; std::thread thread_; std::atomic<bool> quit_{false}, broken_{false}, lost_{false}; std::mutex told_mx_, found_mx_, long_mx_; Told told_; std::vector<Block> blocks_; std::vector<lists::Region> regions_;
    std::vector<Light> long_lights_, last_, cars_; double long_at_ = -100, unlike_ = 0, cars_at_ = -100; float share_ = 0; bool was_ = false; Known known_; std::unordered_map<uint64_t, Grain> grains_;
    Told told() { std::lock_guard g(told_mx_); return told_; }
    static bool near_(const uint8_t* p, const Told& t) { P3 a; memcpy(&a, p, 12); return len3(sub(a, t.cam)) < 400; }

    // The block with the lights of the vehicles, as it is right now. Among several, the one with the own headlights, else the fullest.
    bool read_short(const Told& t, std::vector<Light>& best) {
        std::vector<Block> b; { std::lock_guard g(found_mx_); b = blocks_; } int points = -1; bool head = false; size_t which = 0;
        if (!b.empty() && b[0].counted) { // The game sets the count to 0, fills the list, then writes the count. In between, the lights of the moment before still hold.
            uint32_t n = 0; for (int k = 0; k < 4; k++) if (counted(b[0].at, n, short_)) { best.clear(); Light l; for (uint32_t q = 0; q < n; q++) if (from_short(short_ + q * lists::SHORT, l) && len3(sub(l.pos, t.cam)) < 400) best.push_back(l); cars_ = best; cars_at_ = clock_s(); break; } else SwitchToThread();
            if (clock_s() - cars_at_ > .25) { best.clear(); if (t.lit) { lost_ = clock_s() - cars_at_ > 2; return false; } /* no light around at all */ return true; } best = cars_; points = 0;
            if (t.lit) for (auto& x : best) for (int k = 0; k < 2; k++) head |= len3(sub(x.pos, t.head[k])) < .5f + t.speed * .06f && x.strength > 50; }
        else for (size_t i = 0; i < b.size(); i++) {
            size_t got = 4096; if (!lists::take(short_, b[i].at, got)) continue; std::vector<Light> v; Light l; size_t o = lists::HEADER; int n = 0;
            for (size_t q = 0; q < lists::HEADER; q += 16) if (from_short(short_ + q, l)) { o = q; break; }
            if (o < lists::HEADER) for (;; o += lists::SHORT, n++) { if (o + lists::SHORT > got) { if (got >= SHORT_MOST || !lists::take(short_, b[i].at, got * 2)) break; got *= 2; } if (!from_short(short_ + o, l)) break; if (len3(sub(l.pos, t.cam)) < 400) v.push_back(l); }
            bool h = false; if (t.lit) { bool s[2]{}; for (auto& x : v) for (int k = 0; k < 2; k++) s[k] |= len3(sub(x.pos, t.head[k])) < .5f + t.speed * .06f && x.strength > 50; h = s[0] || s[1]; }
            const int p = (h ? 100000 : 0) + int(v.size()); if (p > points) { points = p; head = h; which = i; best.swap(v); }
        }
        (void)which; if (points < 0) { lost_ = true; return false; } // The game says the headlights are on, but the list does not hold them: it is not the list any more.
        const double now = clock_s(); if (!t.lit || head) unlike_ = now; if (now - unlike_ > .3) { if (now - unlike_ > 1) lost_ = true; return false; } return true;
    }

    // One look at the list with a count. False while the game fills it, or if it is something else.
    bool counted(uint64_t at, uint32_t& n, uint8_t* to) { uint32_t a = 0, b = 0; if (!lists::take(&a, at - 12, 4) || !a || a > COUNT_MOST || !lists::take(to, at, a * lists::SHORT) || !lists::take(&b, at - 12, 4) || a != b) return false; uint32_t ok = 0; for (uint32_t i = 0; i < a; i++) ok += lists::short_ok(to + i * lists::SHORT); n = a; return ok * 20 >= a * 19 - 19; }
    bool is_list(uint64_t at, const Told& t) { for (int k = 0; k < 60 && !quit_; k++, Sleep(2)) { uint32_t n; if (!counted(at, n, find_)) continue; for (uint32_t i = 0; i < n; i++) if (near_(find_ + i * lists::SHORT, t) && lists::short_ok(find_ + i * lists::SHORT)) return true; } return false; }
    // In the data of the program itself: first where it stood in the recordings of game version 1.0.2.1, and if it is not there, by its form.
    static constexpr uint64_t KNOWN_AT = 0x9f36200;
    uint64_t in_program(const std::vector<lists::Region>& r, const Told& t) {
        const uint64_t base = (uint64_t)GetModuleHandleW(nullptr); for (auto& q : r) if (q.program == base && base + KNOWN_AT - 12 >= q.at && base + KNOWN_AT + lists::SHORT <= q.at + q.size && is_list(base + KNOWN_AT, t)) return base + KNOWN_AT;
        std::vector<uint64_t> found; for (auto& q : r) if (q.program == base) lists::scan(q, find_, false, true, [&](uint64_t at, const uint8_t* p, bool) { if (found.size() < 64 && at - 12 >= q.at && near_(p, t)) { uint32_t n = 0; if (lists::take(&n, at - 12, 4) && n && n <= COUNT_MOST) found.push_back(at); } });
        for (auto a : found) if (is_list(a, t)) return a; return 0; }

    bool find() {
        const Told t = told(); std::vector<Block> s; struct Many { lists::Region r; uint32_t n; }; std::vector<Many> l; auto r = lists::regions(self_); if (const uint64_t at = in_program(r, t)) s.push_back({at, 0, true});
        for (auto& q : r) { if (quit_) return false; if (q.mapped) { uint32_t n = 0; std::vector<uint64_t> g; lists::scan(q, find_, true, false, [&](uint64_t at, const uint8_t* p, bool) { if (near_(p, t)) { n++; const uint64_t k = at & ~uint64_t(GRAIN - 1); if (g.empty() || g.back() != k) g.push_back(k); } }); if (n > 2) l.push_back({q, n}); continue; }
            if (q.program || (!s.empty() && s[0].counted)) continue; size_t in = 0; lists::in_ram(q, std::min<uint64_t>(q.size, lists::HEAD_BYTES), [&](uint64_t a, uint64_t n) { if (a == q.at) in = (size_t)n; }); if (in < lists::PAGE) continue; in = std::min(in, lists::HEAD_BYTES); if (!lists::take(find_, q.at, in)) continue; size_t first; const int n = lists::short_row(find_, in, first); bool close = false; for (int i = 0; i < n; i++) close |= near_(find_ + first + i * lists::SHORT, t); if (close) s.push_back({q.at, (uint32_t)first}); }
        std::sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.n > b.n; }); if (l.size() > 2) l.resize(2); if (s.size() > 4) s.resize(4);
        { std::lock_guard g(found_mx_); blocks_ = s; regions_.clear(); for (auto& q : l) regions_.push_back(q.r); } return !s.empty();
    }
    // The long list: the pieces that held lights are read again about 40 times a second, the whole block now and then in case it moved on.
    void follow() {
        std::vector<lists::Region> r; { std::lock_guard g(found_mx_); r = regions_; } if (r.empty()) return; const double now = clock_s(); const Told t = told();
        if (now - whole_ > 3) { whole_ = now; for (auto& q : r) lists::scan(q, find_, true, false, [&](uint64_t at, const uint8_t* p, bool) { if (near_(p, t)) grains_[at & ~uint64_t(GRAIN - 1)].seen = now; }); std::erase_if(grains_, [&](auto& g) { return now - g.second.seen > 10; }); }
        std::vector<Light> all; bool any = false; for (auto& [at, g] : grains_) {
            if (quit_) return; size_t n = 0; uint64_t from = at; for (auto& q : r) if (at + GRAIN > q.at && at < q.at + q.size) { from = std::max(at, q.at); n = size_t(std::min(at + GRAIN, q.at + q.size) - from); } if (!n || !lists::take(long_, from, n)) continue;
            uint64_t h = 14695981039346656037ull; std::vector<Light> v; Light l; for (size_t o = 0; o + lists::LONG <= n; o += 16) if (*(const uint32_t*)(long_ + o + 68) == 0xffffffffu && from_long(long_ + o, l) && len3(sub(l.pos, t.cam)) < 400) { v.push_back(l); for (int i = 0; i < 128; i += 8) h = (h ^ *(const uint64_t*)(long_ + o + i)) * 1099511628211ull; o += lists::LONG - 16; }
            if (h != g.hash) { if (g.hash) g.changed = clock_s(); g.hash = h; } if (!v.empty()) g.seen = now; g.lights.swap(v); }
        double newest = -100; for (auto& [at, g] : grains_) newest = std::max(newest, g.changed); if (now - newest > .25) { if (!long_lights_.empty()) { std::lock_guard k(long_mx_); long_at_ = clock_s(); } return; } // nothing moves: the game is paused, what was there stays
        for (auto& [at, g] : grains_) if (newest - g.changed < .06) for (auto& l : g.lights) { any = true; all.push_back(l); }
        // The same lamp stands in several copies: the first one counts.
        { Known k; k.build(all); std::vector<uint8_t> gone(all.size()); for (size_t i = 0; i < all.size(); i++) gone[i] = k.any(all[i].pos.x, [&](uint32_t j) { return j < i && !gone[j] && same(all[j], all[i]) && std::abs(all[j].strength - all[i].strength) < .01f * all[i].strength + .01f; }); size_t n = 0; for (size_t i = 0; i < all.size(); i++) if (!gone[i]) all[n++] = all[i]; all.resize(n); }
        still_.mark(all, now);
        if (any) { std::lock_guard k(long_mx_); long_lights_.swap(all); long_at_ = clock_s(); }
    }
    double whole_ = -100; Still still_; Former former_; Beams beams_;
    void work() {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); double last = -100, wait = 2; while (!quit_) { Sleep(25); const Told t = told(); if (len3(t.cam) < 1) continue; const double now = clock_s();
            if (state == FOUND && !lost_) { wait = 2; follow(); continue; } if (now - last < (state == FOUND ? 1 : wait)) continue; const bool again = state == FOUND; state = SEARCHING; const bool ok = find(); last = clock_s(); lost_ = false; unlike_ = last; whole_ = -100; if (!ok) wait = std::min(wait * 1.5, 30.); state = ok ? FOUND : NOTHING;
            char b[160]; snprintf(b, 160, ok ? "the game's lists of lights were found %sin %.2f s: %zu and %zu places" : "the game's lists of lights were not found %s(%.2f s), %zu and %zu places", again ? "again " : "", last - now, blocks_.size(), regions_.size()); if (ok || !said_) note(b); said_ = !ok; } }
    bool said_ = false;
};
}
