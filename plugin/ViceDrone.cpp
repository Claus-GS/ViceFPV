// ViceDrone.asi: the game's own drone races, flown like an FPV drone with a radio. For GTA VI under ViceHook.
//
// Out of the race's drone it does nothing but ask, twice a second, what the player sits in. In it, it opens the radio
// (radio.h), and each frame gives the drone its speed and attitude and turns one script camera (pilot.h, quad.h). The
// menu (menu.h) opens there only.
// It changes nothing in the game's code or memory and hooks nothing. It only calls natives, through ViceHook.
#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <utility>
#include <vector>

#include "menu.h"
#include "pilot.h"
#include "radio.h"
#include "settings.h"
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
void (*pDrawRect)(float, float, float, float, uint32_t);
void (*pDrawGradient)(float, float, float, float, uint32_t, uint32_t, int, float, float);  // (0.24.0)
void (*pDrawPoly)(const float*, int, uint32_t);
void (*pDrawTextFont)(const char*, float, float, float, uint32_t, int, int);
void (*pDrawImage)(int, float, float, float, float, float);
int (*pCreateTexture)(const char*);
int (*pCreateFont)(const char*, int, BOOL);
void (*pPreload)(const int*, int);
int (*pPadKind)();                                     // 1 Xbox, 2 PlayStation, 3 another, 0 none yet
using KeyHandler = void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
void (*pKeysOn)(KeyHandler);
void (*pKeysOff)(KeyHandler);
void (*pBlock)(uint32_t);                              // 1 the keyboard, 2 the pad's D-pad, Cross and Circle
constexpr uint32_t kKeyboard = 1, kPadNav = 2, kPadNavButtons = 0x300F;
constexpr WORD kPadUp = 1, kPadDown = 2, kPadLeft = 4, kPadRight = 8, kPadArrows = 15, kPadL1 = 0x100, kPadR1 = 0x200,
               kPadA = 0x1000, kPadB = 0x2000, kPadX = 0x4000;
