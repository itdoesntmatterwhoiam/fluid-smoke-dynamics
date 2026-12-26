// The flicker during burnouts: uneven looks at the wheels, 12 to 60 a second, with wrong and missing readings, sources that change and a burnout flag that comes and goes.
// Build with VER = path of the version's src folder, and NEWV=1 for versions with Steering, Weight and Rubber.
#define NEWV
#include "../src/wheels.hpp"
#include <cstdio>
#include <functional>
#include <random>
#include <cstring>
using namespace smoke;
static V bone_(float heading, double turned) { const float c = float(std::cos(turned)), s = float(std::sin(turned)); const V R{std::cos(heading), std::sin(heading), 0}, F0{-std::sin(heading), std::cos(heading), 0}, up{0, 0, 1}, F = F0 * c + up * s, U = up * c - F0 * s; return {std::asin(std::clamp(F.z, -1.f, 1.f)), std::atan2(-R.z, U.z), std::atan2(-F.x, F.y)}; }
enum How { RECORD, BONE, SWITCHING, NOTHING }; enum Bad { CLEAN, WRONG, MISSING, FLAG };
struct Res { double drops = 0, rough = 0, mean = 0, low = 0; int n = 0; };
// what: 0 burnout, 1 donut, 2 drift. rough: mean change of the smoke from one picture (60 a second) to the next, as a share of the usual smoke, per second. drops: times the skid fell to under a third and came back
static Res run(int what, float tps, bool uneven, How how, Bad bad, bool heat, int seed)
{
    std::mt19937 g(seed); std::uniform_real_distribution<float> u(0, 1); SpinSource src; src.good = true; src.which = 2; Wheel w; w.radius = .34f; w.from = 1; Res o; double t = 0, an = 0; float yaw = .3f, gate = 0, last = -1, was = 0; bool down = false; int k = 0;
#ifdef NEWV
    Rubber rb;
#else
    TireHeat h; float time = 0;
#endif
    float out = 0; float late = 1 / tps; const float v = what == 0 ? 0 : what == 1 ? 5.f : 14.f, body = what == 0 ? 0 : what == 1 ? .5f : -.55f, tr = what == 1 ? 1.8f : 0, spin = what == 1 ? 16.f : 20.f;
    while (t < 14) {
        const float dt = uneven ? (.55f + .9f * u(g)) / tps : 1 / tps; t += dt; k++; yaw += tr * dt; const V fw{-std::sin(yaw), std::cos(yaw), 0}, ri{fw.y, -fw.x, 0}, vel = fw * (v * std::cos(body)) + ri * (v * std::sin(body));
        const float tread = spin * eased(0, 1.f, float(t)) * (1 + .06f * std::sin(float(t) * 9)) + v * std::cos(body) * (1 - eased(0, 1.f, float(t))), rate = tread / .34f; an -= rate * dt; V e = bone_(yaw, an); float rr = rate; const bool hit = bad != CLEAN && t > 5 && u(g) < .06f * 60 / tps * .25f; // about one bad reading a second
        const V* pe = &e; const float* pr = &rr; if (hit && bad == WRONG) { rr = u(g) < .5f ? 0 : rate * 3; e = bone_(yaw, an + 6.28f * u(g)); } if (hit && bad == MISSING) pe = nullptr, pr = nullptr;
        if (how == BONE) pr = nullptr; if (how == NOTHING) pe = nullptr, pr = nullptr; if (how == SWITCHING && int(t * 1.7f) & 1) pr = nullptr; if (pr) pe = nullptr;
        bool burn = what == 0; if (bad == FLAG && burn && t > 5) burn = int(t * 7) % 3 != 0;
        Slip q = wheel_slip(w, src, pe, ri, fw, vel, false, burn, .8f, std::min(dt, .1f), pr);
#ifdef GATED
        q = settle(w, q, v, burn, std::min(dt, .1f));
#else
        if (!wheel_believed(w, v, burn, std::min(dt, .1f))) q = {};
#endif
        for (float left = dt; left > 1e-6f;) { const float d = std::min(left, 1 / 60.f); left -= d;
#ifdef NEWV
            Rubber::In x; x.slides = q.amount; x.speed = q.speed; x.scuffs = q.scuff; x.rub = q.rub; x.road = v; x.heat = heat; rb.step(x, d); out = rb.out;
#else
            float G = q.amount, sp = q.speed; if (heat && q.scuff > G) G = q.scuff, sp = std::max(sp, q.rub); if (G > .02f) time = std::min(1.f, time + d * (.45f + .55f * G) / 1.8f); else time = std::max(0.f, time - d * .8f); h.step(G > .02f ? sp * G : 0, 1, v, 0, 1.8f, d); float z = std::clamp((time - .05f) / .95f, 0.f, 1.f); z = heat ? h.smoke() : z * z * (3 - 2 * z);
            const float to = G > .02f ? G * std::pow(z, 1.25f) * (heat ? TireHeat::amount(sp) : std::clamp(.45f + sp / 33, .45f, 1.35f)) : 0; out += (to - out) * (1 - std::exp(-d / (to > out ? .55f : .33f))); if (out < .004f && to <= 0) out = 0; if (to <= 0) out = std::max(0.f, out - d * .12f);
#endif
            if (t > 6) { if (last >= 0) o.rough += std::abs(out - last); last = out; o.mean += out; o.n++; o.low = o.n == 1 ? out : std::min<double>(o.low, out); }
        }
        if (t > 6) { if (q.amount < .3f) down = true; else if (down) down = false, o.drops++; }
    }
    o.mean /= o.n; o.rough = o.mean > .001 ? o.rough / (o.n / 60.) / o.mean : 0; return o;
}
static int bad_ = 0;
static void check(bool ok, const char* what, float tps, double is) { if (!ok) bad_++, printf("FAILED %s at %.0f ticks: %.2f\n", what, tps, is); }
// what: 0 a burnout of 6 s whose gas goes off, 1 a chirp of 0.35 s on warm tires, 2 brakes that lock for a second and let go
static void quick(int bone, int what, float tps) { const char* n[] = {"gas off", "chirp", "brakes lock"};
    { SpinSource src; src.good = true; src.which = 2; Wheel w; w.radius = .34f; w.from = 1; w.settled = 1; Rubber rb; rb.h.skin = what ? 200.f : 0.f; rb.h.core = what ? 90.f : 0.f; double t = 0, an = 0; const float end = what == 0 ? 6.f : what == 1 ? 2.35f : 3.f; float peak = 0, begin = -1, gone = -1; int k = 0;
        while (t < end + 2) { const float dt = (k++ % 2 ? 1.3f : .7f) / tps; t += dt; const float v = what == 2 ? 18.f : 0; const bool on = what == 0 ? t < end : t > 2 && t < end; float rate = what == 2 ? (on ? 0 : v / .34f) : on ? 55 : 0; if (what == 0) rate *= eased(0, 1, float(t)); if (what == 1 && !on) rate = t > end ? std::max(0.f, 55 - float(t - end) * 500) : 0; rate *= 1 + .02f * std::sin(float(t) * 11); an -= rate * dt; V e = bone_(0, an);
            Slip q = wheel_slip(w, src, bone ? &e : nullptr, {1, 0, 0}, {0, 1, 0}, {0, v, 0}, false, false, .8f, std::min(dt, .1f), bone ? nullptr : &rate); if (!wheel_believed(w, v, false, std::min(dt, .1f))) q = {};
            for (float left = dt; left > 1e-6f;) { const float d = std::min(left, 1 / 60.f); left -= d; Rubber::In x; x.slides = q.amount; x.speed = q.speed; x.scuffs = q.scuff; x.rub = q.rub; x.road = v; rb.step(x, d); peak = std::max(peak, rb.out); if (begin < 0 && what && t > 2 && rb.out > .05f) begin = float(t - 2); if (t > end && rb.out > .05f) gone = float(t - left - end); } }
    if (what == 0) check(peak > .85f && gone > 0 && gone < .56f, bone ? "gas off, bone" : "gas off, record", tps, gone);
    if (what == 2) check(peak > .3f && gone > 0 && gone < (bone && tps < 25 ? 1.f : .4f), bone ? "brakes lock, bone" : "brakes lock, record", tps, gone);
    if (what == 1 && !bone) check(peak > .03f && peak < .2f && gone < .4f, n[1], tps, peak);
} }
int main() {
    double worst = 0;
    for (int heat = 0; heat < 2; heat++) for (int w = 0; w < 3; w++) for (int h = 0; h < 4; h++) for (int b = 0; b < 4; b++) { if ((b == FLAG && w) || (h == NOTHING && (b == WRONG || b == MISSING || w))) continue; double at60 = 0;
        for (float f : {60.f, 30.f, 20.f, 16.f, 12.f}) { Res s; for (int i = 0; i < 6; i++) { const Res r = run(w, f, true, How(h), Bad(b), heat, 10 + i); s.rough += r.rough / 6; s.mean += r.mean / 6; } worst = std::max(worst, s.rough); if (f == 60) at60 = s.mean; char n[80]; snprintf(n, 80, "smoke jumps: case %d%d%d%d", heat, w, h, b); check(s.rough < (f < 14 ? .35 : .2), n, f, s.rough); snprintf(n, 80, "as much smoke as at 60: case %d%d%d%d", heat, w, h, b); check(std::abs(s.mean / at60 - 1) < .08, n, f, s.mean / at60); } }
    for (int bone = 0; bone < 2; bone++) for (int what = 0; what < 3; what++) for (float f : {12.f, 16.f, 20.f, 30.f, 60.f}) quick(bone, what, f);
    printf("worst jump %.2f a second\n%s\n", worst, bad_ ? "FAILED" : "ALL GOOD"); return bad_ != 0;
}
