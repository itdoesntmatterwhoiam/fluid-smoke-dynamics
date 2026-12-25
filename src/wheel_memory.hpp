// Reads the game's own record of each wheel. It never writes anything.
// Where the records are comes from VISE's reference for game build 1.0.2.1 (ecs-components-1.0.2.1.json, C32) and from VISE's menu, which uses the same three functions.
// Used only when the game is exactly that build and the functions start with the expected bytes. Every wheel has to name the vehicle it was found on as its owner.
// Which number in the record is the turning speed is not documented: SpinFinder in wheels.hpp finds it out by watching wheels roll.
#pragma once
#include <windows.h>
#include <atomic>
#include <cstring>
#include <vise_game.hpp>
#include "wheels.hpp"
namespace smoke {
class WheelMemory {
    static constexpr uintptr_t RESOLVE = 0x00D35050, COMPONENT = 0x0515D910, WHEEL = 0x0552ACC0;
    static constexpr DWORD STAMP = 0x6AF783D4, SIZE = 0x0B06D000;
    std::atomic<uintptr_t> base{0};
    std::atomic<bool> looked{false};
    uintptr_t seen[256]{}; // pages already known to be readable, forgotten every frame

    static bool build_matches(const uint8_t* p, size_t readable)
    {
        if (readable < 0x1000) return false;
        const auto* d = (const IMAGE_DOS_HEADER*)p;
        if (d->e_magic != IMAGE_DOS_SIGNATURE || d->e_lfanew < 64 || d->e_lfanew > 0xE00) return false;
        const auto* n = (const IMAGE_NT_HEADERS64*)(p + d->e_lfanew);
        return n->Signature == IMAGE_NT_SIGNATURE && n->FileHeader.TimeDateStamp == STAMP && n->OptionalHeader.SizeOfImage == SIZE;
    }
    // Asking Windows about a piece of memory (VirtualQuery) takes the longer the bigger the block around it is: 5 ms in a block of 2 GB, and the game has such blocks.
    // So one byte of the page is copied by Windows instead, which fails without harm where nothing can be read, and takes the same short time everywhere.
    static bool probe(uintptr_t a) { uint8_t x; SIZE_T n = 0; return ReadProcessMemory(GetCurrentProcess(), (void*)a, &x, 1, &n) && n == 1; }
    static bool sane(uintptr_t a, size_t n) { return a >= 0x10000 && a <= 0x7FFFFFFEFFFF - n; }
    bool readable(uintptr_t a, size_t n)
    {
        if (!sane(a, n)) return false;
        for (uintptr_t p = a >> 12; p <= (a + n - 1) >> 12; p++) {
            uintptr_t& s = seen[p % 256];
            if (s == p) continue;
            if (!probe(p << 12)) return false;
            s = p;
        }
        return true;
    }
    static bool copy(void* to, uintptr_t from, size_t n) noexcept
    {
        __try { memcpy(to, (void*)from, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }
    static uintptr_t call_resolve(uintptr_t f, const vise::NativeHandle* h) noexcept
    {
        __try { return ((uintptr_t(*)(const vise::NativeHandle*))f)(h); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    }
    static uintptr_t call_component(uintptr_t f, uint32_t id) noexcept
    {
        __try { return ((uintptr_t(*)(uint32_t))f)(id); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    }
    static uintptr_t call_wheel(uintptr_t f, uintptr_t c, uint32_t id) noexcept
    {
        __try { return ((uintptr_t(*)(void*, uint32_t))f)((void*)c, id); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    }
    static bool starts_with(uintptr_t at, std::initializer_list<uint8_t> want)
    {
        uint8_t b[16];
        return probe(at) && probe(at + want.size() - 1) && copy(b, at, want.size()) && std::equal(want.begin(), want.end(), b);
    }

public:
    // Looks for the game in memory. That can take most of a second, so it belongs on a thread of its own; ready() tells when it is done.
    bool ready() const { return looked; }
    // True when the records can be read on this game.
    bool open()
    {
        if (looked) return base != 0;
        uintptr_t base = 0; // told to the others only once it is certain
        const auto own = (uintptr_t)GetModuleHandleW(nullptr);
        if (build_matches((uint8_t*)own, 0x1000)) base = own;
        else { // a launcher may map the game beside its own program
            MEMORY_BASIC_INFORMATION m;
            for (uintptr_t a = 0x10000; !base && VirtualQuery((void*)a, &m, sizeof m); a = (uintptr_t)m.BaseAddress + m.RegionSize)
                if (m.State == MEM_COMMIT && m.AllocationBase == m.BaseAddress && m.RegionSize >= 0x1000 && probe((uintptr_t)m.BaseAddress)) {
                    alignas(16) uint8_t head[0x1000];
                    if (copy(head, (uintptr_t)m.BaseAddress, sizeof head) && build_matches(head, sizeof head)) base = (uintptr_t)m.BaseAddress;
                }
        }
        if (base && !(starts_with(base + RESOLVE, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x76, 0x22, 0x70, 0xFF, 0x48, 0x85}) &&
                      starts_with(base + COMPONENT, {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x04, 0x00}) &&
                      starts_with(base + WHEEL, {0x41, 0x89, 0xD0, 0x41, 0x8D, 0x40, 0xE2, 0x83, 0xF8, 0x15, 0x77, 0x21}))) base = 0;
        this->base = base;
        looked = true;
        return base != 0;
    }
    void new_frame() { memset(seen, 0, sizeof seen); }
    // The records of the wheels in the order lf, rf, lr, rr, lm1, rm1 ...; 0 where there is none. Returns how many were found.
    int wheels(const vise::NativeHandle& vehicle, uintptr_t (&out)[10])
    {
        for (auto& o : out) o = 0;
        if (!looked || !base) return 0;
        alignas(16) vise::NativeHandle h = vehicle;
        const uintptr_t v = call_resolve(base + RESOLVE, &h);
        uint32_t id = 0, count = 0;
        if (!v || !readable(v, 0xA0) || !copy(&id, v + 0x9C, 4) || !id) return 0;
        const uintptr_t c = call_component(base + COMPONENT, id);
        if (!c || !readable(c, 0xE0) || !copy(&count, c + 0x94, 4) || count < 1 || count > 22) return 0;
        int n = 0;
        for (uint32_t i = 0; i < 10; i++) {
            const uintptr_t w = call_wheel(base + WHEEL, c, 30 + i);
            uintptr_t owner = 0;
            if (!w || std::find(out, out + i, w) != out + i || !readable(w, SpinFinder::BYTES) || !copy(&owner, w + 0x1160, 8) || owner != v) continue;
            out[i] = w;
            n++;
        }
        return n;
    }
    bool number(uintptr_t wheel, int field, float& out) { return wheel && readable(wheel + field * 4, 4) && copy(&out, wheel + field * 4, 4) && std::isfinite(out); }
    bool record(uintptr_t wheel, float* out) { return wheel && readable(wheel, SpinFinder::BYTES) && copy(out, wheel, SpinFinder::BYTES); }
};
}
