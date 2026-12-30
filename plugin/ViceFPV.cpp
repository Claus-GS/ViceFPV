// ViceFPV.asi: the game's own drone races, flown like an FPV drone with a radio. For GTA VI under ViceHook.
//
// Out of the race's drone it only looks, thirty times a second, whether the pad's or the radio's button for the menu or for
// a drone of the player's own is pressed, and twice a second what the player sits in. In it, it opens the radio
// (radio.h), and each frame gives the drone its speed and attitude and turns one script camera (pilot.h, quad.h).
// The menu (menu.h) opens anywhere.
// Between those frames, on every other frame the game draws, it turns the picture on (between.h). For that the game's
// one call that hands on the finished camera frame is led through eachframe.h, from the first drone race on.
#include <windows.h>

#include <atomic>
#include <vector>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <utility>
#include <vector>

#include "eachframe.h"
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

eachframe::Host g_host;

HMODULE g_module;

void log(const char* fmt, ...) {
    char line[400] = "ViceFPV.asi: ";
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
int frameCount() { return static_cast<int>(call(0x030EFF3E882056A7ull)[0]); }       // GET_FRAME_COUNT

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

// ---- ViceFPV.ini, beside the .asi. Read each time the player sits down in the drone --------------------------------

const char kDefaults[] =
    "; ViceFPV: the drone races with an FPV radio. The menu (R1 and D-pad down held, or F9 in the drone) changes\r\n"
    "; all but the usb line. What you change here counts from the next drone race on, without a restart.\r\n"
    "\r\n"
    "[radio]\r\n"
    "; The order of the first four channels: A roll, E pitch, T throttle, R yaw. AETR is what ELRS uses.\r\n"
    "; Or four numbers: the channels of roll, pitch, throttle and yaw.\r\n"
    "channels=AETR\r\n"
    "; Channels that go the wrong way, as letters. Example: reverse=E\r\n"
    "reverse=\r\n"
    "; The radio's own Circle and Square: a button's or switch's channel, like CH6, or CH6 low when it is on at the lower end.\r\n"
    "; In a race they are the game's. Else Circle launches and stops a drone, and Square changes the view in it.\r\n"
    "circle=none\r\n"
    "square=none\r\n"
    "; A switch that makes a drone of your own a suicide drone for as long as it is on, whatever [suicide] says.\r\n"
    "suicide=none\r\n"
    "; The radio's USB id. This one is every EdgeTX and OpenTX radio in USB joystick mode.\r\n"
    "usb=1209:4F54\r\n"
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
    "[suicide]\r\n"
    "; 1: a drone you launched blows up on what it hits. Never in a race.\r\n"
    "on=0\r\n"
    "\r\n"
    "[keys]\r\n"
    "; toggle switches between the radio and the game's own controls. Both only do something in the drone.\r\n"
    "; Windows key codes: 0x76 is F7, 0x78 is F9.\r\n"
    "toggle=0x76\r\n"
    "menu=0x78\r\n"
    "\r\n"
    "[pad]\r\n"
    "; The same on the pad: two buttons or more, held together for half a second. none: not on the pad.\r\n"
    "; L1 R1 L3 R3 Up Down Left Right Cross Circle Square Triangle Share\r\n"
    "menu=R1 + Down\r\n"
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
    wcscpy(slash + 1, L"ViceFPV.ini");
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
using settings::Config;

Config readIni() {
    Config c;
    char t[64];
    text(L"radio", L"channels", L"AETR", t, sizeof(t));
    if (!settings::channelsFrom(t, c.at)) log("channels: \"%s\" should be the letters A, E, T and R: AETR is used", t);
    text(L"radio", L"reverse", L"", t, sizeof(t));
    for (const char* p = t; *p; p++)
        for (int i = 0; i < 4; i++) if ((*p & ~0x20) == settings::letters()[i]) c.back[i] = true;
    text(L"radio", L"circle", L"none", t, sizeof(t));
    if (!settings::switchFrom(t, c.circle)) log("circle: \"%s\" should be a channel, like CH6 or CH6 low, or none", t);
    text(L"radio", L"square", L"none", t, sizeof(t));
    if (!settings::switchFrom(t, c.square)) log("square: \"%s\" should be a channel, like CH6 or CH6 low, or none", t);
    text(L"radio", L"suicide", L"none", t, sizeof(t));
    if (!settings::switchFrom(t, c.suicideOn)) log("[radio] suicide: \"%s\" should be a channel, like CH6 or CH6 low, or none", t);
    c.suicide = value(L"suicide", L"on", 0, 0, 1) > 0.5f;
    text(L"radio", L"usb", L"1209:4F54", t, sizeof(t));
    if (sscanf(t, "%x:%x", &c.vendor, &c.product) != 2) c.vendor = 0x1209, c.product = 0x4F54;
    c.fly.camera = value(L"camera", L"fpv", 1, 0, 1) > 0.5f;
    c.fly.tilt = value(L"camera", L"tilt", 25, -30, 80);
    c.fly.lens = value(L"camera", L"fov", 90, 40, 130);
    c.fly.hide = value(L"camera", L"hide_drone", 1, 0, 1) > 0.5f;
    c.fly.cross = value(L"camera", L"cross", 1, 0, 1) > 0.5f;
    text(L"keys", L"toggle", L"0x76", t, sizeof(t));
    c.key = int(strtol(t, nullptr, 0));
    text(L"keys", L"menu", L"0x78", t, sizeof(t));
    c.menuKey = int(strtol(t, nullptr, 0));
    text(L"pad", L"menu", L"R1 + Down", t, sizeof(t));
    if (!settings::padFrom(t, c.padMenu)) log("[pad] menu: \"%s\" should be two buttons or more: R1 + Down is used", t);
    text(L"pad", L"toggle", L"none", t, sizeof(t));
    if (!settings::padFrom(t, c.padToggle)) log("[pad] toggle: \"%s\" should be two buttons or more, or none", t);
    return c;
}

// 0.1.0 to 0.10.0 kept rates, drones and an arm switch here. None of them counts any more, so their lines go.
void upgrade() {
    char t[64];
    text(L"radio", L"arm_channel", L"", t, sizeof(t));
    bool old = *t;
    for (const wchar_t* section : {L"rates", L"drone", L"direct", L"tune"}) {
        wchar_t w[8];
        if (!GetPrivateProfileSectionW(section, w, 8, g_ini)) continue;
        old = true, WritePrivateProfileStringW(section, nullptr, nullptr, g_ini);
    }
    if (!old) return;
    WritePrivateProfileStringW(L"radio", L"arm_channel", nullptr, g_ini);
    log("the rates, the drones and the arm switch are gone: there is the flight of 0.2.0");
}

// ---- the menu's pictures and letters ---------------------------------------------------------------------------------

// ViceHook wants files. They are in the .asi, and are put into the folder ViceFPV beside the ini.
constexpr const char* kFiles[] = {"banner.png", "icon-camera.png", "icon-camera-on.png", "icon-controls.png", "icon-controls-on.png", "icon-drone.png", "icon-drone-on.png",
                                  "BarlowSemiCondensed-SemiBold.ttf", "BarlowSemiCondensed-Medium.ttf", "Yellowtail-Regular.ttf",
                                  "Barlow-OFL.txt", "Yellowtail-LICENSE.txt"};  // (numbered from 101 in ViceFPV.rc, in this order)
constexpr int kPictures = 7;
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
    if (failed) log("ViceFPV.ini can't be written: the changes last until the game closes");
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
ULONGLONG g_lookAt;    // when to look at the seat again, in the drone
ULONGLONG g_radioAt;
int g_toldTurned, g_toldLeft;  // eachframe's counts when this race began
int g_frame;                  // the game's count at the last look, in the drone
float g_pace = 1;             // the game's frames to each of ours, lately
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
    if (key == VK_F13 || key == VK_F14) return;  // (our own: GameButton)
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

void lookAtWindow();
void openMenu() {
    lookAtWindow();
    g_menu.open(), g_padFree = false, g_onKeys = !g_padWas;
    if (!g_owner && pOwnInput) g_owner = pOwnInput(g_module, "ViceFPV's menu", kKeyboard | kPadNav);
}
void save() {
    writeIni(g_saved, g_config);
    g_saved = g_config, g_iniTime = iniTime();
}
void giveInputBack() {
    if (g_owner && pDisownInput) pDisownInput(g_owner);
    g_owner = 0;
}

bool radioThere(), radioSilent();  // (below)
int launchRow();

// The keys, the menu and its buttons, for one frame. FLYING: in the race's drone. Out of it the keyboard's keys do nothing
// here (F9 is the runner's own overlay as well), and the D-pad is only kept from the game while the menu's pair is held.
void controls(float time, bool flying) {
    PadState p{};
    if (pPad) pPad(&p);
    const WORD pad = p.buttons, fresh = pad & ~g_padWas;
    const int key = std::exchange(g_pressed, 0);
    g_padWas = pad;
    if (!g_menu.isOpen()) {
        // The game and other mods get the buttons back once those that closed the menu are let go.
        if (g_owner && !pad && !g_heldKey) giveInputBack();
        if (flying && ((key && key == g_config.key) || combo(g_config.padToggle, pad, g_toggleHeld, time)))
            g_wanted = !g_wanted, log(g_wanted ? "the radio flies" : "the game's own controls");
        if ((flying && key && key == g_config.menuKey) || combo(g_config.padMenu, pad, g_menuHeld, time)) return openMenu();
        // The menu's D-pad button isn't the game's while the other one is held.
        const uint32_t nav = g_config.padMenu & kPadNavButtons, rest = g_config.padMenu & ~kPadNavButtons;
        if (nav && rest && (pad & rest) == rest && (g_pilot.flying() || (pad & nav))) pBlock(kPadNav);
        return;
    }
    if (!g_owner) pBlock(kKeyboard | kPadNav);
    if (pHoldPad) pHoldPad(g_module, "ViceFPV", 0xF30F);  // L1, R1 and Square too, where ViceHook can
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
    in.radio = radioThere(), in.launch = launchRow();
    if (in.radio) memcpy(in.channels, g_radio.inputs(), sizeof(in.channels));
    in.missing = radioSilent() ? "The radio is there but sends nothing" : g_why == RadioPort::Why::STORAGE ? "It looks set to USB Storage" :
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
    int frames, slow, slowEarly, passed, before, flown, flownOf;  // PASSED: the game's frames, also those it didn't let us into
    static LONGLONG clock() { LARGE_INTEGER t; return QueryPerformanceCounter(&t), t.QuadPart; }
    void start() {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        *this = {}, unit = 1000.0 / double(f.QuadPart), began = clock();
    }
    // MOVING: flown now. How many frames that got is said while the race still runs, as the game may be closed in one.
    void frame(LONGLONG from, bool moving) {
        const LONGLONG now = clock();
        const double mine = double(now - from) * unit, gap = last ? double(from - last) * unit : 0;
        last = from, frames++, own += mine;
        if (mine > most) most = mine;
        if (gap > longest) longest = gap;
        if (moving) flown++, flownOf += passed - before;
        before = passed;
        if (moving && (flown == 600 || flown == 3600)) share("in flight", flown, flownOf);
        if (gap > 25) slow++, slowEarly += double(now - began) * unit < 10000;
    }
    static void share(const char* when, int got, int of) {
        log("%s the game let mods into %d of its %d frames (%.0f %%); in between the view was turned %d times; %d frames were another camera's",
            when, got, of, 100.0 * got / std::max(of, 1), eachframe::g_turned - g_toldTurned, eachframe::g_left - g_toldLeft);
    }
    void say() const {
        if (frames < 60) return;
        log("%d frames, %.1f a second; over 25 ms: %d, %d of them in the first 10 s, the longest %.0f ms. This mod: %.0f us a frame, the most %.0f",
            frames, frames * 1000.0 / (double(last - began) * unit), slow, slowEarly, longest, own * 1000 / frames, most * 1000);
        if (flown) share("in flight", flown, flownOf);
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

// White over a dark edge, so it shows against the sky and the ground. ARMED: red.
void cross(bool armed) {
    const uint32_t color = armed ? 0xFF3020FFu : 0xFFFFFFE6u;
    constexpr float arm = 0.011f, half = 0.0011f, edge = 0.0011f;  // parts of the window's height
    const auto bar = [](float across, float down, uint32_t rgba) {
        pDrawRect(0.5f - across / g_shape, 0.5f - down, 2 * across / g_shape, 2 * down, rgba);
    };
    bar(arm + edge, half + edge, 0x00000080), bar(half + edge, arm + edge, 0x00000080);
    bar(arm, half, color), bar(half, arm, color);
}

void hint(pilot::Hint h) {
    const char* t = nullptr;
    switch (h) {
        case pilot::Hint::NO_RADIO: t = "FPV: no radio. Plug it in and pick USB Joystick"; break;
        case pilot::Hint::THROTTLE_DOWN: t = "FPV: throttle down"; break;
        case pilot::Hint::READY: t = "FPV: ready, throttle up"; break;
        case pilot::Hint::NONE: return;
    }
    pDrawText(t, 0.5f, 0.86f, 0.024f, 0xFFFFFFFFu, 1);
}

// ---- looking for the radio -------------------------------------------------------------------------------------------

// Going through Windows' devices takes milliseconds, so a thread of its own does it. While it runs g_radio is its.
struct Search {
    HANDLE thread = nullptr;
    std::atomic<bool> busy{false};
    RadioPort::Why why = RadioPort::Why::NOT_THERE;
    DWORD error = 0;
    bool news = false;  // a search has ended that nobody has looked at yet
    static DWORD WINAPI run(void* self) {
        auto& s = *static_cast<Search*>(self);
        if (!g_radio.open(g_config.vendor, g_config.product))
            s.why = g_radio.why(g_config.vendor, g_config.product), s.error = g_radio.error();
        s.busy.store(false, std::memory_order_release);
        return 0;
    }
    void begin() {
        if (thread) WaitForSingleObject(thread, INFINITE), CloseHandle(thread);  // (it has ended, but for its last step)
        busy = news = true;
        thread = CreateThread(nullptr, 0, run, this, 0, nullptr);
        if (!thread) busy = news = false;
    }
    void end() {
        if (thread) WaitForSingleObject(thread, INFINITE), CloseHandle(thread);
        thread = nullptr;
    }
} g_search;
bool radioThere() { return !g_search.busy.load(std::memory_order_acquire) && g_radio.isOpen() && g_radio.heard(); }

bool radioSilent() { return !g_search.busy.load(std::memory_order_acquire) && g_radio.isOpen(); }

// Takes in what the radio sent, or looks for it every EVERY ms. LOUD: the log says when there is none.
void tendRadio(ULONGLONG now, DWORD every, bool loud) {
    if (g_search.busy.load(std::memory_order_acquire)) return;
    if (g_search.news) {
        g_search.news = false;
        if (g_radio.isOpen()) log("the radio is connected");
        else {
            if (loud && (!g_radioSaid || g_search.why != g_why))
                log("no radio with the USB id %04X:%04X: %s (%lu)", g_config.vendor, g_config.product,
                    g_search.why == RadioPort::Why::STORAGE ? "one seems to be in USB storage mode" : g_search.why == RadioPort::Why::SERIAL ? "one may be in USB serial mode" :
                    g_search.why == RadioPort::Why::REFUSED ? "it is there, but Windows won't open it" : "nothing like it is plugged in", g_search.error);
            g_why = g_search.why, g_radioSaid = g_radioSaid || loud;
        }
    }
    if (g_radio.isOpen()) {
        if (!g_radio.poll()) log("the radio is gone"), g_heardSaid = false, g_radioAt = now + 1000;
    } else if (now >= g_radioAt) {
        g_radioAt = now + every, g_search.begin();
    }
    if (radioThere() && !g_heardSaid) {
        g_heardSaid = true;
        log("channels 1 to 8: %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f", g_radio.channel(0), g_radio.channel(1), g_radio.channel(2),
            g_radio.channel(3), g_radio.channel(4), g_radio.channel(5), g_radio.channel(6), g_radio.channel(7));
    }
}

pilot::Radio readRadio() {
    pilot::Radio r;
    r.there = radioThere();
    if (!r.there) return r;
    const auto stick = [](int i) { return g_radio.channel(g_config.at[i]) * (g_config.back[i] ? -1.f : 1.f); };
    r.sticks = {stick(0), stick(1), stick(3), (stick(2) + 1) / 2};
    r.held = g_menu.isOpen();
    return r;
}

// ---- Circle and Square on the radio ----------------------------------------------------------------------------------

constexpr uint32_t control(const char* name) {  // the game's name for one of its controls, as it hashes it (joaat)
    uint32_t h = 0;
    for (; *name; name++) h += uint32_t(*name >= 'A' && *name <= 'Z' ? *name + 32 : *name), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}
static_assert(control("INPUT_CONTEXT_B") == 0x3B24C470u, "ViceHook's docs have the same");

// The game's own Circle or Square, pressed for the player. The pad is often away while the radio is in hand, so this
// goes through the runner's keyboard: in Tequila's bindings.ini B = 0x7C and X = 0x7D make F13 and F14, keys no
// keyboard has, its Circle and Square. Where that isn't set up the game doesn't get it, which shows in its controls
// after a few frames. Then those are set themselves (SET_CONTROL_VALUE_NEXT_FRAME), which reaches its scripts and menus.
struct GameButton {
    const char* name;
    WORD key;
    uint32_t controls[2];
    bool down = false, said = false, direct = false;
    int frames = 0;

    void send(bool up) const {
        INPUT i{};
        i.type = INPUT_KEYBOARD, i.ki.wVk = key, i.ki.wScan = static_cast<WORD>(MapVirtualKeyW(key, 0)), i.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
        SendInput(1, &i, sizeof(i));
    }
    static bool inFront() {
        DWORD whose = 0;
        const HWND w = GetForegroundWindow();
        return w && GetWindowThreadProcessId(w, &whose) && whose == GetCurrentProcessId();
    }
    void release() {
        if (down) send(true);
        down = false;
    }
    // Once a frame. A short press lasts six frames, so that the game sees it.
    void frame(bool wanted) {
        if (!down) {
            if (!wanted || !inFront()) return;
            down = true, direct = false, frames = 0, send(false);
            return;
        }
        if (!inFront() || (!wanted && frames >= 6)) return release();
        if (++frames == 4) {
            bool got = false;
            for (int pad = 0; pad < 3 && !got; pad++)
                for (const uint32_t c : controls) got = got || yes(call(0x6A8DA5B50C5DE432ull, pad, int(c)));  // IS_CONTROL_PRESSED
            direct = !got;
            if (!said) said = true, log("%s from the radio: %s", name, got ? "the game has it" : "not through bindings.ini, so its controls are set");
        }
        if (direct) for (int pad = 0; pad < 3; pad++) for (const uint32_t c : controls) call(0x045C4FA1175DA798ull, pad, int(c), 1.f);  // SET_CONTROL_VALUE_NEXT_FRAME
    }
};
GameButton g_circle{"Circle", VK_F13, {control("INPUT_CONTEXT_B"), control("INPUT_GAME_MENU_CANCEL")}},
           g_square{"Square", VK_F14, {control("INPUT_CONTEXT_X"), control("INPUT_GAME_MENU_EXTRA_OPTION")}};

struct Edge {  // a switch of the radio's that has just gone on
    bool on = true;  // (one that is on when the radio comes doesn't count)
    bool look(const settings::Switch& s) {
        const bool now = radioThere() && s.on(g_radio.inputs());
        const bool fresh = now && !on;
        on = now || !radioThere();
        return fresh;
    }
} g_circleOn, g_squareOn;
bool g_circleRace, g_squareRace;  // that press is the game's

// ---- the drone out of a race -----------------------------------------------------------------------------------------

struct Place { float x, y, z, w; };  // (ViceHook's Vector3)
BOOL (*pSpawnVehicle)(uint64_t, Place, float, Ent*);

char g_note[80];
ULONGLONG g_noteUntil;
void note(const char* t) { snprintf(g_note, sizeof(g_note), "FPV: %s", t), g_noteUntil = GetTickCount64() + 2500; }

// The race's drone, made where the player stands, with the player in it as in a race: so the world loads along with it.
// Nobody is seen on it, and nothing hurts either. Afterwards the player is put back where they stood.
struct Own {
    bool on = false, blown = false;
    Ent drone, me;
    Vec home;
    float heading = 0, clear = 0;  // CLEAR: seconds in the air since it last stood

    static constexpr int kBlast = 43;     // the game's explosion with the widest reach of its strong ones: 10 m
    static constexpr float kFuse = 4;     // m/s: slower than this it only touches down
    static bool armed() { return g_config.suicide || (radioThere() && g_config.suicideOn.on(g_radio.inputs())); }

    static Ent player() { const uint64_t* r = call(0x6471F11FF69D8A77ull); return {r[0], r[1]}; }
    static bool dead(Ent e) { return yes(call(0x18AFB44582A4E077ull, e)); }                       // IS_ENTITY_DEAD
    static void show(Ent e, bool on) { call(0x37B27ED0E86B4B03ull, e, on); }                      // SET_ENTITY_VISIBLE
    static void safe(Ent e, bool on) { call(0x3BD903475A3C78C9ull, e, on); }                      // SET_ENTITY_INVINCIBLE
    static void hold(Ent e, bool on) { call(0x294E68AB82610485ull, e, on); }                      // FREEZE_ENTITY_POSITION
    static void put(Ent e, Vec at) { call(0xF9F5FD94F97BC258ull, e, at, false, false, false, false, -1.f); }  // SET_ENTITY_COORDS
    static void remove(Ent e) { pInit(0x42E65B68B32C7387ull), pPush(reinterpret_cast<uint64_t>(&e)), pCall(); }  // DELETE_ENTITY

    bool launch() {
        me = player();
        if (!pSpawnVehicle) return note("this ViceHook can't make a drone"), false;
        if (!me.valid() || dead(me) || !g_game.plainView()) return note("not now"), false;
        if (seat().valid()) return note("get out of the vehicle first"), false;
        home = vec(call(0x6C660BB25792A0F9ull, me, true));                                         // GET_ENTITY_COORDS
        heading = number(call(0x91D0AAF83DCF226Aull, me)[0]);                                      // GET_ENTITY_HEADING
        const float z = vec(call(0x3CD34B701F635079ull, me, 2)).z;                                 // GET_ENTITY_ROTATION
        drone = {}, blown = false, clear = 0;
        if (!pSpawnVehicle(kRaceDrone, {home.x - std::sin(z), home.y + std::cos(z), home.z + 0.4f, 0}, heading, &drone) || !drone.valid())
            return note("the game gave no drone here"), log("the game gave no drone: ViceHook's lines above say why"), false;
        if (!(player() == me) || dead(me) || seat().valid()) return remove(drone), note("not now"), false;
        on = true;
        show(me, false), safe(me, true), safe(drone, true);
        call(0x61E3F9C208A4F29Dull, me, drone, -1);                                                // SET_PED_INTO_VEHICLE
        for (int i = 0; i < 60 && !(seat() == drone); i++) pWait(0);
        if (!(seat() == drone)) return log("the player didn't get into the drone"), land(false), note("the drone didn't start"), false;
        call(0x3465D18749B305EBull, drone, true, true, false);                                     // SET_VEHICLE_ENGINE_ON
        log("a drone of our own at %.0f %.0f %.0f", home.x, home.y, home.z);
        return true;
    }

    // Has it hit something, going at SPEED? The game's own word for a touch, not the pilot's hits: low over the ground the
    // game brakes the drone to half its speed with nothing touched (recorded on 2026-12-28). One that stands or lands
    // touches the ground too: only after a moment clear of it does it count again, so that a take-off is none.
    bool struck(float speed, float time) {
        if (!yes(call(0x38B06F0020E78AE1ull, drone))) return clear += time, false;                 // HAS_ENTITY_COLLIDED_WITH_ANYTHING
        if (speed > kFuse && clear > 0.3f) return true;
        if (speed <= kFuse) clear = 0;
        return false;
    }

    // The suicide drone's end, where it is now. The player is unhurt, as all the flight long.
    void blow(float speed) {
        const Vec at = vec(call(0x6C660BB25792A0F9ull, drone, true));                              // GET_ENTITY_COORDS
        call(0x6256DACF8290A709ull, at, kBlast, 1.f, true, false, 1.f);                            // ADD_EXPLOSION: size, heard, unseen, shake
        blown = true;
        log("the suicide drone blew up at %.0f %.0f %.0f, hit at %.0f m/s", at.x, at.y, at.z, speed);
    }

    // The player back to where they stood, and the drone gone. HURRY: the plugin goes, so nothing can be waited for.
    void land(bool hurry) {
        if (!on) return;
        const auto wait = [&](DWORD ms) { if (!hurry) pWait(ms); };
        bool fire = false;
        if (std::exchange(blown, false) && exists(drone)) {  // the blast is looked at for a moment, from where the drone was
            fire = quad::length(vec(call(0x6C660BB25792A0F9ull, drone, true)) - home) < 20;
            hold(drone, true), show(drone, false), wait(1500);
        }
        if (!on) return;  // (the plugin went meanwhile)
        on = false;
        const Ent now = player();
        if (!(now == me) || dead(me)) {  // (the game has its own way with those)
            if (exists(me)) show(me, true), safe(me, false);
            if (exists(drone) && !(seat() == drone)) remove(drone);
            return log("the player died or changed in flight: left where they are");
        }
        // In the drone, so that the ground there loads before anyone stands on it.
        const Ent mover = exists(drone) && seat() == drone ? drone : me;
        hold(mover, true), put(mover, home);
        const ULONGLONG began = GetTickCount64();
        wait(100);
        while (!hurry && !yes(call(0xAD4630A3414E9FF6ull, mover)) && GetTickCount64() - began < 8000) pWait(50);  // HAS_COLLISION_LOADED_AROUND_ENTITY
        const Vec feet{home.x, home.y, home.z - 1};  // (a ped is put down by its feet, and its place is its middle)
        for (int i = 0; i < 3; i++) {
            if (seat().valid()) call(0x834CDF67555CB075ull, me, false, false), wait(0);            // CLEAR_PED_TASKS_IMMEDIATELY
            hold(me, false), put(me, feet), wait(0);
            if (!seat().valid()) break;
        }
        call(0xBA3B9AE430D463F9ull, me, heading);                                                  // SET_ENTITY_HEADING
        show(me, true);
        if (exists(drone)) {
            hold(drone, false);
            if (seat() == drone) show(drone, true), safe(drone, false), log("the player couldn't be taken out of the drone: it stays");
            else remove(drone);
        }
        wait(fire ? 4000 : 500), safe(me, false);  // (next to it, it still burns)
        const Vec at = vec(call(0x6C660BB25792A0F9ull, me, true));
        log("back where it was launched, %.1f m off, after %u ms", quad::length(at - home), unsigned(GetTickCount64() - began));
    }
} g_own;

int launchRow() { return g_own.on ? 2 : g_game.drone.valid() ? 0 : 1; }

// ---- the flight recorder -----------------------------------------------------------------------------------------------

// For finding out what the game does to the drone. Only with [debug] record=1 in the ini: every frame flown, what it was
// told and what the game made of it, in ViceFPV-flight.csv beside the ini. It changes nothing in the flight.
struct Recorder {
    struct Row { float time, length, throttle, height, speed, upright; int passed, hits; bool touched; Vec at, turned, told, extra, points; };
    static constexpr size_t kMost = 36000;  // ten minutes at 60 frames a second
    bool on = false, fresh = true;
    float time = 0;
    int flight = 0;
    std::vector<Row> rows;
    Row row;

    void begin() {
        on = GetPrivateProfileIntW(L"debug", L"record", 0, g_ini) == 1;
        time = 0, flight++, rows.clear();
        if (on) rows.reserve(kMost), log("this flight is recorded");
    }
    // Before the flight's own work in a frame: what the game made of the last one.
    void before(float length, int passed, float throttle) {
        if (!on) return;
        const Ent d = g_game.drone;
        row = {time += length, length, throttle, number(call(0x5F709C16F2C4A451ull, d, false)[0]),  // GET_ENTITY_HEIGHT_ABOVE_GROUND
               g_game.speed(), 0, passed, 0, yes(call(0x38B06F0020E78AE1ull, d)),                   // HAS_ENTITY_COLLIDED_WITH_ANYTHING
               g_game.position(), g_game.rotation(), {}, {}, {}};
    }
    void after() {
        if (!on || !g_pilot.moving() || rows.size() >= kMost) return;
        const quad::Drone& d = g_pilot.drone();
        row.told = d.speed, row.extra = g_pilot.extra(), row.points = quad::angles(d.q), row.upright = quad::up(d.q).z, row.hits = g_pilot.hits();
        rows.push_back(row);
    }
    void end() {
        if (!on || rows.empty()) return;
        wchar_t path[MAX_PATH];
        lstrcpynW(path, g_ini, MAX_PATH);
        wchar_t* const slash = wcsrchr(path, L'\\');
        if (!slash || slash - path > MAX_PATH - 24) return;
        lstrcpyW(slash + 1, L"ViceFPV-flight.csv");
        const HANDLE f = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, fresh ? CREATE_ALWAYS : OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return;
        std::string text;
        if (fresh) text = "flight,time,length,passed,throttle,upright,height,speed,touched,hits,x,y,z,was_pitch,was_roll,was_yaw,"
                          "told_x,told_y,told_z,extra_x,extra_y,extra_z,pitch,roll,yaw\r\n";
        fresh = false;
        char t[400];
        for (const Row& r : rows) {
            snprintf(t, sizeof(t), "%d,%.4f,%.4f,%d,%.3f,%.3f,%.2f,%.3f,%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.4f,%.4f,%.4f\r\n",
                     flight, r.time, r.length, r.passed, r.throttle, r.upright, r.height, r.speed, r.touched, r.hits, r.at.x, r.at.y, r.at.z,
                     r.turned.x, r.turned.y, r.turned.z, r.told.x, r.told.y, r.told.z, r.extra.x, r.extra.y, r.extra.z, r.points.x, r.points.y, r.points.z);
            text += t;
        }
        DWORD n;
        WriteFile(f, text.data(), DWORD(text.size()), &n, nullptr), CloseHandle(f);
        log("%u frames of the flight recorded", unsigned(rows.size()));
        rows.clear();
    }
} g_recorder;

ULONGLONG g_seatAt, g_raceLeft;  // when to look at the seat again; when a race was left

void leave(bool there, bool hurry = false) {
    if (!g_game.drone.valid()) return;
    eachframe::tell({});
    g_pilot.stop(there);
    if (g_menu.isOpen()) g_menu.close(), save();
    giveInputBack();
    g_game.drone = {};
    g_cost.say(), g_recorder.end();
    log(g_own.on ? "the drone is stopped" : "out of the race's drone");
    if (g_own.on) g_own.land(hurry);
    else g_raceLeft = GetTickCount64();
    g_seatAt = 0;
}

float sinceLast() {  // seconds, by the clock: for the menu and the keys out of the drone
    static ULONGLONG was;
    const ULONGLONG now = GetTickCount64(), gap = now - std::exchange(was, now);
    return std::min(float(gap) * 0.001f, 0.1f);
}

// Out of the race's drone: is the menu wanted, or a drone of our own? How long to wait for the next look.
DWORD idle(ULONGLONG now) {
    const bool bound = g_config.circle.at >= 0;
    if (bound || g_menu.isOpen() || g_radio.isOpen() || g_search.busy) tendRadio(now, g_menu.isOpen() ? 1000 : 5000, false);
    const bool open = g_menu.isOpen();
    controls(sinceLast(), false);
    bool launch = g_menu.launched();
    const bool circle = g_circleOn.look(g_config.circle), square = g_squareOn.look(g_config.square);
    if ((circle || square) && !open) {
        // Just out of a race, or while a screen of the game's is up (its results), both are the game's. Else Circle launches
        // and Square does nothing.
        const bool race = (g_raceLeft && now - g_raceLeft < 8000) || !g_game.plainView();
        if (circle) (race ? g_circleRace : launch) = true;
        if (square) g_squareRace = race;
    }
    g_circleRace = g_circleRace && g_circleOn.on && radioThere(), g_squareRace = g_squareRace && g_squareOn.on && radioThere();
    g_circle.frame(g_circleRace), g_square.frame(g_squareRace);
    if (launch) {
        g_circle.release(), g_square.release();
        if (g_own.launch()) return g_seatAt = 0, 0;
    }
    if (now < g_noteUntil) pDrawText(g_note, 0.5f, 0.86f, 0.024f, 0xFFFFFFFFu, 1);
    const uint32_t rest = g_config.padMenu & ~kPadNavButtons;
    const bool near_ = rest && (g_padWas & rest) == rest;  // half of the menu's pair is held: every frame counts
    return g_menu.isOpen() || g_owner || near_ || now < g_noteUntil || g_circle.down || g_square.down ? 0 : 30;
}

// One look at things; how long to wait for the next.
DWORD tick() {
    const ULONGLONG now = GetTickCount64();
    if (!g_game.drone.valid()) {
        if (now < g_seatAt) return idle(now);
        g_seatAt = now + 500;
        const Ent e = seat();
        if (g_own.on && !(e == g_own.drone)) g_own.land(false);  // (got out before the first look)
        if (!e.valid()) return g_other = {}, idle(now);
        if (e == g_other) return idle(now);
        if (model(e) != kRaceDrone) return g_other = e, idle(now);
        if (g_menu.isOpen()) g_menu.close(), save();
        giveInputBack();
        g_circle.release(), g_square.release(), g_circleRace = g_squareRace = false;
        g_game.drone = e, g_other = {};
        g_cost.start(), g_recorder.begin();
        if (const uint64_t t = iniTime(); t != g_iniTime && !g_search.busy) g_config = g_saved = readIni(), g_iniTime = t;
        g_frame = 0, g_pace = 1, g_radioAt = 0, g_radioSaid = false, g_wanted = true, g_lookAt = now + 250;
        if (pPreload) pPreload(g_picture, kPictures);
        g_pressed = g_heldKey = 0, g_padWas = 0xFFFF, g_menuHeld = g_toggleHeld = 0;
        g_pilot.sit();
        log(g_own.on ? "in our own drone" : "in the race's drone");
        const bool first = !eachframe::g_tried;
        const char* why = eachframe::start(g_host);
        if (first) log(why ? "the view can't be turned on every drawn frame: %s" : "the view is turned on every drawn frame", why);
        g_toldTurned = eachframe::g_turned, g_toldLeft = eachframe::g_left;
    }
    const LONGLONG from = Cost::clock();
    if (!exists(g_game.drone)) return leave(false), 0;
    if (now >= g_lookAt) {
        g_lookAt = now + 250;
        lookAtWindow();
        if (!(seat() == g_game.drone)) return leave(true), 0;
    }
    // ViceHook runs plugins from one of the game's own scripts, and that one needn't come by in every frame (45 of 60 were
    // seen). The flight has to go on for the frames in between as well, or it runs slow. Where the view was turned on in
    // them (eachframe.h), this frame takes up exactly where that got to. Else they are spread over all the frames we get:
    // made up for all at once they would be a jerk. With none missing both are the frame's own length.
    const int count = frameCount(), passed = g_frame ? std::clamp(count - g_frame, 1, 8) : 1;
    g_frame = count, g_cost.passed += passed, g_pace += (float(passed) - g_pace) * 0.05f;
    const float time = std::clamp(eachframe::live() ? frameTime() + eachframe::g_since : frameTime() * g_pace, 0.f, 0.5f);
    tendRadio(now, g_menu.isOpen() ? 1000 : 3000, true);
    const bool open = g_menu.isOpen();
    controls(time, true);
    bool stop = g_menu.launched();
    const bool circle = g_circleOn.look(g_config.circle), square = g_squareOn.look(g_config.square);
    if (g_own.on) {
        if (circle && !open) stop = true;
        if (square && !open) g_config.fly.camera = g_saved.fly.camera = !g_config.fly.camera;  // (for now: the ini keeps its own)
        if (stop) return leave(true), 0;
    } else {
        if (circle && !open) g_circleRace = true;
        if (square && !open) g_squareRace = true;
        g_circleRace = g_circleRace && g_circleOn.on && radioThere(), g_squareRace = g_squareRace && g_squareOn.on && radioThere();
        g_circle.frame(g_circleRace), g_square.frame(g_squareRace);
    }
    const pilot::Radio radio = readRadio();
    g_recorder.before(time, passed, radio.sticks.throttle);
    const bool armed = g_own.on && Own::armed();
    if (armed && g_pilot.moving()) {
        const float told = quad::length(g_pilot.drone().speed + g_pilot.extra());
        if (g_own.struck(told, time)) return g_own.blow(told), leave(true), 0;
    }
    // Its time may be spread, see above: then only the count tells a missed frame. More than usual: at a steady one in two each counts.
    g_pilot.frame(radio, g_config.fly, g_wanted, time, float(passed) > g_pace + 0.4f);
    g_recorder.after();
    if (g_pilot.moving() && g_pilot.showing()) eachframe::tell({true, 0, g_pilot.drone(), radio.sticks, g_config.fly.quad, g_config.fly.tilt});
    else if (eachframe::g_on) eachframe::tell({});
    // Should the game take the radio for a pad: its sticks don't also steer the drone. (For this frame, by ViceHook.)
    if (g_pilot.flying() && pHoldPad) pHoldPad(g_module, "ViceFPV", 0xF0000);  // both triggers, both sticks
    if (g_config.fly.cross && g_pilot.showing()) cross(armed);
    if (!g_menu.isOpen()) hint(g_pilot.hint());
    g_cost.frame(from, g_pilot.moving());
    return 0;
}

void onUnload() {
    leave(exists(g_game.drone), true), eachframe::stop();
    g_own.land(true);  // (between the launch and the first look at it)
    g_circle.release(), g_square.release();
    if (g_menu.isOpen()) g_menu.close(), save();
    giveInputBack(), pKeysOff(onKey);
    g_search.end(), g_radio.close();
}

void scriptMain() {
    findIni();
    g_config = g_saved = readIni(), upgrade(), g_iniTime = iniTime(), loadLook();  // (here, so the start of a race needn't wait for the disk)
    if (pOnUnload) pOnUnload(g_module, onUnload);
    pKeysOn(onKey);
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
    find(vh, "spawnVehicle", pSpawnVehicle), find(vh, "getGameBase", g_host.base), find(vh, "memRead", g_host.read), find(vh, "getGameVersion", g_host.version);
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
