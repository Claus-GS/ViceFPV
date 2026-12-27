// ViceDrone.asi: the game's own drone races, flown like an FPV drone with a radio. For GTA VI under ViceHook.
//
// Out of the race's drone it does nothing but ask, twice a second, what the player sits in. In it, it opens the radio
// (radio.h), and each frame gives the drone its speed and attitude and moves one script camera (pilot.h, quad.h).
// It changes nothing in the game's code or memory and hooks nothing. It only calls natives, through ViceHook.
#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

#include "pilot.h"
#include "radio.h"
#include "version.h"

namespace {

using quad::Vec;

struct Ent {  // a script entity: two cells
    uint64_t a = 0, b = 0;
    bool valid() const { return a || b; }
    bool operator==(const Ent& o) const { return a == o.a && b == o.b; }
};

// ---- ViceHook ------------------------------------------------------------------------------------------------------

void (*pScriptRegister)(HMODULE, void (*)());
void (*pScriptUnregister)(HMODULE);
void (*pWait)(DWORD);
void (*pInit)(uint64_t);
void (*pPush)(uint64_t);
uint64_t* (*pCall)();
void (*pLog)(const char*);
void (*pDrawText)(const char*, float, float, float, uint32_t, int);
void (*pOnUnload)(HMODULE, void (*)());                // (0.10.0)
BOOL (*pHoldPad)(HMODULE, const char*, uint32_t);      // (0.31.0)
BOOL (*pKeyIsDown)(int);                               // (0.32.0)

HMODULE g_module;

void log(const char* fmt, ...) {
    char line[400] = "ViceDrone.asi: ";
    const size_t n = strlen(line);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line + n, sizeof(line) - n, fmt, ap);
    va_end(ap);
    pLog(line);
}

// ---- natives, by the ids in ViceHook's natives.h -------------------------------------------------------------------

uint64_t bits(float v) {
    uint32_t b;
    memcpy(&b, &v, 4);
    return b;
}
void push(int v) { pPush(static_cast<uint32_t>(v)); }
void push(bool v) { pPush(v ? 1 : 0); }
void push(float v) { pPush(bits(v)); }
void push(Ent e) { pPush(e.a), pPush(e.b); }
void push(Vec v) { pPush(bits(v.x) | bits(v.y) << 32), pPush(bits(v.z)); }
template <class... A>
const uint64_t* call(uint64_t id, A... args) {
    pInit(id);
    (push(args), ...);
    return pCall();
}
float number(uint64_t cell) {
    const auto b = static_cast<uint32_t>(cell);
    float v;
    memcpy(&v, &b, 4);
    return v;
}
Vec vec(const uint64_t* r) { return {number(r[0]), number(r[0] >> 32), number(r[1])}; }
bool yes(const uint64_t* r) { return (r[0] & 0xFF) != 0; }

constexpr uint64_t kRaceDrone = 0xA63BAA8E11CBBCFFull;  // the model dzy200

Ent seat() {
    const uint64_t* r = call(0x6471F11FF69D8A77ull);  // PLAYER_PED_ID
    const Ent me{r[0], r[1]};
    if (!me.valid()) return {};
    r = call(0xE5D157829F6B52FEull, me, false);  // GET_VEHICLE_PED_IS_USING
    return {r[0], r[1]};
}
bool exists(Ent e) { return yes(call(0xD1F0E9882BD42914ull, e)); }                  // DOES_ENTITY_EXIST
uint64_t model(Ent e) { return call(0x6DEF2C9A2589560Cull, e)[0]; }                 // GET_ENTITY_MODEL
float frameTime() { return number(call(0xEB31C3C7A18DFDD6ull)[0]); }                // GET_FRAME_TIME

struct Game {
    Ent drone;
    int cam = -1;

    Vec position() { return vec(call(0x6C660BB25792A0F9ull, drone, true)); }        // GET_ENTITY_COORDS
    Vec rotation() { return vec(call(0x3CD34B701F635079ull, drone, 2)); }           // GET_ENTITY_ROTATION
    float speed() { return number(call(0x5ACC207E04945AEFull, drone)[0]); }         // GET_ENTITY_SPEED
    void point(Vec angles) {
        call(0x0121BBE16337CEB2ull, drone, angles, 2, true);                        // SET_ENTITY_ROTATION
        call(0x6C024422F1CAC1EAull, drone, Vec{});                                  // SET_ENTITY_ANGULAR_VELOCITY
    }
    void move(Vec v) { call(0x91692E90E3664484ull, drone, v); }                     // SET_ENTITY_VELOCITY