struct PadState { WORD buttons; BYTE triggers[2]; SHORT sticks[4]; };
BOOL (*pPad)(PadState*);                               // (0.6.0)
int (*pOwnInput)(HMODULE, const char*, uint32_t);      // (0.21.0)
BOOL (*pDisownInput)(int);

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
    bool cameraOn(float lens, Vec nose) {
        cam = static_cast<int>(call(0x15B993B9A8320786ull, int(0x19286A9), false)[0]);  // CREATE_CAMERA
        if (cam < 0) return say("the game gave no camera: its own view stays"), false;
        call(0x77262BD6D89991A6ull, cam, lens);                                     // SET_CAM_FOV
        call(0x8D59EC9B56DBFD7Dull, cam, 0.05f);                                    // SET_CAM_NEAR_CLIP
        call(0x9BE7E061BA0276ECull, cam, 0.f);                                      // SET_CAM_MOTION_BLUR_STRENGTH
        call(0x904F5A6D023F2080ull, cam, drone, nose, true);                        // ATTACH_CAM_TO_ENTITY, in its axes
        call(0x9EC7FF3778D6A435ull, cam, true);                                     // SET_CAM_ACTIVE
        call(0x1B6BD1B0CCD7EE98ull, true, false, 0, true, false, 0);                // RENDER_SCRIPT_CAMS
        return true;
    }
    void cameraAt(Vec at, Vec angles) {
        call(0x611B6219061182BEull, cam, at, false);                                // SET_CAM_COORD
        cameraTurn(angles);
    }
    void cameraTurn(Vec angles) { call(0xF52878E69C20597Eull, cam, angles, 2, false); }  // SET_CAM_ROT
    void cameraLoose() { call(0x14AA6AA9FA4BE224ull, cam); }                        // DETACH_CAM
    void lens(float degrees) { call(0x77262BD6D89991A6ull, cam, degrees); }
    void show(bool on) { call(0x37B27ED0E86B4B03ull, drone, on); }                  // SET_ENTITY_VISIBLE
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
    "; ViceDrone: the drone races with an FPV radio. The menu (R1 and D-pad right held, or F9, in a drone race) changes\r\n"
    "; all but the usb and prop lines. What you change here counts from the next drone race on, without a restart.\r\n"
    "\r\n"
    "[radio]\r\n"
    "; The order of the first four channels: A roll, E pitch, T throttle, R yaw. AETR is what ELRS uses.\r\n"
    "; Or four numbers: the channels of roll, pitch, throttle and yaw.\r\n"
    "channels=AETR\r\n"
    "; Channels that go the wrong way, as letters. Example: reverse=E\r\n"
    "reverse=\r\n"
    "; The channel of your arm switch, 5 to 8; -5 to -8 when its low end arms. 0: no switch, throttle down arms.\r\n"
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
    "; flight=direct is smooth and simple, and uses [direct]. flight=simulated is a KayouMini 2.5 with motors and PIDs, and uses\r\n"
    "; the lines below and [tune]. Gravity is for both.\r\n"
    "flight=direct\r\n"
    "; Weight ready to fly and thrust of all motors in grams, top speed in km/h, gravity (1 is real). prop: the speed at which\r\n"
    "; the props stop pulling, km/h. These are a KayouMini 2.5's: 1103 8000 kV, 2.5 inch props, 2S.\r\n"
    "weight=85\r\n"
    "thrust=663\r\n"
    "top_speed=110\r\n"
    "prop=165\r\n"
    "gravity=1\r\n"
    "\r\n"
    "[direct]\r\n"
    "; Thrust to weight, top speed in km/h, and how late the turn and the motors follow, in ms. The menu has ready drones.\r\n"
    "power=7\r\n"
    "top_speed=140\r\n"
    "turn=25\r\n"
    "motors=35\r\n"
    "\r\n"
    "[tune]\r\n"
    "; Betaflight's P, I and D. These are Kayou Frames' for the KayouMini. tpa and idle in percent.\r\n"
    "roll=75 134 50\r\n"
    "pitch=78 141 57\r\n"
    "yaw=75 134 0\r\n"
    "tpa=65\r\n"
    "idle=7\r\n"
    "\r\n"
    "[camera]\r\n"
    "; fpv=0 keeps the game's own view. Tilt and field of view in degrees.\r\n"
    "fpv=1\r\n"
    "tilt=25\r\n"
    "fov=90\r\n"
    "; 1: the drone's own body isn't drawn while you look through its camera.\r\n"
    "hide_drone=1\r\n"
    "; 1: a small cross in the middle of the FPV picture.\r\n"
    "cross=1\r\n"
    "\r\n"
    "[keys]\r\n"
    "; toggle switches between the radio and the game's own controls. Both only do something in the race's drone.\r\n"
    "; Windows key codes: 0x76 is F7, 0x78 is F9.\r\n"
    "toggle=0x76\r\n"
    "menu=0x78\r\n"
    "\r\n"
    "[pad]\r\n"
    "; The same on the pad: two buttons or more, held together for half a second. none: not on the pad.\r\n"
    "; L1 R1 L3 R3 Up Down Left Right Cross Circle Square Triangle Share\r\n"
    "menu=R1 + Right\r\n"
    "toggle=none\r\n";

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

using settings::Config;

void tune(const wchar_t* key, quad::Pid& at) {
    char t[64];
    text(L"tune", key, L"", t, sizeof(t));
    float p, i, d;
    if (sscanf(t, "%f %f %f", &p, &i, &d) == 3 && std::isfinite(p + i + d))
        at = {std::clamp(p, 1.f, 250.f), std::clamp(i, 0.f, 250.f), std::clamp(d, 0.f, 250.f)};
    else if (*t) log("tune: \"%s\" should be three numbers, P, I and D: the KayouMini's are used", t);
}

