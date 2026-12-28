// The way into every frame the game draws, for between.h. Taken from ViceUnleashed's air camera (plugin/flight,
// MIT, Claus), where it has been in use: the camera manager hands its finished frame to one function, and its call to
// that function is led through here first. The frame is the manager's own copy, made afresh each time, so nothing adds up.
// Another mod's hook on the same call or function works as before: whoever comes second passes the frame on to the first.
//
// Known in game build 1.0.2.1 only, and the bytes are checked first. Where they differ nothing is changed.
// Out of the race's drone it is one flag looked at per frame.
#pragma once
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <initializer_list>

#include "between.h"

namespace eachframe {

using LogFn = void (*)(const char*, ...);
struct Host {
    void* (*base)() = nullptr;
    BOOL (*read)(const void*, void*, size_t) = nullptr;
    uint32_t (*version)() = nullptr;
};

constexpr uint32_t kBuildStamp = 1794606036u;  // the executable's PE timestamp: 1.0.2.1
constexpr uintptr_t kImageSize = 0x0B06D000;
constexpr uintptr_t kHandOff = 0x00F51CB0;      // the function the finished frame goes to, the frame in rcx
constexpr uint8_t kHandOffHead[9] = {0x56, 0x57, 0x48, 0x81, 0xEC, 0xF8, 0x00, 0x00, 0x00};
constexpr uintptr_t kManagerCall = 0x00C6CB20;  // the manager's call to it, and what leads up to the call:
constexpr uint8_t kManagerLead[8] = {0x48, 0x8D, 0x8C, 0x24, 0xD0, 0x01, 0x00, 0x00};  // lea rcx, [rsp+1D0h]
constexpr uintptr_t kGameStep = 0x0ABBEF4C;     // this frame's length, seconds

struct Axis { float x, y, z, pad; };
struct Pose { Axis right, forward, up; };  // how a frame begins; its place and lens come after, and stay the game's

inline std::atomic_flag g_lock = ATOMIC_FLAG_INIT, g_busy = ATOMIC_FLAG_INIT;
inline between::Word g_word;                     // under g_lock
inline std::atomic<bool> g_on{false};            // there is something to turn
inline std::atomic<float> g_since{0};
inline std::atomic<int> g_missed{99};            // frames in a row that weren't the drone's camera's
inline std::atomic<int> g_turned{0}, g_left{0};  // frames turned here; frames another camera showed
inline std::atomic<int> g_inside{0};
inline const uint8_t* g_base;

// Script thread: what this tick told the game.
inline void tell(const between::Word& w) {
    static uint32_t count;
    while (g_lock.test_and_set(std::memory_order_acquire)) {}
    g_word = w, g_word.count = ++count;
    g_lock.clear(std::memory_order_release);
    if (!w.on) g_missed = 99, g_since = 0;
    g_on.store(w.on, std::memory_order_release);
}

inline void place(uint8_t* frame, uintptr_t from) {
    static between::Rule rule;  // (g_busy's)
    // The manager's call alone, or a mod outside the game's image that led that call through itself.
    const uintptr_t at = from - reinterpret_cast<uintptr_t>(g_base);
    if (at != kManagerCall + 5 && at < kImageSize) return;
    while (g_lock.test_and_set(std::memory_order_acquire)) {}
    const between::Word w = g_word;
    g_lock.clear(std::memory_order_release);
    Pose p;
    float length;
    memcpy(&p, frame, sizeof(p)), memcpy(&length, g_base + kGameStep, 4);
    const auto in = [](const Axis& a) { return quad::Vec{a.x, a.y, a.z}; };
    const auto out = [](Axis& a, quad::Vec v) { a.x = v.x, a.y = v.y, a.z = v.z; };
    between::Axes a{in(p.right), in(p.forward), in(p.up)};
    const between::Did did = rule.frame(w, a, length);
    g_since = rule.since();
    if (did == between::Did::NOTHING) return;
    if (did == between::Did::NOT_OURS) return void((g_left++, g_missed++));
    g_missed = 0;
    if (did != between::Did::TURNED || !quad::finite(a.right) || !quad::finite(a.forward) || !quad::finite(a.up)) return;
    out(p.right, a.right), out(p.forward, a.forward), out(p.up, a.up);
    memcpy(frame, &p, sizeof(p));
    g_turned++;
}
__attribute__((ms_abi)) inline void onFrame(uint8_t* frame, uintptr_t from) {
    if (!g_on.load(std::memory_order_acquire)) return;
    g_inside++;
    if (frame && g_on.load() && !g_busy.test_and_set(std::memory_order_acquire)) {
        place(frame, from);
        g_busy.clear(std::memory_order_release);
    }
    g_inside--;
}

// The manager's call is pointed at this thunk, and back when the plugin goes. It keeps every register the hand-off may
// read, calls onFrame, and jumps on to where the call went before, with the manager's return address still on the stack.
// Its two pages stay for the life of the process: a thread may be on its way through.
constexpr size_t kThunkPages = 8192, kCellAt = 4096, kRetAt = kCellAt - 1;
inline void frameThunk(uint8_t* out) {
    uint8_t* p = out;
    const auto put = [&](std::initializer_list<uint8_t> bytes) { for (uint8_t b : bytes) *p++ = b; };
    put({0x9C, 0x50, 0x51, 0x52, 0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53});  // pushfq; push rax rcx rdx r8-r11
    put({0x48, 0x81, 0xEC, 0x88, 0, 0, 0});                                         // sub rsp, 88h: the stack aligned
    for (int x = 0; x < 6; x++) put({0xF3, 0x0F, 0x7F, uint8_t(0x44 | x << 3), 0x24, uint8_t(0x20 + 16 * x)});
    put({0x48, 0x8B, 0x94, 0x24, 0xC8, 0, 0, 0});                                   // mov rdx, [rsp+C8h]: back to where
    const auto cell = [&](size_t at) {  // [rip + how far the cell is]
        const int32_t rel = static_cast<int32_t>(out + at - (p + 4));
        memcpy(p, &rel, 4), p += 4;
    };
    put({0xFF, 0x15}), cell(kCellAt);                                               // call [onFrame]
    for (int x = 0; x < 6; x++) put({0xF3, 0x0F, 0x6F, uint8_t(0x44 | x << 3), 0x24, uint8_t(0x20 + 16 * x)});
    put({0x48, 0x81, 0xC4, 0x88, 0, 0, 0});
    put({0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58, 0x5A, 0x59, 0x58, 0x9D});
    put({0xFF, 0x25}), cell(kCellAt + 8);                                           // jmp [the hand-off]
    out[kRetAt] = 0xC3;  // ret: what the thunk calls once the plugin is gone
}


inline bool g_in, g_tried;
inline uint8_t* g_thunk;
inline uint8_t g_callWas[8], g_callNow[8];

// Two pages of our own that a call at FROM can reach (2 GB either way). Null when none is free.
inline uint8_t* pagesNear(const uint8_t* from) {
    constexpr uintptr_t kGrain = 0x10000;  // Windows hands out addresses in steps of 64 KB
    const uintptr_t mid = reinterpret_cast<uintptr_t>(from) & ~(kGrain - 1);
    for (uintptr_t i = 1; i < 0x7000; i++)
        for (const uintptr_t at : {mid - i * kGrain, mid + i * kGrain}) {
            auto* p = static_cast<uint8_t*>(
                VirtualAlloc(reinterpret_cast<void*>(at), kThunkPages, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
            if (!p) continue;
            const int64_t far_ = reinterpret_cast<int64_t>(p) - reinterpret_cast<int64_t>(from);
            if (far_ > -0x7FFF0000ll && far_ < 0x7FFF0000ll) return p;
            VirtualFree(p, 0, MEM_RELEASE);
        }
    return nullptr;
}

// The 8 bytes at AT from HAVE to WANT in one write, so a thread there runs the old call or the new one. AT is a multiple
// of 8. False when they aren't HAVE (any more), or Windows won't have the code changed.
static_assert(kManagerCall % 8 == 0, "the call lies in one 8-byte cell");
inline bool swapCall(uint8_t* at, const uint8_t* have, const uint8_t* want) {
    LONG64 from, to;
    memcpy(&from, have, 8), memcpy(&to, want, 8);
    DWORD was, tmp;
    if (!VirtualProtect(at, 8, PAGE_EXECUTE_READWRITE, &was)) return false;
    const LONG64 seen = InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(at), to, from);
    VirtualProtect(at, 8, was, &tmp);
    FlushInstructionCache(GetCurrentProcess(), at, 8);
    return seen == from;
}

// NULL when it is in, else why not. Tried once a load.
inline const char* start(const Host& h) {
    static const char* why;
    if (g_in || g_tried) return why;
    g_tried = true;
    if (!h.base || !h.read || !h.version) return why = "this ViceHook can't say where the game is";
    if (h.version() != kBuildStamp) return why = "this game build isn't 1.0.2.1";
    auto* base = static_cast<uint8_t*>(h.base());
    uint8_t head[9], lead[16];
    float length;
    if (!base || !h.read(base + kHandOff, head, sizeof(head)) || !h.read(base + kManagerCall - 8, lead, sizeof(lead)) ||
        !h.read(base + kGameStep, &length, 4))
        return why = "the game's camera can't be read";
    if (memcmp(lead, kManagerLead, 8) != 0 || lead[8] != 0xE8) return why = "the game's camera manager isn't as known";
    uint8_t* const call = base + kManagerCall;
    int32_t rel;
    memcpy(&rel, lead + 9, 4);
    uint8_t* const to = call + 5 + rel;
    const uintptr_t toRva = reinterpret_cast<uintptr_t>(to) - reinterpret_cast<uintptr_t>(base);
    const bool led = toRva >= kImageSize, jump = head[0] == 0xE9 || (head[0] == 0xFF && head[1] == 0x25);
    if (!led && toRva != kHandOff) return why = "the camera manager's call goes elsewhere";
    if (!jump && memcmp(head, kHandOffHead, sizeof(head)) != 0) return why = "the game's camera hand-off isn't as known";
    uint8_t* const pages = pagesNear(call);
    if (!pages) return why = "no free memory near the game";
    frameThunk(pages);
    void* const cells[2] = {reinterpret_cast<void*>(&onFrame), to};
    memcpy(pages + kCellAt, cells, sizeof(cells));
    DWORD was;
    if (!VirtualProtect(pages, kCellAt, PAGE_EXECUTE_READ, &was)) {
        VirtualFree(pages, 0, MEM_RELEASE);
        return why = "Windows won't let the code run";
    }
    FlushInstructionCache(GetCurrentProcess(), pages, kCellAt);
    g_thunk = pages, g_base = base;
    memcpy(g_callWas, lead + 8, 8), memcpy(g_callNow, g_callWas, 8);
    rel = static_cast<int32_t>(g_thunk - (call + 5));
    memcpy(g_callNow + 1, &rel, 4);
    if (!swapCall(call, g_callWas, g_callNow)) return why = "the game's code can't be changed";
    g_in = true;
    return nullptr;
}
// The drone's camera is the one that is drawn, and its frames come by here.
inline bool live() { return g_in && g_on && g_missed < 8; }

inline void stop() {
    g_on = false;
    if (!g_in) return;
    g_in = false;
    // Should another mod have led the call through itself since, its way goes on through the thunk, so the thunk lets go
    // of this module too.
    swapCall(const_cast<uint8_t*>(g_base) + kManagerCall, g_callNow, g_callWas);
    __atomic_store_n(reinterpret_cast<uint8_t**>(g_thunk + kCellAt), g_thunk + kRetAt, __ATOMIC_SEQ_CST);
    for (int i = 0; i < 200 && g_inside.load() > 0; i++) Sleep(1);
    Sleep(30);
}

}  // namespace eachframe
