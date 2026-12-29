// The real ViceFPV.asi, loaded beside the stand-ins: on foot, in a car, in the race's drone with and without a radio.
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "fake_vicehook.h"

static int g_bad, g_all;
#define CHECK(c, what) (g_all++, (c) ? void() : (g_bad++, void(printf("FAILED line %d: %s\n", __LINE__, what))))
static State* S;
static void (*g_tick)();
static HANDLE g_pipe = INVALID_HANDLE_VALUE;
static bool g_there;
static uint32_t g_buttons;
static uint16_t g_ch[8] = {1024, 1024, 0, 1024, 0, 0, 0, 0};

static void (*g_key)(int, bool);
// The game's camera manager and the function it hands its frame to, at their places in an image of the game's size: the
// manager copies the frame to its stack, calls, and here gives back what the frame then was.
constexpr size_t kCall = 0x00C6CB20, kHandOff = 0x00F51CB0, kStep = 0x0ABBEF4C;
static void (*g_manager)(float*);
static void makeGame() {
    auto* b = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x0B06D000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    const uint8_t before[] = {0x56, 0x57, 0x53, 0x48, 0x89, 0xCB, 0x48, 0x81, 0xEC, 0x60, 2, 0, 0, 0x48, 0x8D, 0xBC, 0x24, 0xD0, 1, 0, 0,
                              0x48, 0x89, 0xDE, 0xB9, 0x60, 0, 0, 0, 0xF3, 0xA4, 0x48, 0x8D, 0x8C, 0x24, 0xD0, 1, 0, 0, 0xE8};
    const uint8_t after[] = {0x48, 0x8D, 0xB4, 0x24, 0xD0, 1, 0, 0, 0x48, 0x89, 0xDF, 0xB9, 0x60, 0, 0, 0, 0xF3, 0xA4,
                             0x48, 0x81, 0xC4, 0x60, 2, 0, 0, 0x5B, 0x5F, 0x5E, 0xC3};
    const uint8_t handOff[] = {0x56, 0x57, 0x48, 0x81, 0xEC, 0xF8, 0, 0, 0, 0x48, 0x81, 0xC4, 0xF8, 0, 0, 0, 0x5F, 0x5E, 0xC3};
    uint8_t* const start = b + kCall + 1 - sizeof(before);
    const int32_t rel = int32_t(kHandOff - (kCall + 5));
    memcpy(start, before, sizeof(before)), memcpy(b + kCall + 1, &rel, 4), memcpy(b + kCall + 5, after, sizeof(after));
    memcpy(b + kHandOff, handOff, sizeof(handOff)), memcpy(b + kStep, &S->dt, 4);
    g_manager = reinterpret_cast<void (*)(float*)>(reinterpret_cast<void*>(start)), S->game = b;
}
// Another mod that leads the same call through itself, as ViceUnleashed does: it counts, and passes the frame on.
static int32_t* g_other;
static int g_draws;  // since it came
static void otherMod() {
    static uint8_t* page;
    for (uint8_t* p = S->game - 0x10000; !page; p -= 0x10000)
        page = static_cast<uint8_t*>(VirtualAlloc(p, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    uint8_t* const call = S->game + kCall;
    int32_t rel;
    memcpy(&rel, call + 1, 4);
    const uint8_t* const to = call + 5 + rel;
    const uint8_t code[] = {0xFF, 0x05, 0xFA, 0, 0, 0, 0xFF, 0x25, 0xFC, 0, 0, 0};  // inc dword [+100h]; jmp [+108h]
    memcpy(page, code, sizeof(code)), memcpy(page + 0x108, &to, 8), g_other = reinterpret_cast<int32_t*>(page + 0x100);
    rel = int32_t(page - (call + 5)), memcpy(call + 1, &rel, 4);
}
// What the game draws now: its camera as the script last turned it, then what comes out of the manager's call.
struct Drawn { float in[24], out[24]; };
static Drawn draw() {
    const float x = S->camRot[0], y = S->camRot[1], z = S->camRot[2];
    const float cx = std::cos(x), sx = std::sin(x), cy = std::cos(y), sy = std::sin(y), cz = std::cos(z), sz = std::sin(z);
    Drawn d{{cz * cy - sz * sx * sy, sz * cy + cz * sx * sy, -cx * sy, 0, -sz * cx, cz * cx, sx, 0,
             cz * sy + sz * sx * cy, sz * sy - cz * sx * cy, cx * cy, 0, 11, 12, 13, 14, 90, 1, 2, 3, 4, 5, 6, 7}, {}};
    memcpy(d.out, d.in, sizeof(d.in)), g_manager(d.out), g_draws += g_other != nullptr;
    return d;
}
static float off(const float* a, const float* b) { float s = 0; for (int i = 0; i < 12; i++) s += std::fabs(a[i] - b[i]); return s; }

static void type(int vk);
static void hold(uint16_t pad, int n);
static std::string ini(const wchar_t* section, const wchar_t* key) {
    char t[64];
    wchar_t w[64];
    GetPrivateProfileStringW(section, key, L"?", w, 64, L".\\ViceFPV.ini");
    for (int i = 0; i < 64; i++) t[i] = char(w[i]);
    return t;
}
static void openPipe() {
    g_pipe = CreateNamedPipeW(L"\\\\.\\pipe\\hid#vid_1209&pid_4f54", PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_NOWAIT, 1, 65536, 65536, 0, nullptr);
    ConnectNamedPipe(g_pipe, nullptr);
}
static void frames(int n) {
    for (int i = 0; i < n; i++) {
        if (g_there) {
            uint8_t r[20] = {};
            memcpy(r + 1, &g_buttons, 3), memcpy(r + 4, g_ch, 16);
            DWORD w;
            WriteFile(g_pipe, r, 20, &w, nullptr);
        }
        S->text[0] = 0;
        g_tick();
        for (int k = 0; k <= S->skip; k++) draw();
        for (int k = 0; k < 3; k++) S->at[k] += S->v[k] * S->dt * float(1 + S->skip);
        if (S->at[2] > S->wall) S->at[2] = S->wall, S->v[2] = 0;
    }
}

static void type(int vk) { g_key(vk, false), frames(1), g_key(vk, true), frames(1); }
static void hold(uint16_t pad, int n) { S->pad = pad, frames(n), S->pad = 0, frames(2); }

int main(int argc, char** argv) {
    const bool first = argc > 1 && !strcmp(argv[1], "other-first"), last = argc > 1 && !strcmp(argv[1], "other-last");
    setvbuf(stdout, nullptr, _IONBF, 0);
    // an ini that began in 0.1.0 and went through 0.3.0 to 0.5.0, as the first player's did
    DeleteFileW(L"ViceFPV.ini"), DeleteFileW(L"ViceFPV-flight.csv");
    WritePrivateProfileStringW(L"drone", L"weight", L"85", L".\\ViceFPV.ini");
    WritePrivateProfileStringW(L"drone", L"thrust", L"663", L".\\ViceFPV.ini");
    WritePrivateProfileStringW(L"drone", L"top_speed", L"110", L".\\ViceFPV.ini");
    WritePrivateProfileStringW(L"drone", L"flight", L"simulated", L".\\ViceFPV.ini");
    WritePrivateProfileStringW(L"tune", L"roll", L"75 134 50", L".\\ViceFPV.ini");
    WritePrivateProfileStringW(L"rates", L"roll", L"300 1500 0.9", L".\\ViceFPV.ini");
    WritePrivateProfileStringW(L"radio", L"channels", L"AETR", L".\\ViceFPV.ini");
    WritePrivateProfileStringW(L"radio", L"arm_channel", L"6", L".\\ViceFPV.ini");
    WritePrivateProfileStringW(L"direct", L"power", L"15", L".\\ViceFPV.ini");
    WritePrivateProfileStringW(L"camera", L"tilt", L"35", L".\\ViceFPV.ini");
    const HMODULE vh = LoadLibraryW(L"ViceHook.dll");
    S = reinterpret_cast<State* (*)()>(reinterpret_cast<void*>(GetProcAddress(vh, "state")))();
    g_tick = reinterpret_cast<void (*)()>(reinterpret_cast<void*>(GetProcAddress(vh, "tick")));
    g_key = reinterpret_cast<void (*)(int, bool)>(reinterpret_cast<void*>(GetProcAddress(vh, "key")));
    const auto unload = reinterpret_cast<void (*)()>(reinterpret_cast<void*>(GetProcAddress(vh, "runUnload")));
    makeGame();
    if (first) otherMod();
    uint8_t call[8];
    memcpy(call, S->game + kCall, 8);
    const HMODULE asi = LoadLibraryW(L"ViceFPV.asi");
    CHECK(asi != nullptr, "the plugin loads");
    if (!asi) return 1;

    g_tick();
    CHECK(GetFileAttributesW(L"ViceFPV.ini") != INVALID_FILE_ATTRIBUTES, "it makes its settings file");
    CHECK(ini(L"camera", L"tilt") == "35" && ini(L"radio", L"channels") == "AETR", "an older file keeps its camera and channels");
    for (const wchar_t* section : {L"rates", L"drone", L"direct", L"tune"}) for (const wchar_t* key : {L"roll", L"power", L"weight", L"flight", L"turn"})
        CHECK(ini(section, key) == "?", "the lines of rates and drones are gone");
    CHECK(ini(L"radio", L"arm_channel") == "?", "and the arm switch's");
    CHECK(S->textures == 7 && S->fonts == 3 && GetFileAttributesW(L"ViceFPV\\Barlow-OFL.txt") != INVALID_FILE_ATTRIBUTES, "and its pictures and fonts");
    const auto second = [] {  // the natives called in about a second of the game's sleep and wake
        S->natives = 0;
        const ULONGLONG end = GetTickCount64() + 1000;
        while (GetTickCount64() < end) g_tick(), Sleep(S->waited);
        return S->natives;
    };
    int n = second();
    printf("  natives in a second on foot: %d\n", n);
    CHECK(n >= 2 && n <= 6 && S->waited == 30, "on foot: two natives, twice a second, and it sleeps in between");
    S->seat = 100, second(), n = second();
    CHECK(n >= 2 && n <= 6 && S->waited == 30, "in a car the same");
    CHECK(!S->moves && !S->holds && !S->cam, "and nothing else");

    CHECK(!memcmp(call, S->game + kCall, 8), "and the game's code is as it was");
    S->seat = 200, Sleep(520), frames(3);
    CHECK(memcmp(call, S->game + kCall, 8) != 0, "in the drone: every drawn frame comes by");
    CHECK(!S->cam && !S->moves && !S->holds, "the drone still under the map: left alone");
    if (last) otherMod();
    S->at[2] = 30, frames(5);
    CHECK(strstr(S->text, "no radio") && !S->moves && !S->holds, "no radio: it says so, and the pad flies as ever");

    openPipe(), g_there = true;
    Sleep(3100), frames(1), Sleep(100);  // (it looks for a radio every three seconds, on a thread of its own)
    frames(5);
    CHECK(S->attached == 1 && S->hidden, "the camera is fixed to the drone, and its body isn't drawn");
    CHECK(S->cam && S->held == 0xF0000 && strstr(S->text, "throttle up") && !S->moves, "the radio is found: ready");
    g_ch[2] = 1300, frames(60);
    CHECK(S->moves > 50 && S->v[2] > 3, "throttle: it climbs");
    S->natives = 0, frames(1);
    printf("  natives in a frame in flight: %d\n", S->natives);
    CHECK(S->natives <= 10, "ten natives a frame at most");
    g_ch[1] = 1024 + 500, frames(15);
    CHECK(S->rot[0] < -0.1f, "CH2 up: nose down");
    g_ch[1] = 1024, g_ch[0] = 1024 + 500, frames(15);
    CHECK(S->rot[1] > 0.1f, "CH1 up: rolls right");
    g_ch[0] = 1024;
    const float yaw = S->rot[2];
    g_ch[3] = 1024 + 500, frames(15);
    CHECK(std::remainder(S->rot[2] - yaw, 6.2831853f) < -0.1f, "CH4 up: turns right");
    g_ch[3] = 1024;

    type(VK_F7), S->holds = S->moves = 0, frames(5);
    CHECK(!S->cam && !S->hidden && !S->moves && !S->holds, "F7: the game's own controls");
    type(VK_F7), g_ch[2] = 0, frames(3), g_ch[2] = 1300, frames(20);
    CHECK(S->cam && S->moves > 10, "F7 again: the radio");

    // frames the game doesn't let us into: it turns as far in the same time
    {
        const auto turned = [](int skip, int ticks) {
            S->skip = skip, g_ch[3] = 1024, frames(100);
            const float from = S->rot[2];
            g_ch[3] = 1300, frames(ticks), g_ch[3] = 1024, S->skip = 0, frames(5);
            return std::fabs(S->rot[2] - from);
        };
        const float all = turned(0, 24), half = turned(1, 12);
        CHECK(all > 0.05f && std::fabs(half - all) < 0.12f * all, "every other frame missing: the same turn");
    }
    // every drawn frame
    {
        g_ch[0] = 1024 + 400, g_ch[3] = 1024, frames(20);
        g_tick();
        const Drawn same = draw(), one = draw(), two = draw();
        CHECK(off(same.in, same.out) == 0, "a frame we were let into is the game's own");
        CHECK(off(one.in, one.out) > 0.05f && off(one.out, two.out) > 0.05f, "the next ones turn on, though no script ran");
        CHECK(!memcmp(one.in + 12, one.out + 12, 48), "and only turn: place and lens are the game's");
        S->skip = 2, g_tick(), S->skip = 0;
        const Drawn then = draw();
        CHECK(off(two.out, then.out) < 1.5f * off(one.out, two.out) && off(two.out, then.out) > 0.5f * off(one.out, two.out), "and the next tick goes on from there");
        const float held = S->camRot[2];
        S->camRot[2] += 1;
        const Drawn other = draw(), again = draw();
        CHECK(off(other.in, other.out) == 0 && off(again.in, again.out) == 0, "another camera's picture is left alone");
        S->camRot[2] = held, g_ch[0] = 1024, frames(5);
    }
    // the cross
    S->rects = 0, frames(1);
    CHECK(S->rects == 4, "a cross in the middle of the picture");
    // the menu
    S->panels = 0, hold(0x0002, 60), hold(0x0200, 60);
    CHECK(!S->panels && !S->owner, "D-pad down alone, or R1 alone, opens nothing");
    hold(0x0202, 20);
    CHECK(!S->panels, "nor both for a moment");
    S->moves = 0, hold(0x0202, 40);
    CHECK(S->images && S->images % 3 == 0, "its banner and two icons");
    CHECK(S->panels && S->owner && S->cam, "R1 and D-pad down held: the menu, over the drone's view");
    S->moves = 0, frames(20);
    CHECK(!S->moves && std::fabs(S->rot[0]) + std::fabs(S->rot[1]) < 0.01f && S->v[2] == 0, "the drone waits, level");
    hold(0x1000, 2), hold(0x0002, 2), hold(0x0002, 2), hold(0x0008, 2);  // Cross: Camera. Down, down, right: a wider picture
    CHECK(ini(L"camera", L"fov") != "95", "written only when the menu closes");
    hold(0x2000, 2);
    CHECK(S->owner && ini(L"camera", L"fov") != "95", "Circle: back to the first page");
    S->pad = 0x2000, frames(3);
    CHECK(S->owner, "Circle closes it, and the game doesn't get that Circle");
    S->pad = 0, frames(2), S->panels = 0, frames(2);
    CHECK(!S->owner && !S->panels, "let go: the buttons are the game's");
    CHECK(ini(L"camera", L"fov") == "95", "and the change is in the ini");
    S->moves = 0, frames(5);
    CHECK(!S->moves && strstr(S->text, "throttle down"), "the throttle has to come down first");
    type(VK_F9);
    CHECK(S->owner, "F9 opens it too");
    hold(0x0001, 2), hold(0x1000, 2), hold(0x1000, 20);  // up, Cross: Controls. Cross on roll, then move CH1 the other way
    g_ch[0] = 100, frames(5), g_ch[0] = 1024, frames(5), type(VK_F9), frames(3);
    CHECK(!S->owner && ini(L"radio", L"reverse") == "A" && ini(L"radio", L"channels") == "AETR", "roll set by moving its stick, the other way round");
    type(VK_F9), hold(0x0001, 2), hold(0x1000, 2), hold(0x4000, 2), type(VK_ESCAPE), type(VK_ESCAPE), frames(2);
    CHECK(ini(L"radio", L"reverse").empty(), "Square: the default again");
    g_ch[2] = 0, frames(3), g_ch[2] = 1300, frames(20);

    CloseHandle(g_pipe), g_there = false, S->moves = 0, frames(5);
    CHECK(!S->cam && !S->moves, "the radio unplugged: the game's again, no hang");
    openPipe(), g_there = true, Sleep(3100), frames(1), Sleep(100), g_ch[2] = 0, frames(5), g_ch[2] = 1300, frames(20);
    CHECK(S->cam && S->moves > 10, "plugged in again: it flies on");

    S->seat = 0, Sleep(300), S->moves = 0, frames(1);
    CHECK(!S->cam && !S->moves && S->destroyed == 3 && !S->hidden, "out of the drone: the camera is gone");
    { draw(); const Drawn d = draw(); CHECK(off(d.in, d.out) == 0, "and the picture is the game's"); }
    S->holds = 0, n = second();
    CHECK(n >= 2 && n <= 6 && !S->holds && S->waited == 30, "and it sleeps again");
    CloseHandle(g_pipe), openPipe();
    Sleep(20);
    S->rects = 0, frames(1);
    CHECK(!S->rects, "no cross out of the drone");
    WritePrivateProfileStringW(L"camera", L"cross", L"0", L".\\ViceFPV.ini");
    WritePrivateProfileStringW(L"radio", L"channels", L"TAER", L".\\ViceFPV.ini");
    S->seat = 200, Sleep(520), frames(1), Sleep(100), frames(2), memset(g_ch, 0, 16), g_ch[1] = g_ch[2] = g_ch[3] = 1024, frames(5), g_ch[0] = 1300, S->moves = 0, frames(20);
    CHECK(S->moves > 10, "another channel order, read without a restart");
    S->rects = 0, frames(5);
    CHECK(!S->rects && S->cam, "cross=0: no cross");
    // a drone of the player's own, from the menu and from the radio
    S->seat = 0, Sleep(300), frames(1), Sleep(8100);  // (for eight seconds after a race the buttons are still the game's)
    memset(g_ch, 0, 16), g_ch[1] = g_ch[2] = g_ch[3] = 1024, frames(5);
    const auto bind = [](int downs, uint32_t b) {  // the menu is open on the first page: Controls, that row, the button
        const auto push = [](uint16_t pad) { S->pad = pad, frames(2), S->pad = 0, frames(2); };
        push(0x0001), push(0x1000);
        for (int i = 0; i < downs; i++) push(0x0002);
        push(0x1000);
        for (int i = 0; i < 60; i++) frames(1), Sleep(10);  // (out of the drone the menu goes by the clock)
        g_buttons = b, frames(5), g_buttons = 0, frames(5);
        push(0x2000), push(0x2000), frames(3);
    };
    const auto settle = [](int n) { for (int i = 0; i < n; i++) frames(1), Sleep(S->waited ? 20 : 2); };
    const auto menuHeld = [&] { S->pad = 0x0202; for (int i = 0; i < 200 && !S->owner; i++) frames(1), Sleep(5); S->pad = 0, frames(3); };
    S->owner = 0, type(VK_F9), CHECK(!S->owner, "F9 is the runner's out of the drone");
    menuHeld(), CHECK(S->owner, "R1 and D-pad down held: the menu, on foot too");
    bind(4, 1), menuHeld(), bind(5, 2);
    CHECK(ini(L"radio", L"circle") == "CH9" && ini(L"radio", L"square") == "CH10", "two of the radio's buttons bound");
    CHECK(!S->spawns && !S->owner, "which launches nothing");
    const auto press = [&](uint32_t b) { g_buttons = b, settle(4), g_buttons = 0, settle(8); };
    press(2), CHECK(!S->spawns && !S->cam && !S->controls, "Square on foot: nothing");
    S->seat = 100, Sleep(510), press(1), CHECK(!S->spawns && S->seat == 100, "Circle in a car: no launch");
    S->seat = 0, Sleep(510), settle(2), press(1);
    CHECK(S->spawns == 1 && S->seat == 201 && S->unseen && S->safe && S->cam, "Circle on foot: in a drone, unseen and unhurt");
    g_ch[0] = 1500, S->moves = 0, settle(40), CHECK(S->moves > 10 && S->at[2] > 30, "and it flies");
    press(2), CHECK(!S->cam && S->seat == 201, "Square: the drone from outside");
    press(2), CHECK(S->cam, "and back");
    const float away = S->at[2];
    press(1), Sleep(600), settle(5);
    CHECK(away > 30.5f && !S->seat && S->deletes == 1 && !S->drone && !S->cam, "Circle: stopped, the drone gone");
    CHECK(std::fabs(S->me[2] - 30) < 0.01f && std::fabs(S->me[0] - 10) < 0.01f && !S->unseen && !S->safe && !S->frozen, "the player where they stood, as they were");
    g_ch[0] = 0, menuHeld(), hold(0x1000, 2), settle(10);
    CHECK(S->spawns == 2 && S->seat == 201, "Launch drone in the menu");
    S->wall = S->at[2] + 5, g_ch[0] = 1500, settle(60);
    CHECK(!S->blasts && S->seat == 201, "hitting something: nothing blows up unasked");
    S->wall = 1e9f, g_ch[0] = 0, settle(3);
    menuHeld(), hold(0x1000, 2), Sleep(600), settle(5);
    CHECK(!S->seat && S->deletes == 2 && !S->unseen && !S->safe, "and Stop drone");
    S->takes = false, press(1), Sleep(600), settle(80), S->takes = true;
    CHECK(S->spawns == 3 && S->deletes == 3 && !S->seat && !S->unseen && !S->frozen, "a drone nobody gets into is taken away again");
    S->dead = true, press(1), CHECK(S->spawns == 3, "none for the dead"), S->dead = false;
    // the suicide drone, from the menu and from a switch
    S->spawns = S->deletes = 0;
    menuHeld(), hold(0x0002, 2), hold(0x1000, 2), hold(0x2000, 2), settle(3);
    CHECK(ini(L"suicide", L"on") == "1" && !S->spawns, "Suicide drone on, in the menu");
    const auto dive = [&] {
        S->wall = 1e9f, g_ch[0] = 0, press(1), settle(5), g_ch[0] = 1500;
        const bool flew = S->seat == 201;
        settle(25);
        for (int i = 0; i < 5; i++) S->v[2] *= 0.5f, frames(3);
        CHECK(!S->blasts, "in the air it stays whole, braked by the game or not");
        S->wall = S->at[2] + 6, settle(80);
        return flew;
    };
    S->wall = S->at[2], press(1), settle(5), g_ch[0] = 1100, settle(3), S->wall = 1e9f, settle(3), S->wall = 30;
    CHECK(S->seat == 201 && !S->blasts, "taking off from the ground: whole");
    press(1), Sleep(600), settle(5), S->deletes = 0;
    CHECK(dive() && S->blasts == 1 && std::fabs(S->blastAt[2] - S->wall) < 0.5f, "one blast, where it hit");
    Sleep(600), settle(5);
    CHECK(!S->seat && S->deletes == 1 && !S->drone && !S->cam && !S->unseen && !S->safe && !S->frozen && std::fabs(S->me[2] - 30) < 0.01f,
          "and the player where they stood, as they were");
    S->blasts = 0, WritePrivateProfileStringW(L"suicide", L"on", L"0", L".\\ViceFPV.ini"), WritePrivateProfileStringW(L"radio", L"suicide", L"CH8", L".\\ViceFPV.ini");
    CHECK(dive() && !S->blasts && S->seat == 201, "off, and the switch off: none");
    S->wall = 1e9f, g_ch[7] = 2047, settle(30), S->wall = S->at[2] + 6, settle(80);
    CHECK(S->blasts == 1 && !S->drone, "the radio's switch on: it blows up");
    S->wall = 1e9f, Sleep(600), settle(5);
    // in a race: the game's own two
    const HWND window = CreateWindowW(L"STATIC", L"game", WS_POPUP | WS_VISIBLE, 0, 0, 640, 360, nullptr, nullptr, nullptr, nullptr);
    SetForegroundWindow(window);
    const auto isDown = [](int vk) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    const bool front = GetForegroundWindow() == window;  // (a Wine without a display gives none, unless its driver is "null")
    printf("  window in front: %d%s\n", front, front ? "" : ": the keys aren't tested");
    CHECK(GetFileAttributesW(L"ViceFPV-flight.csv") == INVALID_FILE_ATTRIBUTES, "no flight is recorded unasked");
    WritePrivateProfileStringW(L"debug", L"record", L"1", L".\\ViceFPV.ini");
    press(1), g_ch[0] = 0, settle(5), g_ch[0] = 1500, settle(40), press(1), Sleep(600), settle(5), g_ch[0] = 0;
    {
        FILE* f = fopen("ViceFPV-flight.csv", "r");
        char line[500];
        int lines = 0, commas = 0, first = 0;
        while (f && fgets(line, sizeof(line), f)) { commas = 0; for (char* p = line; *p; p++) commas += *p == ','; if (!lines++) first = commas; }
        if (f) fclose(f);
        CHECK(lines > 20 && commas == first && commas == 24, "asked for, it is");
    }
    WritePrivateProfileStringW(L"debug", L"record", nullptr, L".\\ViceFPV.ini");
    S->spawns = 3;
    S->blasts = 0, S->seat = 200, S->at[2] = 30, Sleep(510), settle(5), g_ch[0] = 1500, settle(20), S->wall = S->at[2] + 5, settle(60);
    CHECK(!S->blasts && S->seat == 200, "in a race nothing blows up, with the switch on too");
    S->wall = 1e9f, g_ch[0] = 0, settle(5);
    g_buttons = 1, frames(8);
    CHECK(!front || (isDown(VK_F13) && !isDown(VK_F14) && S->controls > 0), "Circle in a race: the game's, held while it is");
    g_buttons = 2, frames(8);
    CHECK(!front || (!isDown(VK_F13) && isDown(VK_F14) && S->seat == 200 && S->cam), "and Square, which leaves the view alone");
    ShowWindow(window, SW_HIDE), DestroyWindow(window), frames(2);
    CHECK(!isDown(VK_F14), "another window in front: let go");
    g_buttons = 0, frames(8), S->controls = 0, frames(3), CHECK(!S->controls && S->spawns == 3, "and nothing more");
    unload();
    CHECK(!S->cam, "a reload in flight leaves nothing behind");
    CHECK(last || !memcmp(call, S->game + kCall, 8), "and the game's code is as it was");
    FreeLibrary(asi);
    const int had = g_other ? *g_other : 0;
    const Drawn d = draw();
    CHECK(off(d.in, d.out) == 0 && (!g_other || (had + 1 == g_draws && *g_other == had + 1)), "another mod's hook there saw every frame, and goes on");
    CHECK(S->unregistered && S->bad == 0, "every native got the cells it takes");
    printf("%d checks, %d failed\n", g_all, g_bad);
    return g_bad != 0;
}