Config readIni() {
    Config c;
    char t[64];
    text(L"radio", L"channels", L"AETR", t, sizeof(t));
    if (!settings::channelsFrom(t, c.at)) log("channels: \"%s\" should be the letters A, E, T and R: AETR is used", t);
    text(L"radio", L"reverse", L"", t, sizeof(t));
    for (const char* p = t; *p; p++)
        for (int i = 0; i < 4; i++) if ((*p & ~0x20) == settings::letters()[i]) c.back[i] = true;
    c.arm = int(value(L"radio", L"arm_channel", 0, -RadioPort::kChannels, RadioPort::kChannels));
    text(L"radio", L"usb", L"1209:4F54", t, sizeof(t));
    if (sscanf(t, "%x:%x", &c.vendor, &c.product) != 2) c.vendor = 0x1209, c.product = 0x4F54;
    c.fly.quad.roll = rates(L"roll"), c.fly.quad.pitch = rates(L"pitch"), c.fly.quad.yaw = rates(L"yaw");
    text(L"rates", L"mode", L"acro", t, sizeof(t));
    c.fly.quad.angle = !_stricmp(t, "angle");
    c.fly.quad.angleMost = value(L"rates", L"angle_limit", 55, 10, 80);
    quad::Setup& q = c.fly.quad;
    text(L"drone", L"flight", L"direct", t, sizeof(t));
    q.simulated = !_stricmp(t, "simulated");
    q.power = value(L"direct", L"power", value(L"drone", L"power", 7, 1.5f, 20), 1.5f, 20);
    q.turnLag = value(L"direct", L"turn", 25, 10, 100), q.pushLag = value(L"direct", L"motors", 35, 10, 150);
    text(L"drone", L"weight", L"", t, sizeof(t));
    // (before 0.3.0 [drone] top_speed was what [direct] top_speed is now)
    q.quick = value(L"direct", L"top_speed", *t ? 140 : value(L"drone", L"top_speed", 140, 30, 300), 30, 300) / 3.6f;
    if (*t) {
        const quad::Setup u;
        q.weight = value(L"drone", L"weight", u.weight, 40, 1000);
        q.thrust = std::max(value(L"drone", L"thrust", u.thrust, 100, 8000), q.weight * 1.5f);
        q.topSpeed = value(L"drone", L"top_speed", 110, 30, 300) / 3.6f;
        q.prop = std::max(value(L"drone", L"prop", 165, 40, 600) / 3.6f, q.topSpeed * 1.2f);
        q.tpa = value(L"tune", L"tpa", u.tpa, 0, 100), q.idle = value(L"tune", L"idle", u.idle, 2, 20);
        tune(L"roll", q.tuneRoll), tune(L"pitch", q.tunePitch), tune(L"yaw", q.tuneYaw);
    }  // (else from before 0.3.0: the simulated drone is the KayouMini, and upgrade() writes that down)
    c.fly.quad.gravity = value(L"drone", L"gravity", 1, 0.2f, 3);
    c.fly.camera = value(L"camera", L"fpv", 1, 0, 1) > 0.5f;
    c.fly.tilt = value(L"camera", L"tilt", 25, -30, 80);
    c.fly.lens = value(L"camera", L"fov", 90, 40, 130);
    c.fly.hide = value(L"camera", L"hide_drone", 1, 0, 1) > 0.5f;
    c.fly.cross = value(L"camera", L"cross", 1, 0, 1) > 0.5f;
    text(L"keys", L"toggle", L"0x76", t, sizeof(t));
    c.key = int(strtol(t, nullptr, 0));
    text(L"keys", L"menu", L"0x78", t, sizeof(t));
    c.menuKey = int(strtol(t, nullptr, 0));
    text(L"pad", L"menu", L"R1 + Right", t, sizeof(t));
    if (!settings::padFrom(t, c.padMenu)) log("[pad] menu: \"%s\" should be two buttons or more: R1 + Right is used", t);
    text(L"pad", L"toggle", L"none", t, sizeof(t));
    if (!settings::padFrom(t, c.padToggle)) log("[pad] toggle: \"%s\" should be two buttons or more, or none", t);
    return c;
}

