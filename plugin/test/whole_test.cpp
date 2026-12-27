// The real ViceDrone.asi, loaded beside the stand-ins: on foot, in a car, in the race's drone with and without a radio.
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "fake_vicehook.h"

static int g_bad, g_all;
#define CHECK(c, what) (g_all++, (c) ? void() : (g_bad++, void(printf("FAILED line %d: %s\n", __LINE__, what))))
static State* S;
static void (*g_tick)();
static HANDLE g_pipe = INVALID_HANDLE_VALUE;
static bool g_there;
static uint16_t g_ch[8] = {1024, 1024, 0, 1024, 0, 0, 0, 0};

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
        for (int k = 0; k < 3; k++) S->at[k] += S->v[k] * S->dt;
    }
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    DeleteFileW(L"ViceDrone.ini");
    const HMODULE vh = LoadLibraryW(L"ViceHook.dll");
    S = reinterpret_cast<State* (*)()>(reinterpret_cast<void*>(GetProcAddress(vh, "state")))();
    g_tick = reinterpret_cast<void (*)()>(reinterpret_cast<void*>(GetProcAddress(vh, "tick")));
    const auto unload = reinterpret_cast<void (*)()>(reinterpret_cast<void*>(GetProcAddress(vh, "runUnload")));
    const HMODULE asi = LoadLibraryW(L"ViceDrone.asi");
    CHECK(asi != nullptr, "the plugin loads");
    if (!asi) return 1;

    g_tick();
    CHECK(GetFileAttributesW(L"ViceDrone.ini") != INVALID_FILE_ATTRIBUTES, "it makes its settings file");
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

    S->key = VK_F7, frames(1), S->key = 0, S->holds = S->moves = 0, frames(5);
    CHECK(!S->cam && !S->moves && !S->holds, "F7: the game's own controls");
    S->key = VK_F7, frames(1), S->key = 0, g_ch[2] = 0, frames(3), g_ch[2] = 1300, frames(20);
    CHECK(S->cam && S->moves > 10, "F7 again: the radio");

    CloseHandle(g_pipe), g_there = false, S->moves = 0, frames(5);
    CHECK(!S->cam && !S->moves, "the radio unplugged: the game's again, no hang");
    openPipe(), g_there = true, Sleep(3100), g_ch[2] = 0, frames(5), g_ch[2] = 1300, frames(20);
    CHECK(S->cam && S->moves > 10, "plugged in again: it flies on");

    S->seat = 0, S->moves = 0, frames(1);
    CHECK(!S->cam && !S->moves && S->destroyed == 3, "out of the drone: the camera is gone");
    S->natives = S->holds = 0, frames(1);
    CHECK(S->natives == 2 && !S->holds && S->waited == 500, "and it sleeps again");
    CloseHandle(g_pipe), openPipe();
    WritePrivateProfileStringW(L"radio", L"channels", L"TAER", L".\\ViceDrone.ini");
    S->seat = 200, frames(1), memset(g_ch, 0, 16), g_ch[1] = g_ch[2] = g_ch[3] = 1024, frames(5), g_ch[0] = 1300, S->moves = 0, frames(20);
    CHECK(S->moves > 10, "another channel order, read without a restart");
    unload();
    CHECK(!S->cam, "a reload in flight leaves nothing behind");
    FreeLibrary(asi);
    CHECK(S->unregistered && S->bad == 0, "every native got the cells it takes");
    printf("%d checks, %d failed\n", g_all, g_bad);
    return g_bad != 0;
}
