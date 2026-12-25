// Which tires skid. Works out from the turning of each wheel how fast its tread moves over the road. No game or graphics code in here.
#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>
#include "params.hpp"
namespace smoke {
// Angles as the game gives them (roll y first, then pitch x, then heading z) to the directions right, forward, up. k: 1 for radians.
inline void euler_axes(V d, V a[3], float k)
{
    const float sx = std::sin(d.x * k), cx = std::cos(d.x * k), sy = std::sin(d.y * k), cy = std::cos(d.y * k), sz = std::sin(d.z * k), cz = std::cos(d.z * k);
    a[0] = {cz * cy - sz * sx * sy, sz * cy + cz * sx * sy, -cx * sy};
    a[1] = {-sz * cx, cz * cx, sx};
    a[2] = {cz * sy + sz * sx * cy, sz * sy - cz * sx * cy, cx * cy};
}
// How big a wheel is has to be known to tell rolling from spinning, and it differs a lot: a scooter has 20 cm, a car 33, a tractor 80. So no size is taken for granted.
// hub: how high the axle is over the road. That is about the radius and can be asked at once, also of a parked car, but it can be wrong: at a kerb, on a bump.
// radius: the size itself, 0 while it is not known: measured while the wheel rolls, or read from the game.
struct Wheel {
    V a[3]; bool had = false;
    float turn = 0, radius = 0, hub = 0, upright = 1; // turn: rad/s, below 0 rolls forward. upright: cosine of how far it leans
    float lon = 0, side = 0, slip = 0, rub = 0;
    int way = 0, from = 0;                            // from: where the radius comes from. 1 measured, 2 from another wheel of the same vehicle, 3 the game's own number
    float before = 0, held = 0, settled = 0;
    float road = 0, tread = 0, guess = 0, steady = 0, slow = 0, fast = 0, odd = 0; bool judged = false, spun = false, up = false, free = false, rolled = false, carried = false, untold = false; float slid = 0; /* free: the front wheel of a bike, which no engine drives. slid: how long it has been sliding sideways, s */ // up: not all wheels are on the ground, so its turning proves no size. see learn_size. spun: it was seen spinning while the car stood, and has not caught up with the road since
    float size() const { return radius > 0 ? radius : hub > 0 ? hub : .33f; }      // the best guess
};
// Whether the game really reports turning wheels is found out while driving: a rolling wheel has to match the speed of the car.
// which: the way of asking that is being tried. The first four take the angles as radians, as this version of the game gives them, the next four as degrees.
// right, wrong: how often the height of the axle turned out to be the radius of the wheel, and how often not.
struct SpinSource { int which = 0, score = 0, tried = 0; bool good = false; int right = 0, wrong = 0; float unit() const { return which % 8 < 4 ? 1.f : .01745329252f; } bool heights() const { return right >= 4 && right >= wrong * 5; } };
// Finds the turning speed in the game's record of a wheel. The record has some 1200 numbers and nothing says which is which, but while a car rolls straight ahead
// only the turning speed keeps the same proportion to the speed of the car at every speed, and that proportion is the radius of the wheel.
// One match could be luck. The number has to match again and again, on several wheels and between clearly different speeds, and the proportion has to fit the size of each wheel.
class SpinFinder {
public:
    static constexpr int BYTES = 0x12E8, N = BYTES / 4;
    struct Place { int field = -1; float sign[2]{1, 1}; float least = 0, most = 0; bool spins = false; }; // sign: of the left and right wheels, +1 when rolling forward counts up. least, most, spins: see compare
    // Can this be the radius of a wheel? expect: its size as far as it is known, 0: not at all. Then only what no wheel has is ruled out, and 1 as well: that is the speed of the car itself.
    static bool fits(float r, float expect) { return expect > 0 ? r > expect * .72f && r < expect * 1.4f : r > .06f && r < .92f; }
    std::vector<Place> places;                                         // usually one; copies of the same number may be found too