// A file from before 0.6.0 gets the lines it lacks. Rates, camera and controls stay as they are.
void upgrade(const Config& c) {
    char t[64];
    text(L"drone", L"flight", L"", t, sizeof(t));
    if (*t) return;
    settings::lines(c, [](const char* section, const char* key, const std::string& t) {
        if (strcmp(section, "drone") && strcmp(section, "direct") && strcmp(section, "tune")) return;
        const auto wide = [](const std::string& a) { return std::wstring(a.begin(), a.end()); };
        WritePrivateProfileStringW(wide(section).c_str(), wide(key).c_str(), wide(t).c_str(), g_ini);
    });
    WritePrivateProfileStringW(L"drone", L"power", nullptr, g_ini);
    log("flight is direct again, as in 0.2.0. The simulated KayouMini is on the menu's Drone page");
}

// ---- the menu's pictures and letters ---------------------------------------------------------------------------------

// ViceHook wants files. They are in the .asi, and are put into the folder ViceDrone beside the ini.
constexpr const char* kFiles[] = {"banner.png", "icon-rates.png", "icon-rates-on.png", "icon-drone.png", "icon-drone-on.png", "icon-tune.png",
                                  "icon-tune-on.png", "icon-camera.png", "icon-camera-on.png", "icon-controls.png", "icon-controls-on.png",
                                  "BarlowSemiCondensed-SemiBold.ttf", "BarlowSemiCondensed-Medium.ttf", "Yellowtail-Regular.ttf",
                                  "Barlow-OFL.txt", "Yellowtail-LICENSE.txt"};  // (numbered from 101 in ViceDrone.rc, in this order)
constexpr int kPictures = 11;
int g_picture[kPictures];
int g_font[panel::kFonts];

// The file's full path if it is there as it should be, or could be written; else empty.
std::string unpack(int i) {
    const HRSRC r = FindResourceW(g_module, MAKEINTRESOURCEW(101 + i), MAKEINTRESOURCEW(10));
    const HGLOBAL h = r ? LoadResource(g_module, r) : nullptr;
    const void* from = h ? LockResource(h) : nullptr;
    const DWORD size = r ? SizeofResource(g_module, r) : 0;
    if (!from || !*g_ini) return {};
    std::wstring path = g_ini;
    path.resize(path.size() - 4);  // (.ini)
    CreateDirectoryW(path.c_str(), nullptr);
    path += L'\\';
    for (const char* p = kFiles[i]; *p; p++) path += wchar_t(*p);
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a) || a.nFileSizeHigh || a.nFileSizeLow != size) {
        const HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return {};
        DWORD n = 0;
        const bool good = WriteFile(f, from, size, &n, nullptr) && n == size;
        CloseHandle(f);
        if (!good) return {};
    }
    char t[MAX_PATH * 3] = "";
    WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, t, sizeof(t), nullptr, nullptr);
    return t;
}

void loadLook() {
    int missing = 0;
    for (int i = 0; i < int(sizeof(kFiles) / sizeof(kFiles[0])); i++) {
        const std::string path = unpack(i);
        const int font = i - kPictures;
        int id = 0;
        if (i < kPictures) id = g_picture[i] = path.empty() ? -1 : pCreateTexture(path.c_str());
        else if (font < panel::kFonts) id = g_font[font] = path.empty() ? -1 : pCreateFont(path.c_str(), 0, FALSE);
        missing += path.empty() || id < 0;
    }
    if (missing) log("%d of the menu's pictures and fonts can't be loaded: it does without", missing);
}