    bool plainView() { return yes(call(0xB7CB1BED799F158Eull)); }                   // IS_GAMEPLAY_CAM_RENDERING
    Vec shownFrom() { return vec(call(0x13D4BE90ACAD1FDAull)); }                    // GET_FINAL_RENDERED_CAM_COORD
    bool cameraOn(float lens) {
        cam = static_cast<int>(call(0x15B993B9A8320786ull, int(0x19286A9), false)[0]);  // CREATE_CAMERA
        if (cam < 0) return say("the game gave no camera: its own view stays"), false;
        call(0x77262BD6D89991A6ull, cam, lens);                                     // SET_CAM_FOV
        call(0x8D59EC9B56DBFD7Dull, cam, 0.05f);                                    // SET_CAM_NEAR_CLIP
        call(0x9BE7E061BA0276ECull, cam, 0.f);                                      // SET_CAM_MOTION_BLUR_STRENGTH
        call(0x9EC7FF3778D6A435ull, cam, true);                                     // SET_CAM_ACTIVE
        call(0x1B6BD1B0CCD7EE98ull, true, false, 0, true, false, 0);                // RENDER_SCRIPT_CAMS
        return true;
    }
    void cameraAt(Vec at, Vec angles) {
        call(0x611B6219061182BEull, cam, at, false);                                // SET_CAM_COORD
        call(0xF52878E69C20597Eull, cam, angles, 2, false);                         // SET_CAM_ROT
    }
    void cameraOff(bool back) {
        call(0x9EC7FF3778D6A435ull, cam, false);
        call(0x2802AEBAB1981F49ull, cam, false);                                    // DESTROY_CAM
        if (back) call(0x1B6BD1B0CCD7EE98ull, false, false, 0, true, false, 0);
        cam = -1;
    }
    void say(const char* text) { log("%s", text); }
};

// ---- ViceDrone.ini, beside the .asi. Read each time the player sits down in the drone --------------------------------

const char kDefaults[] =
    "; ViceDrone: the drone races with an FPV radio. Read each time you start a drone race, so no restart is needed.\r\n"
    "\r\n"
    "[radio]\r\n"
    "; The order of the first four channels: A roll, E pitch, T throttle, R yaw. AETR is what ELRS uses.\r\n"
    "channels=AETR\r\n"
    "; Channels that go the wrong way, as letters. Example: reverse=E\r\n"
    "reverse=\r\n"
    "; The channel of your arm switch, 5 to 8. 0: no switch, throttle down arms.\r\n"
    "arm_channel=0\r\n"
    "; The radio's USB id. This one is every EdgeTX and OpenTX radio in USB joystick mode.\r\n"
    "usb=1209:4F54\r\n"
    "\r\n"
    "[rates]\r\n"
    "; Betaflight's Actual rates: center sensitivity, max rate, expo. These are Betaflight's defaults. Put yours in.\r\n"
    "roll=70 670 0\r\n"
    "pitch=70 670 0\r\n"
    "yaw=70 670 0\r\n"
    "; acro, or angle for self-levelling. angle_limit is for angle only.\r\n"
    "mode=acro\r\n"
    "angle_limit=55\r\n"
    "\r\n"
    "[drone]\r\n"
    "; Thrust to weight, top speed in km/h, and gravity (1 is real).\r\n"
    "power=7\r\n"
    "top_speed=140\r\n"
    "gravity=1\r\n"
    "\r\n"
    "[camera]\r\n"
    "; fpv=0 keeps the game's own view. Tilt and field of view in degrees.\r\n"
    "fpv=1\r\n"
    "tilt=25\r\n"
    "fov=90\r\n"
    "\r\n"
    "[keys]\r\n"
    "; Switches between the radio and the game's own controls. It only does something while you are in the race's drone.\r\n"
    "; A Windows key code: 0x76 is F7.\r\n"
    "toggle=0x76\r\n";

wchar_t g_ini[MAX_PATH];

