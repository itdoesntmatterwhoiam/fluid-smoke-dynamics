// The game's two lists of lights, as the recording of 2026-12-25 showed them (light_recorder_2/drive_2026-12-25). Only reads.
//   short list   80 bytes a light, at the very start of a block of private memory, after a header of changing length
//   long list    128 bytes a light, in rows inside one block of shared ("mapped") memory
// Reading goes through ReadProcessMemory on the own process: memory that is gone by then answers "no" instead of raising a fault in the game.
#pragma once
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
namespace lists {
constexpr size_t PAGE = 4096, PIECE = size_t(4) << 20, HEADER = 1024, SHORT = 80, LONG = 128, HEAD_BYTES = 32768, MOST = 1500;
struct Region { uint64_t at, size; bool mapped; uint64_t program = 0; }; // program: start of the program file whose data this is, 0 for other memory
struct Own { uint64_t at, size; }; inline Own own[32]; inline std::atomic<int> owns{0};       // the recorder's own memory holds copies of the lists and must not be found
inline uint8_t* mine(size_t n) { void* p = VirtualAlloc(nullptr, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (p) { const int i = owns; own[i] = {(uint64_t)p, n}; owns = i + 1; } return (uint8_t*)p; }
inline bool is_mine(uint64_t a, uint64_t n) { for (int i = 0; i < owns; i++) if (a < own[i].at + own[i].size && own[i].at < a + n) return true; return false; }
inline bool take(void* to, uint64_t from, size_t n) { SIZE_T k = 0; return ReadProcessMemory(GetCurrentProcess(), (void*)from, to, n, &k) && k == n; }

// Every condition is written so that a "not a number" fails it.
inline bool place_ok(const float* f) { return std::abs(f[0]) < 30000 && std::abs(f[1]) < 30000 && std::abs(f[2]) < 5000 && std::abs(f[0]) + std::abs(f[1]) > 1; }
inline bool direction_ok(const float* f) { const float d = f[0] * f[0] + f[1] * f[1] + f[2] * f[2]; return d > .98f && d < 1.02f; }
inline bool short_ok(const uint8_t* p) {
    float f[20]; uint32_t u[20]; memcpy(f, p, SHORT); memcpy(u, p, SHORT);
    return f[7] == 1.f && !u[17] && !u[18] && !u[19] && place_ok(f) && direction_ok(f + 4) && f[8] > 0 && f[8] < 100 && f[10] >= 0 && f[10] < 1e7f && f[11] > 0 && f[11] < 10 && f[12] > 0 && f[12] < 5000 && std::abs(f[15]) < 1.001f && std::abs(f[16]) < 1.001f;
}
inline bool long_ok(const uint8_t* p) {
    uint32_t u[32]; memcpy(u, p + 64, 8); if (u[1] != 0xffffffffu || !u[0] || u[0] > 0xffff) return false; float f[32]; memcpy(f, p, LONG);
    return f[7] == 0 && place_ok(f) && direction_ok(f + 4) && f[8] >= 0 && f[9] >= 0 && f[10] >= 0 && f[8] < 100 && f[9] < 100 && f[10] < 100 && f[8] + f[9] + f[10] > 0 && f[11] > 0 && f[11] < 1e7f && std::abs(f[21]) < 1.001f;
}
// The row of the short list in the first bytes of a block: where it starts and how many lights follow each other.
inline int short_row(const uint8_t* p, size_t n, size_t& first) {
    for (size_t o = 0; o < HEADER && o + SHORT <= n; o += 16) if (short_ok(p + o)) { int k = 1; while (o + (k + 1) * SHORT <= n && short_ok(p + o + k * SHORT)) k++; if (k > 1) { first = o; return k; } } return 0;
}
inline std::vector<Region> regions(HMODULE self) {
    std::vector<Region> v; MEMORY_BASIC_INFORMATION m; uint64_t at = 0x10000;
    while (VirtualQuery((void*)at, &m, sizeof m)) { const uint64_t a = (uint64_t)m.BaseAddress; at = a + m.RegionSize; if (m.State == MEM_COMMIT && m.Protect == PAGE_READWRITE && m.AllocationBase != self && !is_mine(a, m.RegionSize)) v.push_back({a, m.RegionSize, m.Type == MEM_MAPPED, m.Type == MEM_IMAGE ? (uint64_t)m.AllocationBase : 0}); }
    return v;
}
// Calls each(address, bytes) for the stretches of a region that are in RAM. Others are never read, that would load them.
template <class F> void in_ram(const Region& r, uint64_t bytes, F each) {
    thread_local std::vector<PSAPI_WORKING_SET_EX_INFORMATION> w(1024); uint64_t start = 0, len = 0; auto flush = [&] { if (len) each(start, len); len = 0; };
    for (uint64_t o = 0; o < bytes; o += w.size() * PAGE) { const size_t n = (size_t)std::min<uint64_t>(w.size(), (bytes - o + PAGE - 1) / PAGE); for (size_t i = 0; i < n; i++) w[i].VirtualAddress = (void*)(r.at + o + i * PAGE); if (!QueryWorkingSetEx(GetCurrentProcess(), w.data(), DWORD(n * sizeof w[0]))) return flush();
        for (size_t i = 0; i < n; i++) if (w[i].VirtualAttributes.Valid) { if (!len) start = r.at + o + i * PAGE; len += PAGE; } else flush(); }
    flush();
}
inline std::atomic<bool> stop{false};
// Goes through a region and calls hit(address, bytes of the record) for each light. Returns the bytes read. "buffer" holds PIECE + PAGE bytes of own memory.
template <class F> uint64_t scan(const Region& r, uint8_t* buffer, bool long_too, bool short_too, F hit) {
    uint64_t sum = 0; in_ram(r, r.size, [&](uint64_t a, uint64_t n) { for (uint64_t o = 0; o < n && !stop; o += PIECE) {
        const size_t want = (size_t)std::min<uint64_t>(PIECE + LONG, n - o); if (!take(buffer, a + o, want)) continue; sum += std::min<size_t>(want, PIECE); memset(buffer + want, 0, LONG); // a record cut off at the end of what is in RAM is no record
        for (size_t i = 0; i + 16 <= want && i < PIECE; i += 16) { const uint8_t* p = buffer + i; if (long_too && *(const uint32_t*)(p + 68) == 0xffffffffu && i + LONG <= want && long_ok(p)) hit(a + o + i, p, true); else if (short_too && *(const uint32_t*)(p + 28) == 0x3f800000u && i + SHORT <= want && short_ok(p)) hit(a + o + i, p, false); }
        SwitchToThread(); } });
    return sum;
}
}