uint64_t iniTime() {  // when it was last written
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(g_ini, GetFileExInfoStandard, &a)) return 0;
    return uint64_t(a.ftLastWriteTime.dwHighDateTime) << 32 | a.ftLastWriteTime.dwLowDateTime;
}

// Writes what differs between WAS and NOW. The file's notes and other lines stay.
void writeIni(const Config& was, const Config& now) {
    std::vector<std::string> old;
    settings::lines(was, [&](const char*, const char*, const std::string& t) { old.push_back(t); });
    size_t i = 0;
    int wrote = 0, failed = 0;
    settings::lines(now, [&](const char* section, const char* key, const std::string& t) {
        if (old[i++] == t) return;
        const auto wide = [](const std::string& a) { return std::wstring(a.begin(), a.end()); };  // (plain letters only)
        (WritePrivateProfileStringW(wide(section).c_str(), wide(key).c_str(), wide(t).c_str(), g_ini) ? wrote : failed)++;
    });
    if (failed) log("ViceDrone.ini can't be written: the changes last until the game closes");
    else if (wrote) log("%d settings saved", wrote);
}

// ---- the script ----------------------------------------------------------------------------------------------------

Game g_game;
pilot::Pilot<Game> g_pilot(g_game);
RadioPort g_radio;
Config g_config, g_saved;  // the settings, and as the ini has them
uint64_t g_iniTime;
menu::Menu g_menu;
Ent g_other;           // what the player sits in when it isn't the race's drone
ULONGLONG g_lookAt;    // when to look at the seat, or for the radio, again
ULONGLONG g_radioAt;
bool g_wanted = true, g_radioSaid, g_heardSaid;
RadioPort::Why g_why = RadioPort::Why::NOT_THERE;

// ---- keys and the pad, in the race's drone only ----------------------------------------------------------------------

int g_pressed, g_heldKey;     // the keyboard key pressed since the last frame; the one held
WORD g_padWas;
bool g_padFree;               // all let go since the menu opened
bool g_onKeys;                // the keyboard was used last, not the pad
float g_menuHeld, g_toggleHeld;
int g_owner;                  // the menu's place in ViceHook's list of who has the buttons

void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL, BOOL up) {
    if (key < 8 || (key >= VK_GAMEPAD_A && key <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT)) return;  // (the pad: getPadState)
    if (!up) g_pressed = g_heldKey = int(key);
    else if (int(key) == g_heldKey) g_heldKey = 0;
}

menu::Move moveOf(int key) {
    switch (key) {
        case VK_UP: return menu::UP;
        case VK_DOWN: return menu::DOWN;
        case VK_LEFT: return menu::LEFT;
        case VK_RIGHT: return menu::RIGHT;
        case VK_RETURN: return menu::OK;
        case VK_ESCAPE: case VK_BACK: return menu::BACK;
        case VK_PRIOR: return menu::PAGE_BACK;
        case VK_NEXT: case VK_TAB: return menu::PAGE_ON;
        case VK_DELETE: return menu::RESET;
    }
    return menu::NOTHING;
}
menu::Move moveOfPad(WORD b) {
    if (b & kPadUp) return menu::UP;
    if (b & kPadDown) return menu::DOWN;
    if (b & kPadLeft) return menu::LEFT;
    if (b & kPadRight) return menu::RIGHT;
    if (b & kPadA) return menu::OK;
    if (b & kPadB) return menu::BACK;
    if (b & kPadL1) return menu::PAGE_BACK;
    if (b & kPadR1) return menu::PAGE_ON;
    if (b & kPadX) return menu::RESET;
    return menu::NOTHING;
}

// True once when all of COMBO and nothing else has been held for half a second.
bool combo(uint32_t combo, WORD pad, float& held, float time) {
    if (!combo || pad != combo) return held = 0, false;
    const float was = held;
    held += time;
    return was < 0.5f && held >= 0.5f;
}

