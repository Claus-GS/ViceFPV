// A stand-in ViceHook.dll with a small game behind it: a player, a seat, the race's drone, one camera.
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <vector>

#include "fake_vicehook.h"

static State S;
static uint64_t g_id, g_ret[4];
static std::vector<uint64_t> g_args;
static void* g_host;
static void* g_fiber;
static void (*g_main)();
static void (*g_unload)();

static float num(uint64_t c) { float v; const uint32_t b = uint32_t(c); memcpy(&v, &b, 4); return v; }
static uint64_t cell(float v) { uint32_t b; memcpy(&b, &v, 4); return b; }
static void vec(const float* v) { g_ret[0] = cell(v[0]) | cell(v[1]) << 32, g_ret[1] = cell(v[2]); }
static void read(int at, float* v) { v[0] = num(g_args[at]), v[1] = num(g_args[at] >> 32), v[2] = num(g_args[at + 1]); }

static void WINAPI fiber(void*) { g_main(); }

extern "C" {
__declspec(dllexport) State* state() { return &S; }
__declspec(dllexport) void tick() {
    if (!g_host) g_host = ConvertThreadToFiber(nullptr);
    if (!g_fiber) g_fiber = CreateFiber(0, fiber, nullptr);
    S.waited = 0, S.count += 1 + S.skip;
    SwitchToFiber(g_fiber);
}
__declspec(dllexport) void runUnload() { if (g_unload) g_unload(); }
__declspec(dllexport) void scriptRegister(HMODULE, void (*m)()) { g_main = m; }
__declspec(dllexport) void scriptUnregister(HMODULE) { S.unregistered = true; }
__declspec(dllexport) void scriptWait(DWORD ms) { S.waited = ms, SwitchToFiber(g_host); }
__declspec(dllexport) void unloadHandlerRegister(HMODULE, void (*h)()) { g_unload = h; }
__declspec(dllexport) BOOL holdGamePad(HMODULE, const char*, uint32_t mask) { S.held = mask, S.holds++; return TRUE; }
using KeyHandler = void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
static KeyHandler g_keys;
__declspec(dllexport) void keyboardHandlerRegister(KeyHandler h) { g_keys = h; }
__declspec(dllexport) void keyboardHandlerUnregister(KeyHandler) { g_keys = nullptr; }
__declspec(dllexport) void key(int vk, bool up) { if (g_keys) g_keys(DWORD(vk), 1, 0, FALSE, FALSE, up, up); }
__declspec(dllexport) BOOL getPadState(uint16_t* p) { memset(p, 0, 12), *p = S.pad; return TRUE; }
__declspec(dllexport) void blockGameInput(uint32_t) { S.blocks++; }
__declspec(dllexport) int inputOwnerPush(HMODULE, const char*, uint32_t) { return S.owner = 9; }
__declspec(dllexport) BOOL inputOwnerPop(int id) { if (id == S.owner) S.owner = 0; return TRUE; }
__declspec(dllexport) void drawRect(float, float, float w, float, uint32_t) { S.rects++, S.panels += w > 0.1f; }
__declspec(dllexport) void drawGradient(float, float, float w, float, uint32_t, uint32_t, int, float, float) { S.panels += w > 0.1f; }
__declspec(dllexport) void drawPoly(const float*, int, uint32_t) {}
__declspec(dllexport) void drawImage(int id, float, float, float, float, float) { S.images++, S.bad += id < 0; }
__declspec(dllexport) void drawTextFont(const char* t, float, float, float, uint32_t, int, int font) { strncpy(S.menu, t, 99), S.bad += font < 64; }
static int there(const char* path, int id) { return GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES ? -1 : id; }
__declspec(dllexport) int createTexture(const char* path) { return there(path, S.textures++); }
__declspec(dllexport) int createFont(const char* path, int, BOOL) { return there(path, 64 + S.fonts++); }
__declspec(dllexport) void* getGameBase() { return S.game; }
__declspec(dllexport) uint32_t getGameVersion() { return 1794606036u; }
__declspec(dllexport) BOOL memRead(const void* from, void* to, size_t n) { memcpy(to, from, n); return TRUE; }
struct Place { float x, y, z, w; };
__declspec(dllexport) BOOL spawnVehicle(uint64_t key, Place at, float, uint64_t* out) {
    S.spawns++, S.bad += key != 0xA63BAA8E11CBBCFFull;
    for (int i = 0; i < 3; i++) scriptWait(0);
    S.drone = true, S.at[0] = at.x, S.at[1] = at.y, S.at[2] = at.z, S.v[0] = S.v[1] = S.v[2] = 0;
    return out[0] = 201, out[1] = 0, TRUE;
}
__declspec(dllexport) int getPadKind() { return 2; }
__declspec(dllexport) void logLine(const char* t) { printf("  log: %s\n", t); }
__declspec(dllexport) void drawText(const char* t, float, float, float, uint32_t, int) { strncpy(S.text, t, 99); }
__declspec(dllexport) void nativeInit(uint64_t id) { g_id = id, g_args.clear(); }
__declspec(dllexport) void nativePush64(uint64_t v) { g_args.push_back(v); }
__declspec(dllexport) uint64_t* nativeCall() {
    // the number of cells each native takes, from ViceHook's list (data/natives-1794606036.json)
    static const std::map<uint64_t, size_t> cells{
        {0x6471F11FF69D8A77, 0}, {0xE5D157829F6B52FE, 3}, {0xD1F0E9882BD42914, 2}, {0x6DEF2C9A2589560C, 2},
        {0xEB31C3C7A18DFDD6, 0}, {0x030EFF3E882056A7, 0}, {0x6C660BB25792A0F9, 3}, {0x3CD34B701F635079, 3}, {0x5ACC207E04945AEF, 2},
        {0x0121BBE16337CEB2, 6}, {0x6C024422F1CAC1EA, 4}, {0x91692E90E3664484, 4}, {0xB7CB1BED799F158E, 0},
        {0x13D4BE90ACAD1FDA, 0}, {0x15B993B9A8320786, 2}, {0x77262BD6D89991A6, 2}, {0x8D59EC9B56DBFD7D, 2},
        {0x9BE7E061BA0276EC, 2}, {0x9EC7FF3778D6A435, 2}, {0x1B6BD1B0CCD7EE98, 6}, {0x611B6219061182BE, 4},
        {0xF52878E69C20597E, 5}, {0x2802AEBAB1981F49, 2},
        {0x904F5A6D023F2080, 6}, {0x37B27ED0E86B4B03, 3}, {0x14AA6AA9FA4BE224, 1},
        {0x61E3F9C208A4F29D, 5}, {0x3BD903475A3C78C9, 3}, {0x3465D18749B305EB, 5}, {0x294E68AB82610485, 3}, {0xF9F5FD94F97BC258, 9},
        {0xAD4630A3414E9FF6, 2}, {0x834CDF67555CB075, 4}, {0x42E65B68B32C7387, 1}, {0x91D0AAF83DCF226A, 2}, {0xBA3B9AE430D463F9, 3},
        {0x18AFB44582A4E077, 2}, {0x6A8DA5B50C5DE432, 2}, {0x045C4FA1175DA798, 3},
        {0x5F709C16F2C4A451, 3}, {0x38B06F0020E78AE1, 2}, {0x6256DACF8290A709, 7}};
    S.natives++;
    const auto known = cells.find(g_id);
    if (known == cells.end() || known->second != g_args.size()) {
        printf("BAD CALL %016llX with %d cells\n", static_cast<unsigned long long>(g_id), int(g_args.size()));
        S.bad++;
    }
    memset(g_ret, 0, sizeof(g_ret));
    switch (g_id) {
        case 0x6471F11FF69D8A77: g_ret[0] = 7; break;
        case 0xE5D157829F6B52FE: g_ret[0] = S.seat; break;
        case 0xD1F0E9882BD42914: g_ret[0] = g_args[0] == 200 || g_args[0] == 7 || (g_args[0] == 201 && S.drone); break;
        case 0x6DEF2C9A2589560C: g_ret[0] = S.seat >= 200 ? 0xA63BAA8E11CBBCFFull : 0x1234; break;
        case 0xEB31C3C7A18DFDD6: g_ret[0] = cell(S.dt); break;
        case 0x030EFF3E882056A7: g_ret[0] = uint64_t(S.count); break;
        case 0x6C660BB25792A0F9: vec(g_args[0] == 7 && !S.seat ? S.me : S.at); break;
        case 0x3CD34B701F635079: vec(S.rot); break;
        case 0x5ACC207E04945AEF: g_ret[0] = cell(std::sqrt(S.v[0] * S.v[0] + S.v[1] * S.v[1] + S.v[2] * S.v[2])); break;
        case 0x0121BBE16337CEB2: read(2, S.rot); break;
        case 0x91692E90E3664484: read(2, S.v), S.moves++; break;
        case 0xB7CB1BED799F158E: g_ret[0] = !S.cam && S.plain; break;
        case 0x13D4BE90ACAD1FDA: vec(S.at); break;
        case 0x15B993B9A8320786: g_ret[0] = 5; break;
        case 0x1B6BD1B0CCD7EE98: S.cam = g_args[0] != 0; break;
        case 0x611B6219061182BE: read(1, S.camAt); break;
        case 0xF52878E69C20597E: read(1, S.camRot); break;
        case 0x2802AEBAB1981F49: S.destroyed++; break;
        case 0x904F5A6D023F2080: S.attached++; break;
        case 0x37B27ED0E86B4B03: (g_args[0] == 7 ? S.unseen : S.hidden) = !g_args[2]; break;
        case 0x61E3F9C208A4F29D: if (S.takes) S.seat = g_args[2]; break;
        case 0x3BD903475A3C78C9: if (g_args[0] == 7) S.safe = g_args[2]; break;
        case 0x294E68AB82610485: S.frozen = g_args[2]; break;
        case 0xF9F5FD94F97BC258: if (g_args[0] == 7) read(2, S.me), S.me[2] += 1; else read(2, S.at); break;
        case 0xAD4630A3414E9FF6: g_ret[0] = 1; break;
        case 0x834CDF67555CB075: S.seat = 0; break;
        case 0x42E65B68B32C7387: S.bad += reinterpret_cast<uint64_t*>(g_args[0])[0] != 201 || S.seat == 201, S.drone = false, S.deletes++; break;
        case 0x91D0AAF83DCF226A: g_ret[0] = cell(S.heading); break;
        case 0x18AFB44582A4E077: g_ret[0] = S.dead; break;
        case 0x6A8DA5B50C5DE432: g_ret[0] = 0; break;
        case 0x38B06F0020E78AE1: g_ret[0] = S.at[2] >= S.wall; break;
        case 0x6256DACF8290A709: read(0, S.blastAt), S.blasts++, S.bad += g_args[2] != 43 || num(g_args[3]) != 1 || !S.safe; break;
        case 0x045C4FA1175DA798: S.controls++; break;
    }
    return g_ret;
}
}