    bool found() const { return !places.empty(); }
    int best() const { return pick; }
    // Is a look at this wheel worth it now? v: speed of the car along the wheel.
    bool wants(uint64_t wheel, float v) const
    {
        if (found() || std::abs(v) < 2.5f || std::abs(v) > 60) return false;
        const auto i = old.find(wheel);
        return i == old.end() || std::abs(v - i->second.v) > std::max(1.f, .2f * std::abs(i->second.v));
    }
    void look(uint64_t wheel, bool right, float v, const float* f, float expect = 0)
    {
        if (old.size() > 48 && !old.contains(wheel)) old.clear();
        Old& o = old[wheel];
        if (!o.f.empty() && o.v * v > 0) {
            tests++;
            for (int i = 0; i < N; i++) {
                const float a = f[i], b = o.f[i];
                if (!(std::abs(a) > 1 && std::abs(a) < 400 && std::abs(b) > 1 && std::abs(b) < 400)) continue;
                const float r = v / a, q = o.v / b;
                if (!fits(std::abs(r), expect) || !(std::abs(r / q - 1) < .05f)) continue;
                hits[i]++;
                sides[right][i] += r > 0 ? 1 : -1;
            }
        }
        o.v = v;
        o.f.assign(f, f + N);
        if (tests < 10 || old.size() < 2) return;
        const int most = *std::max_element(hits.begin(), hits.end());
        if (most >= 8 && most * 2 >= tests) {
            for (int i = 0; i < N && places.size() < 8; i++) if (hits[i] >= most * .85f) {
                const int all = sides[0][i] + sides[1][i];
                Place p{i};
                for (int s = 0; s < 2; s++) p.sign[s] = (sides[s][i] ? sides[s][i] : all) >= 0 ? 1.f : -1.f;
                places.push_back(p);
            }
            pick = 0;
            clear();
        } else if (tests >= 160) clear(); // cars that were slipping spoiled it: start over
    }
    void use(const Place& p) { places = {p}; pick = 0; good = bad = 0; clear(); }
    // A number that always keeps the same proportion to the speed of the car is that speed in another unit, not the wheel. A wheel leaves it: it spins, it locks, and another car has wheels of another size.
    void compare(const float* turn, float v)
    {
        float widest = 0; size_t which = pick;
        for (size_t i = 0; i < places.size(); i++) {
            Place& p = places[i];
            if (std::abs(v) > 4) { const float q = turn[i] / v; if (p.most == 0 && p.least == 0) p.least = p.most = q; p.least = std::min(p.least, q); p.most = std::max(p.most, q); }
            else if (std::abs(v) < 1 && std::abs(turn[i]) > 8) p.spins = true;
            const float w = p.spins ? 1e9f : (p.most - p.least) / std::max(.1f, std::abs(p.most + p.least) * .5f);
            if (w > widest) widest = w, which = i;
        }
        const Place& now = places[pick];
        if (which != size_t(pick) && !now.spins && widest > .3f && (now.most - now.least) < .06f * std::abs(now.most + now.least)) pick = int(which);
    }
    // Called while a car rolls straight. Once the number stops matching for good it is looked for again. True when that happened.
    bool check(float turn, float v, float expect = 0)
    {
        const float r = v / (std::abs(turn) > .01f ? turn : .01f);
        (fits(r, expect) ? good : bad)++;
        if (good + bad > 4000) good /= 2, bad /= 2;
        if (bad < 1500 || bad < good * 4) return false;
        places.clear();
        good = bad = 0;
        return true;
    }

private:
    struct Old { float v = 0; std::vector<float> f; };
    std::unordered_map<uint64_t, Old> old;
    std::vector<int16_t> hits = std::vector<int16_t>(N), sides[2] = {std::vector<int16_t>(N), std::vector<int16_t>(N)};
    int tests = 0, pick = 0, good = 0, bad = 0;
    void clear() { old.clear(); tests = 0; for (auto* a : {&hits, &sides[0], &sides[1]}) std::fill(a->begin(), a->end(), int16_t(0)); }
};
// The record may hold the radius as well. Nothing says where, but a number that equals the measured radius on wheels of many clearly different sizes can be nothing else.
// Every size counts twice at most, so a street full of the same car proves nothing.
class SizeFinder {
public:
    int field = -1;
    bool found() const { return field >= 0; }
    bool searching() const { return field < 0 && tries < 200; }
    // For every wheel once, when its size has been measured. True when that settled it.
    bool look(float measured, const float* f)
    {
        if (!searching() || !(measured > .06f && measured < 1.6f)) return false;
        tries++;
        int& had = sizes[std::clamp(int(std::log(measured / .06f) / .05f), 0, 79)];
        if (had >= 2) return false;
        different += !had++;
        wheels++;
        for (int i = 0; i < SpinFinder::N; i++) if (const float q = std::abs(f[i] / measured - 1); q < .04f) hits[i]++, off[i] += q;
        if (wheels < 9 || different < 5) return false;
        int best = -1;
        for (int i = 0; i < SpinFinder::N; i++) if (hits[i] * 10 >= wheels * 9 && (best < 0 || off[i] / hits[i] < off[best] / hits[best])) best = i;
        if (best < 0) return false;
        use(best);
        return true;
    }
    void use(int f) { field = f; right = wrong = 0; }
    // The game's number beside the measured size of the same wheel. Once it is wrong too often it is not used any more. True when that happened.
    bool check(float number, float measured)
    {
        (std::abs(number / measured - 1) < .1f ? right : wrong)++;
        if (wrong < 8 || wrong * 2 < right) return false;
        field = -1; tries = wheels = different = 0;
        std::fill(hits.begin(), hits.end(), 0); std::fill(off.begin(), off.end(), 0.f); std::fill(std::begin(sizes), std::end(sizes), 0);
        return true;
    }

private:
    std::vector<int> hits = std::vector<int>(SpinFinder::N); std::vector<float> off = std::vector<float>(SpinFinder::N);
    int sizes[80]{}, tries = 0, wheels = 0, different = 0, right = 0, wrong = 0;
};
// Heat of a tire, in degrees above the air. The outer skin of the tread heats within a second or two and gives its heat to the rest of the tire, the road and the wind.
// The rest warms up slowly, so tires that were used hard smoke again sooner. Rubber starts to smoke at about 150 degrees and smokes fully from 260.
struct TireHeat {
    float skin = 0, core = 0;
    // slip: speed of the tread over the road, m/s. hold: how much of the skid the ground really rubs, 0-1: little when it is loose or wet. seconds: how long a usual burnout (15 m/s) takes to smoke fully.
    void step(float slip, float hold, float speed, float wet, float seconds, float dt)
    {
        // How hot a skid gets: a light one rubs on a smaller patch, so it heats that patch more than its speed alone says. From a usual burnout up it goes by the speed.
        // While the tread slides, the air of driving hardly cools the patch that rubs, for it never leaves the road for long. A locked wheel always rubs the same patch: already in the numbers.
        const float x = std::clamp((slip - 1.5f) / 3, 0.f, 1.f), slides = x * x * (3 - 2 * x), y = std::clamp((slip - 12) / 8, 0.f, 1.f);
        const float rubs = slip < 15 ? std::max(slip, 15 * (1 - std::exp(-std::pow(std::max(0.f, slip) / 4.9f, 2.4f)))) : slip, air = speed * (1 - .9f * slides * (1 - y * y * (3 - 2 * y)));
        const float rate = 330 / (15 * std::clamp(seconds, .2f, 5.f));
        skin += std::min(rubs, 32.f) * std::clamp(hold, 0.f, 1.f) * rate * dt;
        const float flow = (skin - core) * (1 - std::exp(-dt / 3.5f));
        skin -= flow;
        core += flow * .12f;
        skin *= std::exp(-dt * (.02f + air * .012f + wet * 1.5f));
        core *= std::exp(-dt * (.008f + speed * .0012f + wet * .1f));
        skin = std::clamp(skin, 0.f, 420.f);
        core = std::clamp(core, 0.f, 200.f);
    }
    // How much smoke a hot tire gives by the speed it slides at, 0-1.35. Below a usual burnout less, but not next to nothing.
    static float amount(float slip) { return slip < 15 ? std::max(.1f, .7818f * std::sqrt(std::max(0.f, slip) / 15)) : std::min(1.35f, .1f + slip / 22); }
    float smoke() const { const float x = std::clamp((skin - 150) / 110, 0.f, 1.f); return x * x * (3 - 2 * x); } // 0-1
};
// Water on a tire, 0-1. Wet ground wets it. On dry ground only turning gets the water off: fast when the tread skids over the road, slowly when it rolls. Standing still it stays wet.
inline float tire_wet(float wet, float ground, float speed, float skid, float dt)
{
    if (wet < ground) return wet + (ground - wet) * (1 - std::exp(-dt * (1 + speed * .4f)));
    return std::max(ground, wet - dt * (skid * .04f + speed * .008f));
}
// How a tire holds the road. While it grips, its rubber flexes, so it moves a little sideways in a turn and a little faster or slower than the road when it pulls or brakes.
// That grows with speed: up to about 13 degrees sideways, or some 8 % plus 2 m/s along. Both use up the same grip. Only beyond that limit does the whole tread slide, and only sliding makes heat and smoke.
// Returns how much of it slides, 0-1.
inline float tire_slides(float side, float along, float speed)
{
    const float a = side / std::max(1.5f, .225f * speed), b = along / (2 + .08f * speed);
    return std::clamp((std::sqrt(a * a + b * b) - 1) / .5f, 0.f, 1.f);
}
// Tire Heat also counts the scuffing just before that: from about 10 degrees a tire is past its best grip and gets hot, 13 count fully.
inline float tire_scuffs(float side, float along, float speed)
{
    const float a = side / std::max(1.5f, .225f * speed), b = along / (2 + .08f * speed);
    return std::clamp((std::sqrt(a * a + b * b) - .8f) / .18f, 0.f, 1.f);
}
// Measures the radius: the speed of the road under the wheel divided by how fast it turns. That is only true while it rolls, and nobody says when it does. But a wheel that spins or slides
// gives another number all the time, and one that rolls always the same. So it counts once it held still for a third of a second and fits the height of the axle,
// or, where that is not known or does not fit, held still while the car got a quarter faster or slower. Where nothing at all is known of the height, two and a half seconds will do. v: speed along the wheel, only while it goes straight; 0: not now. slack: how exactly the turning is known.
// True when the size has just become known.
inline bool learn_size(Wheel& w, SpinSource& src, float v, float dt, float slack)
{
    const float t = std::abs(w.turn);
    if (v <= 0 || t < .5f || dt <= 0) { w.road = w.tread = w.steady = w.guess = 0; return false; }
    if (w.road <= 0) w.road = v, w.tread = t;
    const float pull = std::abs(v - w.road), k = 1 - std::exp(-dt / .1f); // pull: how hard it speeds up or brakes, in tenths of m/s2. A tire that pulls hard slips a little
    w.road += (v - w.road) * k;
    w.tread += (t - w.tread) * k;
    const float q = w.road / w.tread;
    if (!(q > .06f && q < 1.6f)) { w.steady = w.guess = 0; return false; }
    if (w.guess > 0 && std::abs(q / w.guess - 1) < slack) {
        w.steady += dt;
        w.slow = std::min(w.slow, v);
        w.fast = std::max(w.fast, v);
        w.guess += (q - w.guess) * std::min(1.f, dt * 2);
    } else w.guess = q, w.steady = 0, w.slow = w.fast = v;
    const float before = w.radius;
    const bool varied = w.fast > w.slow * 1.25f, fits = w.hub > 0 && std::abs(q / w.hub - 1) < .2f, sure = pull < .3f && (w.steady > .33f && (fits || varied) || (w.hub <= 0 && w.steady > 2.5f));
    if (w.radius <= 0) {
        if (!sure) return false;
        w.radius = w.guess;
        w.from = 1;
    } else if (std::abs(q / w.radius - 1) < .06f) { if (w.from != 3 && pull < .3f) w.radius += (q - w.radius) * std::min(1.f, dt * .3f); w.odd = 0; }
    else if (sure && (w.odd += dt) > 3) { w.radius = w.guess; w.from = 1; w.odd = 0; w.judged = false; } // learned while it was slipping, or the tire is flat now: start over
    if (varied && sure && !w.judged) { w.judged = true; if (w.hub > 0) (fits ? src.right : src.wrong)++; }  // only a size that was proven without the height says whether heights can be trusted
    return before <= 0;
}
// Wheels of one vehicle whose axles are equally high have the same size: what one of them has learned is true for the others.
inline void share_size(Wheel* w, int n)
{
    for (int i = 0; i < n; i++) if (w[i].from == 1 && w[i].hub > 0 && std::abs(w[i].radius / w[i].hub - 1) < .15f)
        for (int k = 0; k < n; k++) if (w[k].radius <= 0 && w[k].hub > 0 && std::abs(w[k].hub / w[i].hub - 1) < .05f) w[k].radius = w[i].radius, w[k].from = 2;
}
// Height of the axle over the road for a wheel that leans, as a share of its radius, and how far beside the axle it stands then (also a share). lean: sine of the angle, above 0 to the right.
inline float axle_share(float upright) { return .28f + .72f * upright; }
inline float beside_axle(float lean) { return -.72f * lean; }
// Speed of the tread over the road, m/s, above 0 when it spins forward. v: speed of the wheel over the road. With the size known that is simple. Else only what no size could explain is a skid:
// a wheel that spins while the car stands, or one that is locked while it moves, does so whatever its size.
inline float tread_over_road(const Wheel& w, const SpinSource& src, float v)
{
    const auto at = [&](float r) { return -w.turn * r - v; };
    const bool proven = src.heights();
    float lo, hi;
    if (w.radius > 0) lo = w.radius * (.72f + .28f * w.upright), hi = w.radius * 1.005f;       // a leaning tire rolls on its shoulder, where it is smaller
    else if (w.hub > 0 && (proven || std::abs(v) < 3 || w.steady < .15f)) lo = w.hub * (proven ? .8f : .75f), hi = w.hub * (proven ? 1.25f : 1.3f); // a height that was never proven gives way to a wheel that turns as steadily as only a rolling one does
    else if (w.spun) lo = .2f, hi = 1.5f;
    else lo = .08f, hi = 1.5f;
    const float a = at(lo), b = at(hi);
    if ((a <= 0 && b >= 0) || (a >= 0 && b <= 0)) return 0;
    if (w.radius > 0) return std::abs(a) < std::abs(b) ? a : b;
    const float rolls = std::abs(w.turn) > .01f ? -v / w.turn : 9; // the radius it would have if it rolled
    const float soft = proven ? .15f : .4f, sure = rolls < 0 || std::abs(v) < .5f ? 1 : rolls < lo ? (lo - rolls) / (soft * lo) : (rolls / hi - 1) / soft;
    return at(w.size()) * std::clamp(sure, 0.f, 1.f);
}
// ---- How much of the tire rubs the road.
// The game's functions do not tell the width of a tire, and nothing that was measured gives it away. So it is estimated from what is known for certain: what kind of vehicle the game says it is,
// the radius of the wheel, the size of the model, how many wheels it has and its weight. The numbers behind it, for a normal car: a 205 mm wide tire, 15 cm of it on the road, a quarter of 1.5 tons on it.
struct Make { bool bike = false, bicycle = false, quad = false; int kind = -1; float weight = 0, width = 1.9f, length = 4.6f; int wheels = 4; bool plane = false, heli = false; }; // kind: the game's class of the vehicle. weight: as the game gives it, 0 not known
// Trucks, buses and their trailers: long, on big wheels, and of such a class or that heavy.
inline bool heavy(const Make& m) { return !m.bike && !m.bicycle && !m.quad && (m.length > 6.4f || (m.length > 5.4f && (m.kind == 10 || m.kind == 17 || m.kind == 18 || m.kind == 19 || m.kind == 20 || m.wheels > 4)) || m.weight > 5000); }
inline float eased(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
inline Patch tire_patch(const Make& m, float radius, int wheel)
{
    const auto between = [](Patch a, Patch b, float k) { return Patch{a.wide + (b.wide - a.wide) * k, a.length + (b.length - a.length) * k, a.load + (b.load - a.load) * k, 1}; };
    const bool truck = heavy(m); const float r = radius > 0 ? radius : m.bike ? .3f : m.bicycle ? .34f : truck ? .5f : .34f;
    Patch p;
    if (m.bicycle) p = {.2f, .6f, .06f};                                                              // 2 cm of the tire on the road, 45 kg
    else if (m.bike) { p = between({.25f, .6f, .2f}, {.45f, .8f, .42f}, eased(.23f, .29f, r)); if (wheel < 2) p.wide *= .8f, p.load *= .85f; } // scooter: 4.5 cm, 95 kg. Motorbike: 8 cm, 140 kg, the front tire is narrower
    else if (m.quad) p = {.8f, .8f, .4f};                                                             // fat and soft, but only 80 kg on each
    else if (r < .28f) p = between({.6f, .6f, .3f}, {}, eased(.17f, .28f, r));                        // karts, mowers, old small cars
    else if (truck && r > .4f) { const float k = eased(.4f, .47f, r); p = between({}, {1.4f, 1.5f, 2.1f}, k); if (wheel > 1) p.wide *= 1 + k, p.load *= 1 + k; } // 25 cm, two tons and more. Behind the front axle they come in twins, and those count as two
    else if (r > .42f) { const float k = std::min((r - .42f) / .4f, 1.f); p = {1 + 1.2f * k, 1 + .8f * k, 1 + 1.3f * k}; } // tractors, monster trucks
    p.size = 1 + (r / .34f - 1) * (1 - eased(.24f, .3f, r) * (1 - eased(.42f, .5f, r)));             // any usual car wheel counts as 1: cars look the same as ever
    return p;
}
struct Slip { float amount = 0, speed = 0; int way = 0; float scuff = 0, rub = 0; void none() { amount = scuff = 0; } }; // 0-1; tread over the road in m/s; way: 1 spins forward, -1 backward, 0 not known
// rot: angles of the wheel's bone, null if not known. vel: of the car at this wheel. burn, gas: only used while the turning cannot be measured.
// rate: turning speed from the game's own record in rad/s, above 0 rolls forward, null if not known. It is exact, so it goes before what the angles say.
// Can a real wheel turn like that? The game keeps numbers in cars it no longer moves: they stay the same to the last digit, or jump about. A real wheel does neither:
// something heavy turns, so its speed changes a little all the time and never by leaps. A car that stands still has to show that first, for it has nothing else to prove its wheelspin with.
// speed: of the car. burn: the game itself says burnout; a rev limiter may then hold the speed exactly. dt: game time, so slow motion changes nothing. Call once per frame, after wheel_slip.
inline bool wheel_believed(Wheel& w, float speed, bool burn, float dt)
{
    if (dt > 0) {
        const float leap = std::abs(w.turn - w.before);
        w.held = std::abs(w.turn) > 1 && leap == 0 ? w.held + dt : 0;
        if (leap > 2 + 400 * dt) w.settled = -.1f;
        else if (leap > 0 || burn) w.settled = std::min(w.settled + dt, 1.f);
        else if (w.held > .1f) w.settled = std::min(w.settled, 0.f);
        w.before = w.turn;
    }
    if (!burn && w.held > .3f) return false;
    return speed >= 3 || std::abs(w.turn) < 1 || w.settled >= (burn ? 0.f : .1f);
}
// The front tire of something on two wheels. No engine drives it, so it can never turn faster than the road passes under it: what looks like that is the bike leaning, a bump or a small error in its size.
// It smokes when the brake makes it turn clearly slower. Sideways it holds more than a car tire, for it leans into the turn, and pushes a little in every fast one: only a clear slide that lasts counts, as in a fall.
struct FrontTire { float slides = 0, scuffs = 0; };
inline FrontTire front_tire(Wheel& w, float side, float tread, float speed, float dt)
{
    const float lean = std::sqrt(std::max(0.f, 1 - w.upright * w.upright)), brakes = std::max(0.f, -tread) / (2 + .08f * speed), a = side / std::max(2.2f, (.30f + .12f * lean) * speed);
    w.slid = a > 1 ? std::min(w.slid + dt, 1.f) : std::max(0.f, w.slid - 2 * dt);
    const float falls = std::clamp((w.slid - .2f) / .15f, 0.f, 1.f), both = std::sqrt(a * a + brakes * brakes);
    FrontTire r;
    r.slides = std::max(std::clamp((brakes - 1) / .5f, 0.f, 1.f), falls * .5f * std::clamp((both - 1) / .5f, 0.f, 1.f));
    r.scuffs = std::max(std::clamp((brakes - .8f) / .18f, 0.f, 1.f), falls * .5f);
    return r;
}
// Traffic is moved along by a simpler way than the own car. Its wheels then do not touch the road for real: the game turns front and rear alike, to the last digit, and that speed runs behind
// the car's when it brakes or drives off. It says nothing about the grip. Tires that really spin or lock never turn exactly like the ones on the other axle.
inline bool carried_along(float front, float rear, float size_front, float size_rear)
{
    const auto same = [](float a, float b) { return std::abs(a - b) <= .003f * std::max(std::abs(a), std::abs(b)); };
    return std::abs(front) > .5f && std::abs(rear) > .5f && (same(front, rear) || same(front * size_front, rear * size_rear));
}
inline Slip wheel_slip(Wheel& w, SpinSource& src, const V* rot, V right, V fwd, V vel, bool front, bool burn, float gas, float dt, const float* rate = nullptr)
{
    bool read = false;
    if (rot && dt > 1e-4f) {
        V n[3];
        if (w.way != src.which) { w.way = src.which; w.had = false; } // asked in another way now: nothing measured before counts
        euler_axes(*rot, n, src.unit());
        if (w.had) {
            V s{}; // how far the wheel turned since the last frame, from its old and new directions
            float tr = 0;
            for (int i = 0; i < 3; i++) { s = s + cross(w.a[i], n[i]) * .5f; tr += dot(w.a[i], n[i]); }
            float an = std::atan2(dot(s, right), (tr - 1) * .5f);
            an += 6.28318531f * std::round((w.turn * dt - an) / 6.28318531f); // more than half a turn per frame: the one closest to how it turned before
            w.turn = std::clamp(an / dt, -500.f, 500.f);
            read = true;
        } else w.turn = -dot(vel, fwd) / w.size();
        for (int i = 0; i < 3; i++) w.a[i] = n[i];
        w.had = true;
    } else w.had = false;
    if (read && src.good) { // a steered wheel rolls where it points
        V x = dot(w.a[0], right) < 0 ? w.a[0] * -1.f : w.a[0];
        if (dot(x, right) > .5f) { x.z = 0; right = x * (1 / len(x)); fwd = {-right.y, right.x, 0}; }
    }
    const bool steered = read && src.good, angles = read;
    if (angles && !src.good && std::abs(dot(vel, fwd)) > 2.5f && std::abs(dot(vel, fwd)) < 25 && std::abs(dot(vel, right)) < .6f && !burn) { // proven once is enough: later a mismatch means that the tires skid
        const float q = -dot(vel, fwd) / (std::abs(w.turn) > .01f ? w.turn : .01f);
        const float size = w.radius > 0 ? w.radius : w.hub; // while nothing is known of the size, a usual one speaks for this way of asking, an unusual one neither for nor against it
        src.score += size > 0 ? (std::abs(q / size - 1) < .3f ? 1 : -1) : q > .2f && q < .75f ? 1 : q > .06f && q < 1.6f ? 0 : -1;
        if (src.score >= 24) src.good = true;
        if (src.score <= -24) { src.score = 0; src.which++; src.tried++; }
    }
    if (rate) { w.turn = std::clamp(-*rate, -500.f, 500.f); read = true; }
    bool known = rate || (read && src.good);
    const float vl = dot(vel, fwd), v = std::sqrt(vel.x * vel.x + vel.y * vel.y);
    float la = std::abs(dot(vel, right));
    // Angles tell the turning only while it is less than half a turn from one frame to the next.
    // Turned that far, a wheel of unknown size looks just like one that stands still or turns the other way. Nothing is made of that.
    if (!rate && known && w.radius <= 0 && w.hub <= 0 && std::abs(vl) * dt > .42f) known = w.had = false, w.road = 0;
    if (known) learn_size(w, src, !w.up && std::abs(vl) > 2.5f && std::abs(vl) < 70 && la < .6f && !burn && w.turn * vl < 0 && (rate || std::abs(w.turn) * dt < 2.6f) ? std::abs(vl) : 0, dt, rate ? .025f : .05f);
    // Without knowing where a front wheel points, or anything of the turning, sideways motion alone proves a skid only beyond any steering angle (40 degrees). Less is not guessed at.
    if (!known || (front && !steered)) la = v * std::sin(std::max(0.f, std::atan2(la, std::abs(vl)) - .7f));
    if (v < 3) la = 0;
    w.side += (la - w.side) * (1 - std::exp(-dt / .03f)); // a kerb or a bump is no slide
    la = w.side;
    Slip r;
    if (known) {
        if (std::abs(vl) < 1.5f && std::abs(w.turn) > 12) w.spun = true;
        else if (w.steady > .2f || std::abs(w.turn) < 3) w.spun = false;
        if (std::abs(vl) > 2.5f && std::abs(w.turn) * w.size() > .5f * std::abs(vl)) w.rolled = true;
        w.lon += ((w.carried || (std::abs(w.turn) < .5f && w.untold) ? 0 : tread_over_road(w, src, vl)) - w.lon) * (1 - std::exp(-dt / .06f));
        const float o = std::abs(w.lon);
        const FrontTire f = w.free ? front_tire(w, la, w.lon, v, dt) : FrontTire{};
        r.amount = w.free ? f.slides : tire_slides(la, o, v);
        r.way = o > 2 ? (w.lon > 0 ? 1 : -1) : 0;
        w.slip += (r.amount * std::sqrt(la * la + o * o) - w.slip) * (1 - std::exp(-dt * 8));
        r.scuff = w.free ? f.scuffs : tire_scuffs(la, o, v);
        w.rub += (r.scuff * std::sqrt(la * la + o * o) - w.rub) * (1 - std::exp(-dt * 8));
        r.rub = w.rub;
    } else {
        w.lon = 0;
        const float dl = w.free ? front_tire(w, la, 0, v, dt).slides : tire_slides(la, 0, v), b = burn && !front ? std::clamp(1 - (v - 2) / 5, 0.f, 1.f) : 0; // nothing known yet: a car that drives off is no longer doing a burnout
        r.amount = std::max(dl, b);
        const float to = r.amount <= 0 ? 0 : b > dl ? 5 + 20 * gas : la + (burn ? gas * 9 : 0); // an estimate
        w.slip += (to - w.slip) * (1 - std::exp(-dt * (to > w.slip ? 2.2f : 3.5f)));
    }
    r.speed = w.slip;
    return r;
}
}