float g_shape = 16.f / 9;  // the game window's width over its height

struct Canvas {
    void box(float x, float y, float w, float h, uint32_t rgba, float round, float line) {
        if (round > 0 || line > 0) pDrawGradient(x, y, w, h, rgba, rgba, 0, round, line);
        else pDrawRect(x, y, w, h, rgba);
    }
    void shape(const float* xy, int n, uint32_t rgba) { pDrawPoly(xy, n, rgba); }
    bool has(panel::Font f) const { return g_font[f] >= 0; }
    void text(const char* t, float x, float y, float size, uint32_t rgba, int align, panel::Font f) {
        pDrawTextFont(t, x, y, size, rgba, align, has(f) ? g_font[f] : 1);  // (1: Impact)
    }
    bool image(const char* name, float x, float y, float w, float h) {
        for (int i = 0; i < kPictures; i++)
            if (!strcmp(name, kFiles[i])) return g_picture[i] >= 0 && (pDrawImage(g_picture[i], x, y, w, h, 1), true);
        return false;
    }
    float shape_of_window() const { return g_shape; }
};

void openMenu() {
    g_menu.open(), g_padFree = false, g_onKeys = !g_padWas;
    if (!g_owner && pOwnInput) g_owner = pOwnInput(g_module, "ViceDrone's menu", kKeyboard | kPadNav);
}
void save() {
    writeIni(g_saved, g_config);
    g_saved = g_config, g_iniTime = iniTime();
}
void giveInputBack() {
    if (g_owner && pDisownInput) pDisownInput(g_owner);
    g_owner = 0;
}

// The keys, the menu and its buttons, for one frame.
void controls(float time) {
    PadState p{};
    if (pPad) pPad(&p);
    const WORD pad = p.buttons, fresh = pad & ~g_padWas;
    const int key = std::exchange(g_pressed, 0);
    g_padWas = pad;
    if (!g_menu.isOpen()) {
        // The game and other mods get the buttons back once those that closed the menu are let go.
        if (g_owner && !pad && !g_heldKey) giveInputBack();
        if ((key && key == g_config.key) || combo(g_config.padToggle, pad, g_toggleHeld, time))
            g_wanted = !g_wanted, log(g_wanted ? "the radio flies" : "the game's own controls");
        if ((key && key == g_config.menuKey) || combo(g_config.padMenu, pad, g_menuHeld, time)) return openMenu();
        // The menu's D-pad button isn't the game's while the other one is held.
        const uint32_t nav = g_config.padMenu & kPadNavButtons, rest = g_config.padMenu & ~kPadNavButtons;
        if (nav && rest && (pad & rest) == rest && (g_pilot.flying() || (pad & nav))) pBlock(kPadNav);
        return;
    }
    if (!g_owner) pBlock(kKeyboard | kPadNav);
    if (pHoldPad) pHoldPad(g_module, "ViceDrone", 0xF30F);  // L1, R1 and Square too, where ViceHook can
    menu::Input in;
    if (!pad) g_padFree = true;
    if (key || pad) g_onKeys = key != 0;
    const int kind = pPadKind ? pPadKind() : 0;
    in.prompts = g_onKeys ? panel::Prompts::KEYS : kind == 1 || kind == 3 ? panel::Prompts::XBOX : panel::Prompts::PLAYSTATION;
    in.key = key, in.pad = pad, in.time = time;
    in.press = moveOf(key), in.held = moveOf(g_heldKey);
    if (g_padFree) {
        if (in.press == menu::NOTHING) in.press = moveOfPad(fresh);
        if (in.held == menu::NOTHING) in.held = moveOfPad(pad & kPadArrows);
    }
    if (in.held < menu::UP || in.held > menu::RIGHT) in.held = menu::NOTHING;
    in.radio = g_radio.isOpen() && g_radio.heard();
    for (int i = 0; i < settings::kChannels; i++) in.channels[i] = g_radio.channel(i);
    in.missing = g_radio.isOpen() ? "The radio is there but sends nothing" : g_why == RadioPort::Why::STORAGE ? "It looks set to USB Storage" :
                 g_why == RadioPort::Why::SERIAL ? "It may be set to USB Serial" : g_why == RadioPort::Why::REFUSED ? "Windows won't open the radio" :
                 "No radio on USB";
    if (key && key == g_config.menuKey && !g_menu.binding()) g_menu.close();
    else g_menu.frame(in, g_config);
    if (!g_menu.isOpen()) return save();
    Canvas to;
    g_menu.draw(to, g_config, in);
}