void findIni() {
    // ViceHook runs a copy of the .asi from the temporary folder, and gives the real place here. Should it not: its own.
    wchar_t temp[MAX_PATH] = L"";
    GetTempPathW(MAX_PATH, temp);
    GetModuleFileNameW(g_module, g_ini, MAX_PATH);
    if (*temp && !_wcsnicmp(g_ini, temp, wcslen(temp))) GetModuleFileNameW(GetModuleHandleW(L"ViceHook.dll"), g_ini, MAX_PATH);
    wchar_t* slash = wcsrchr(g_ini, L'\\');
    if (!slash || slash - g_ini > MAX_PATH - 16) return void(*g_ini = 0);
    wcscpy(slash + 1, L"ViceDrone.ini");
    const HANDLE f = CreateFileW(g_ini, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;  // (it is there already)
    DWORD n;
    WriteFile(f, kDefaults, sizeof(kDefaults) - 1, &n, nullptr);
    CloseHandle(f);
}

void text(const wchar_t* section, const wchar_t* key, const wchar_t* otherwise, char* out, int cap) {
    wchar_t w[64];
    GetPrivateProfileStringW(section, key, otherwise, w, 64, g_ini);
    int i = 0;
    for (; i < cap - 1 && w[i]; i++) out[i] = w[i] < 128 ? static_cast<char>(w[i]) : '?';
    out[i] = 0;
}
float value(const wchar_t* section, const wchar_t* key, float otherwise, float least, float most) {
    char t[64];
    text(section, key, L"", t, sizeof(t));
    char* end;
    const float v = strtof(t, &end);
    return end == t || !std::isfinite(v) ? otherwise : std::clamp(v, least, most);
}
quad::Rate rates(const wchar_t* key) {
    char t[64];
    text(L"rates", key, L"", t, sizeof(t));
    quad::Rate r;
    float a, b, c;
    if (sscanf(t, "%f %f %f", &a, &b, &c) == 3 && std::isfinite(a + b + c)) {
        r = {std::clamp(a, 1.f, 1000.f), std::clamp(b, 1.f, 2000.f), std::clamp(c, 0.f, 1.f)};
    } else if (*t) {
        log("rates: \"%s\" should be three numbers: Betaflight's defaults are used", t);
    }
    return r;
}

struct Config {
    pilot::Settings fly;
    int at[4] = {0, 1, 2, 3};  // the channels of roll, pitch, throttle and yaw
    bool back[4] = {};
    int arm = 0, key = VK_F7;
    unsigned vendor = 0x1209, product = 0x4F54;
};

Config readIni() {
    Config c;
    char t[64];
    const char* const kLetters = "AETR";
    text(L"radio", L"channels", L"AETR", t, sizeof(t));
    int at[4], good = strlen(t) == 4;
    for (int i = 0; i < 4 && good; i++) {
        at[i] = -1;
        for (int k = 0; k < 4; k++) if ((t[k] & ~0x20) == kLetters[i]) at[i] = k;
        good = at[i] >= 0;
    }
    if (good) memcpy(c.at, at, sizeof(at));
    else log("channels: \"%s\" should be the letters A, E, T and R: AETR is used", t);
    text(L"radio", L"reverse", L"", t, sizeof(t));
    for (const char* p = t; *p; p++)
        for (int i = 0; i < 4; i++) if ((*p & ~0x20) == kLetters[i]) c.back[i] = true;
    c.arm = int(value(L"radio", L"arm_channel", 0, 0, RadioPort::kChannels));
    text(L"radio", L"usb", L"1209:4F54", t, sizeof(t));
    if (sscanf(t, "%x:%x", &c.vendor, &c.product) != 2) c.vendor = 0x1209, c.product = 0x4F54;
    c.fly.quad.roll = rates(L"roll"), c.fly.quad.pitch = rates(L"pitch"), c.fly.quad.yaw = rates(L"yaw");
    text(L"rates", L"mode", L"acro", t, sizeof(t));
    c.fly.quad.angle = !_stricmp(t, "angle");
    c.fly.quad.angleMost = value(L"rates", L"angle_limit", 55, 10, 80);
    c.fly.quad.power = value(L"drone", L"power", 7, 1.5f, 20);
    c.fly.quad.topSpeed = value(L"drone", L"top_speed", 140, 30, 300) / 3.6f;
    c.fly.quad.gravity = value(L"drone", L"gravity", 1, 0.2f, 3);
    c.fly.camera = value(L"camera", L"fpv", 1, 0, 1) > 0.5f;
    c.fly.tilt = value(L"camera", L"tilt", 25, -30, 80);
    c.fly.lens = value(L"camera", L"fov", 90, 40, 130);
    text(L"keys", L"toggle", L"0x76", t, sizeof(t));
    c.key = int(strtol(t, nullptr, 0));
    return c;
}

// ---- the script ----------------------------------------------------------------------------------------------------

Game g_game;
pilot::Pilot<Game> g_pilot(g_game);
RadioPort g_radio;
Config g_config;
Ent g_other;           // what the player sits in when it isn't the race's drone
ULONGLONG g_lookAt;    // when to look at the seat, or for the radio, again
ULONGLONG g_radioAt;
bool g_wanted = true, g_keyWas, g_radioSaid, g_heardSaid;

bool keyDown(int vk) {
    if (vk < 1 || vk > 254) return false;
    return pKeyIsDown ? pKeyIsDown(vk) != 0 : GetAsyncKeyState(vk) < 0;
}

void hint(pilot::Hint h) {
    const char* t = nullptr;
    switch (h) {
        case pilot::Hint::NO_RADIO: t = "FPV: no radio. Plug it in and pick USB Joystick"; break;
        case pilot::Hint::THROTTLE_DOWN: t = "FPV: throttle down"; break;
        case pilot::Hint::ARM: t = "FPV: arm"; break;
        case pilot::Hint::READY: t = "FPV: ready, throttle up"; break;
        case pilot::Hint::NONE: return;
    }
    pDrawText(t, 0.5f, 0.86f, 0.024f, 0xFFFFFFFFu, 1);
}

pilot::Radio readRadio(ULONGLONG now) {
    if (!g_radio.isOpen() && now >= g_radioAt) {
        g_radioAt = now + 3000;
        if (g_radio.open(g_config.vendor, g_config.product)) log("the radio is connected");
        else if (!g_radioSaid) log("no radio with the USB id %04X:%04X", g_config.vendor, g_config.product), g_radioSaid = true;
    }
    if (g_radio.isOpen() && !g_radio.poll()) log("the radio is gone");
    pilot::Radio r;
    r.there = g_radio.isOpen() && g_radio.heard();
    if (!r.there) return r;
    if (!g_heardSaid) {
        g_heardSaid = true;
        log("channels 1 to 8: %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f", g_radio.channel(0), g_radio.channel(1), g_radio.channel(2),
            g_radio.channel(3), g_radio.channel(4), g_radio.channel(5), g_radio.channel(6), g_radio.channel(7));
    }
    const auto stick = [](int i) { return g_radio.channel(g_config.at[i]) * (g_config.back[i] ? -1.f : 1.f); };
    r.sticks = {stick(0), stick(1), stick(3), (stick(2) + 1) / 2};
    r.armed = !g_config.arm || g_radio.channel(g_config.arm - 1) > 0.3f;
    return r;
}

void leave(bool there) {
    if (!g_game.drone.valid()) return;
    g_pilot.stop(there);
    g_radio.close();
    g_game.drone = {};
    log("out of the race's drone");
}

// One look at things; how long to wait for the next.
DWORD tick() {
    const ULONGLONG now = GetTickCount64();
    if (!g_game.drone.valid()) {
        const Ent e = seat();
        if (!e.valid()) return g_other = {}, 500;
        if (e == g_other) return 500;
        if (model(e) != kRaceDrone) return g_other = e, 500;
        g_game.drone = e, g_other = {};
        g_config = readIni();
        g_radioAt = 0, g_radioSaid = g_heardSaid = false, g_wanted = true, g_keyWas = true, g_lookAt = now + 250;
        g_pilot.sit();
        log("in the race's drone");
    }
    if (!exists(g_game.drone)) return leave(false), 0;
    if (now >= g_lookAt) {
        g_lookAt = now + 250;
        if (!(seat() == g_game.drone)) return leave(true), 0;
    }
    const bool key = keyDown(g_config.key);
    if (key && !g_keyWas) g_wanted = !g_wanted, log(g_wanted ? "the radio flies" : "the game's own controls");
    g_keyWas = key;
    g_pilot.frame(readRadio(now), g_config.fly, g_wanted, std::clamp(frameTime(), 0.f, 0.5f));
    // Should the game take the radio for a pad: its sticks don't also steer the drone. (For this frame, by ViceHook.)
    if (g_pilot.flying() && pHoldPad) pHoldPad(g_module, "ViceDrone", 0xF0000);  // both triggers, both sticks
    hint(g_pilot.hint());
    return 0;
}

void onUnload() { leave(exists(g_game.drone)); }

void scriptMain() {
    findIni();
    if (pOnUnload) pOnUnload(g_module, onUnload);
    log("%s loaded", VD_VERSION_STR);
    for (;;) pWait(tick());
}

template <class F>
bool find(HMODULE from, const char* name, F& out) {
    out = reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(from, name)));
    return out != nullptr;
}
bool resolve() {
    const HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
    if (!vh) return false;
    find(vh, "unloadHandlerRegister", pOnUnload), find(vh, "holdGamePad", pHoldPad), find(vh, "keyIsDown", pKeyIsDown);
    return find(vh, "scriptRegister", pScriptRegister) && find(vh, "scriptUnregister", pScriptUnregister) &&
           find(vh, "scriptWait", pWait) && find(vh, "nativeInit", pInit) && find(vh, "nativePush64", pPush) &&
           find(vh, "nativeCall", pCall) && find(vh, "logLine", pLog) && find(vh, "drawText", pDrawText);
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID closing) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        if (resolve()) pScriptRegister(module, scriptMain);
    } else if (reason == DLL_PROCESS_DETACH && !closing) {
        g_radio.close();
        if (pScriptUnregister) pScriptUnregister(module);
    }
    return TRUE;
}
