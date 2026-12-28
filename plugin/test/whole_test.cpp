// The real ViceDrone.asi, loaded beside the stand-ins: on foot, in a car, in the race's drone with and without a radio.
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
static uint16_t g_ch[8] = {1024, 1024, 0, 1024, 0, 0, 0, 0};

static void (*g_key)(int, bool);
static void type(int vk);
static void hold(uint16_t pad, int n);
static std::string ini(const wchar_t* section, const wchar_t* key) {
    char t[64];
    wchar_t w[64];
    GetPrivateProfileStringW(section, key, L"?", w, 64, L".\\ViceDrone.ini");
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
            memcpy(r + 4, g_ch, 16);
            DWORD w;
            WriteFile(g_pipe, r, 20, &w, nullptr);
        }
        S->text[0] = 0;
        g_tick();
        for (int k = 0; k < 3; k++) S->at[k] += S->v[k] * S->dt * float(1 + S->skip);
    }
}

static void type(int vk) { g_key(vk, false), frames(1), g_key(vk, true), frames(1); }
static void hold(uint16_t pad, int n) { S->pad = pad, frames(n), S->pad = 0, frames(2); }

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    // an ini that began in 0.1.0 and went through 0.3.0 to 0.5.0, as the first player's did
    DeleteFileW(L"ViceDrone.ini");
    WritePrivateProfileStringW(L"drone", L"weight", L"85", L".\\ViceDrone.ini");
    WritePrivateProfileStringW(L"drone", L"thrust", L"663", L".\\ViceDrone.ini");
    WritePrivateProfileStringW(L"drone", L"top_speed", L"110", L".\\ViceDrone.ini");
    WritePrivateProfileStringW(L"drone", L"flight", L"simulated", L".\\ViceDrone.ini");
    WritePrivateProfileStringW(L"tune", L"roll", L"75 134 50", L".\\ViceDrone.ini");
    WritePrivateProfileStringW(L"rates", L"roll", L"300 1500 0.9", L".\\ViceDrone.ini");
    WritePrivateProfileStringW(L"radio", L"channels", L"AETR", L".\\ViceDrone.ini");
    WritePrivateProfileStringW(L"radio", L"arm_channel", L"6", L".\\ViceDrone.ini");
    WritePrivateProfileStringW(L"direct", L"power", L"15", L".\\ViceDrone.ini");
    WritePrivateProfileStringW(L"camera", L"tilt", L"35", L".\\ViceDrone.ini");
    const HMODULE vh = LoadLibraryW(L"ViceHook.dll");
    S = reinterpret_cast<State* (*)()>(reinterpret_cast<void*>(GetProcAddress(vh, "state")))();
    g_tick = reinterpret_cast<void (*)()>(reinterpret_cast<void*>(GetProcAddress(vh, "tick")));
    g_key = reinterpret_cast<void (*)(int, bool)>(reinterpret_cast<void*>(GetProcAddress(vh, "key")));
    const auto unload = reinterpret_cast<void (*)()>(reinterpret_cast<void*>(GetProcAddress(vh, "runUnload")));
    const HMODULE asi = LoadLibraryW(L"ViceDrone.asi");
    CHECK(asi != nullptr, "the plugin loads");
    if (!asi) return 1;

    g_tick();
    CHECK(GetFileAttributesW(L"ViceDrone.ini") != INVALID_FILE_ATTRIBUTES, "it makes its settings file");
    CHECK(ini(L"camera", L"tilt") == "35" && ini(L"radio", L"channels") == "AETR", "an older file keeps its camera and channels");
    for (const wchar_t* section : {L"rates", L"drone", L"direct", L"tune"}) for (const wchar_t* key : {L"roll", L"power", L"weight", L"flight", L"turn"})
        CHECK(ini(section, key) == "?", "the lines of rates and drones are gone");
    CHECK(ini(L"radio", L"arm_channel") == "?", "and the arm switch's");
    CHECK(S->textures == 5 && S->fonts == 3 && GetFileAttributesW(L"ViceDrone\\Barlow-OFL.txt") != INVALID_FILE_ATTRIBUTES, "and its pictures and fonts");
    S->natives = 0, g_tick();
    CHECK(S->natives == 2 && S->waited == 500, "on foot: two natives, twice a second");
    S->seat = 100, g_tick(), S->natives = 0, g_tick();
    CHECK(S->natives == 2 && S->waited == 500, "in a car the same");
    CHECK(!S->moves && !S->holds && !S->cam, "and nothing else");

    S->seat = 200, frames(3);
    CHECK(!S->cam && !S->moves && !S->holds, "the drone still under the map: left alone");
    S->at[2] = 30, frames(5);
    CHECK(strstr(S->text, "no radio") && !S->moves && !S->holds, "no radio: it says so, and the pad flies as ever");

    openPipe(), g_there = true;
    Sleep(3100);  // (it looks for a radio every three seconds)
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
    // the cross
    S->rects = 0, frames(1);
    CHECK(S->rects == 4, "a cross in the middle of the picture");
    // the menu
    S->panels = 0, hold(0x0008, 60), hold(0x0200, 60);
    CHECK(!S->panels && !S->owner, "D-pad right alone, or R1 alone, opens nothing");
    hold(0x0208, 20);
    CHECK(!S->panels, "nor both for a moment");
    S->moves = 0, hold(0x0208, 40);
    CHECK(S->images && S->images % 3 == 0, "its banner and two icons");
    CHECK(S->panels && S->owner && S->cam, "R1 and D-pad right held: the menu, over the drone's view");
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
    openPipe(), g_there = true, Sleep(3100), g_ch[2] = 0, frames(5), g_ch[2] = 1300, frames(20);
    CHECK(S->cam && S->moves > 10, "plugged in again: it flies on");

    S->seat = 0, Sleep(300), S->moves = 0, frames(1);
    CHECK(!S->cam && !S->moves && S->destroyed == 3 && !S->hidden, "out of the drone: the camera is gone");
    S->natives = S->holds = 0, frames(1);
    CHECK(S->natives == 2 && !S->holds && S->waited == 500, "and it sleeps again");
    CloseHandle(g_pipe), openPipe();
    Sleep(20);
    S->rects = 0, frames(1);
    CHECK(!S->rects, "no cross out of the drone");
    WritePrivateProfileStringW(L"camera", L"cross", L"0", L".\\ViceDrone.ini");
    WritePrivateProfileStringW(L"radio", L"channels", L"TAER", L".\\ViceDrone.ini");
    S->seat = 200, frames(1), memset(g_ch, 0, 16), g_ch[1] = g_ch[2] = g_ch[3] = 1024, frames(5), g_ch[0] = 1300, S->moves = 0, frames(20);
    CHECK(S->moves > 10, "another channel order, read without a restart");
    S->rects = 0, frames(5);
    CHECK(!S->rects && S->cam, "cross=0: no cross");
    unload();
    CHECK(!S->cam, "a reload in flight leaves nothing behind");
    FreeLibrary(asi);
    CHECK(S->unregistered && S->bad == 0, "every native got the cells it takes");
    printf("%d checks, %d failed\n", g_all, g_bad);
    return g_bad != 0;
}