// ---- what it cost, for ViceHook.log ----------------------------------------------------------------------------------

struct Cost {
    LONGLONG began, last;
    double unit, own, most, longest;  // ms
    int frames, slow, slowEarly;
    static LONGLONG clock() { LARGE_INTEGER t; return QueryPerformanceCounter(&t), t.QuadPart; }
    void start() {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        *this = {}, unit = 1000.0 / double(f.QuadPart), began = clock();
    }
    void frame(LONGLONG from) {
        const LONGLONG now = clock();
        const double mine = double(now - from) * unit, gap = last ? double(from - last) * unit : 0;
        last = from, frames++, own += mine;
        if (mine > most) most = mine;
        if (gap > longest) longest = gap;
        if (gap > 25) slow++, slowEarly += double(now - began) * unit < 10000;
    }
    void say() const {
        if (frames < 60) return;
        log("%d frames, %.1f a second; over 25 ms: %d, %d of them in the first 10 s, the longest %.0f ms. This mod: %.0f us a frame, the most %.0f",
            frames, frames * 1000.0 / (double(last - began) * unit), slow, slowEarly, longest, own * 1000 / frames, most * 1000);
    }
};
Cost g_cost;

void lookAtWindow() {
    const HWND w = GetForegroundWindow();
    DWORD whose = 0;
    RECT r;
    if (w && GetWindowThreadProcessId(w, &whose) && whose == GetCurrentProcessId() && GetClientRect(w, &r) && r.right > 0 && r.bottom > 0)
        g_shape = float(r.right) / float(r.bottom);
}

// White over a dark edge, so it shows against the sky and the ground.
void cross() {
    constexpr float arm = 0.011f, half = 0.0011f, edge = 0.0011f;  // parts of the window's height
    const auto bar = [](float across, float down, uint32_t rgba) {
        pDrawRect(0.5f - across / g_shape, 0.5f - down, 2 * across / g_shape, 2 * down, rgba);
    };
    bar(arm + edge, half + edge, 0x00000080), bar(half + edge, arm + edge, 0x00000080);
    bar(arm, half, 0xFFFFFFE6), bar(half, arm, 0xFFFFFFE6);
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
        g_radioAt = now + (g_menu.isOpen() ? 1000 : 3000);
        if (g_radio.open(g_config.vendor, g_config.product)) log("the radio is connected");
        else if (!g_radioSaid || g_menu.isOpen()) {  // (the look at all of USB isn't for a frame in flight)
            const auto why = g_radio.why(g_config.vendor, g_config.product);
            if (!g_radioSaid || why != g_why)
                log("no radio with the USB id %04X:%04X: %s (%lu)", g_config.vendor, g_config.product,
                    why == RadioPort::Why::STORAGE ? "one seems to be in USB storage mode" : why == RadioPort::Why::SERIAL ? "one may be in USB serial mode" :
                    why == RadioPort::Why::REFUSED ? "it is there, but Windows won't open it" : "nothing like it is plugged in", g_radio.error());
            g_why = why, g_radioSaid = true;
        }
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
    const int arm = g_config.arm;
    r.armed = !arm || (arm > 0 ? g_radio.channel(arm - 1) > 0.3f : g_radio.channel(-arm - 1) < -0.3f);
    r.held = g_menu.isOpen();
    return r;
}

const char* droneName() {
    const int m = settings::model(g_config);
    return g_config.fly.quad.simulated ? "the motor simulation" : m < 0 ? "the player's own" : settings::kModels[m].name;
}

void leave(bool there) {
    if (!g_game.drone.valid()) return;
    g_pilot.stop(there);
    g_radio.close();
    pKeysOff(onKey);
    if (g_menu.isOpen()) g_menu.close(), save();
    giveInputBack();
    g_game.drone = {};
    g_cost.say();
    // Does the game let the fast ones be that fast?
    log("%s: asked for %.0f km/h at most, the game gave %.0f", droneName(), g_pilot.asked() * 3.6f, g_pilot.given() * 3.6f);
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
        g_cost.start();
        if (const uint64_t t = iniTime(); t != g_iniTime) g_config = g_saved = readIni(), g_iniTime = t;
        g_radioAt = 0, g_radioSaid = g_heardSaid = false, g_wanted = true, g_lookAt = now + 250;
        if (pPreload) pPreload(g_picture, kPictures);
        g_pressed = g_heldKey = 0, g_padWas = 0xFFFF, g_menuHeld = g_toggleHeld = 0;
        pKeysOn(onKey);
        g_pilot.sit();
        log("in the race's drone: %s", droneName());
    }
    const LONGLONG from = Cost::clock();
    if (!exists(g_game.drone)) return leave(false), 0;
    if (now >= g_lookAt) {
        g_lookAt = now + 250;
        lookAtWindow();
        if (!(seat() == g_game.drone)) return leave(true), 0;
    }
    const float time = std::clamp(frameTime(), 0.f, 0.5f);
    controls(time);
    g_pilot.frame(readRadio(now), g_config.fly, g_wanted, time);
    // Should the game take the radio for a pad: its sticks don't also steer the drone. (For this frame, by ViceHook.)
    if (g_pilot.flying() && pHoldPad) pHoldPad(g_module, "ViceDrone", 0xF0000);  // both triggers, both sticks
    if (g_config.fly.cross && g_pilot.showing()) cross();
    if (!g_menu.isOpen()) hint(g_pilot.hint());
    g_cost.frame(from);
    return 0;
}

void onUnload() { leave(exists(g_game.drone)); }

void scriptMain() {
    findIni();
    g_config = g_saved = readIni(), upgrade(g_config), g_iniTime = iniTime(), loadLook();  // (here, so the start of a race needn't wait for the disk)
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
    find(vh, "unloadHandlerRegister", pOnUnload), find(vh, "holdGamePad", pHoldPad), find(vh, "getPadState", pPad);
    find(vh, "getPadKind", pPadKind), find(vh, "preloadTextures", pPreload);
    find(vh, "inputOwnerPush", pOwnInput), find(vh, "inputOwnerPop", pDisownInput);
    return find(vh, "scriptRegister", pScriptRegister) && find(vh, "scriptUnregister", pScriptUnregister) &&
           find(vh, "scriptWait", pWait) && find(vh, "nativeInit", pInit) && find(vh, "nativePush64", pPush) &&
           find(vh, "nativeCall", pCall) && find(vh, "logLine", pLog) && find(vh, "drawText", pDrawText) &&
           find(vh, "drawRect", pDrawRect) && find(vh, "drawGradient", pDrawGradient) && find(vh, "drawPoly", pDrawPoly) &&
           find(vh, "drawTextFont", pDrawTextFont) && find(vh, "drawImage", pDrawImage) && find(vh, "createTexture", pCreateTexture) &&
           find(vh, "createFont", pCreateFont) && find(vh, "blockGameInput", pBlock) &&
           find(vh, "keyboardHandlerRegister", pKeysOn) && find(vh, "keyboardHandlerUnregister", pKeysOff);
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
