// Every setting, and the text the ini keeps it as. Nothing of the game or of Windows in it.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "pilot.h"

namespace settings {

constexpr int kChannels = 8;

struct Config {
    pilot::Settings fly;
    int at[4] = {0, 1, 2, 3};  // the channels of roll, pitch, throttle and yaw, from 0
    bool back[4] = {};         // those that go the wrong way
    int arm = 0;               // the arm switch's channel, 5 to 8; below 0: armed at its low end; 0: none
    int key = 0x76, menuKey = 0x78;             // F7: the radio or the game's own controls; F9: the menu
    uint32_t padMenu = 0x0200 | 0x0008;         // R1 and D-pad right (XINPUT_GAMEPAD_*)
    uint32_t padToggle = 0;
    unsigned vendor = 0x1209, product = 0x4F54;
};

// ---- the pad's buttons -------------------------------------------------------------------------------------------------

struct Button { uint32_t bit; const char* name; };
constexpr Button kButtons[] = {{0x0100, "L1"}, {0x0200, "R1"}, {0x0040, "L3"}, {0x0080, "R3"}, {0x0001, "Up"}, {0x0002, "Down"},
                               {0x0004, "Left"}, {0x0008, "Right"}, {0x1000, "Cross"}, {0x2000, "Circle"}, {0x4000, "Square"},
                               {0x8000, "Triangle"}, {0x0020, "Share"}};  // (Start always opens the game's pause menu)

inline std::string padText(uint32_t mask) {
    std::string s;
    for (const Button& b : kButtons) if (mask & b.bit) s += (s.empty() ? "" : " + ") + std::string(b.name);
    return s.empty() ? "none" : s;
}
inline bool same(const char* a, size_t n, const char* b) {
    if (strlen(b) != n) return false;
    for (size_t i = 0; i < n; i++) if ((a[i] | 0x20) != (b[i] | 0x20)) return false;
    return true;
}
// Two buttons or more, so that no press of the game's own does it. False: it can't be read.
inline bool padFrom(const char* t, uint32_t& mask) {
    uint32_t got = 0;
    int n = 0;
    for (const char* p = t; *p;) {
        while (*p == ' ' || *p == '+') p++;
        const char* from = p;
        while (*p && *p != ' ' && *p != '+') p++;
        if (p == from) break;
        if (same(from, size_t(p - from), "none")) return mask = 0, true;
        const uint32_t was = got;
        for (const Button& b : kButtons) if (same(from, size_t(p - from), b.name)) got |= b.bit, n++;
        if (got == was) return false;
    }
    if (n < 2) return false;
    return mask = got, true;
}

// ---- channels ------------------------------------------------------------------------------------------------------------

inline const char* letters() { return "AETR"; }  // roll, pitch, throttle, yaw
// "AETR": the order of the first four. Or four numbers: the channels of roll, pitch, throttle and yaw.
inline bool channelsFrom(const char* t, int (&at)[4]) {
    int got[4];
    if (sscanf(t, "%d %d %d %d", &got[0], &got[1], &got[2], &got[3]) == 4) {
        for (int i = 0; i < 4; i++) {
            if (--got[i] < 0 || got[i] >= kChannels) return false;
            for (int k = 0; k < i; k++) if (got[k] == got[i]) return false;
        }
    } else {
        if (strlen(t) != 4) return false;
        for (int i = 0; i < 4; i++) {
            got[i] = -1;
            for (int k = 0; k < 4; k++) if ((t[k] & ~0x20) == letters()[i]) got[i] = k;
            if (got[i] < 0) return false;
        }
    }
    memcpy(at, got, sizeof(got));
    return true;
}
inline std::string channelsText(const int (&at)[4]) {
    std::string s = "....";
    for (int i = 0; i < 4; i++) if (at[i] < 4) s[size_t(at[i])] = letters()[i];
    if (s.find('.') == std::string::npos) return s;
    char t[64];
    snprintf(t, sizeof(t), "%d %d %d %d", at[0] + 1, at[1] + 1, at[2] + 1, at[3] + 1);
    return t;
}
// Gives AXIS channel TO. Should another axis have it, that one gets this one's.
inline void bind(Config& c, int axis, int to) {
    for (int& other : c.at) if (other == to) other = c.at[axis];
    c.at[axis] = to;
}

// ---- rates ---------------------------------------------------------------------------------------------------------------

struct Preset { const char* name; quad::Rate rate; };
constexpr Preset kPresets[] = {{"Betaflight", {70, 670, 0}}, {"Gentle", {60, 400, 0.2f}}, {"Freestyle", {120, 800, 0.4f}},
                               {"Race", {180, 600, 0.3f}}};
constexpr int kPresetCount = int(sizeof(kPresets) / sizeof(kPresets[0]));
inline bool equal(const quad::Rate& a, const quad::Rate& b) {
    return std::fabs(a.center - b.center) < 0.5f && std::fabs(a.max - b.max) < 0.5f && std::fabs(a.expo - b.expo) < 0.005f;
}
inline int preset(const Config& c) {  // -1: the player's own
    const quad::Setup& q = c.fly.quad;
    for (int i = 0; i < kPresetCount; i++)
        if (equal(q.roll, kPresets[i].rate) && equal(q.pitch, kPresets[i].rate) && equal(q.yaw, kPresets[i].rate)) return i;
    return -1;
}

// ---- drones, for the direct flight ----------------------------------------------------------------------------------------
// All fly by the same sums (Drone::direct), so each is as steady as the first. (M) is the maker's figure, (R) a real build's.
// The rest is worked out here from size, motors and weight.

struct Model { const char* name; const char* about; float power, kmh, turnLag, pushLag; };
constexpr Model kModels[] = {
    {"Original", "ViceDrone's own, as it has always flown", 7, 140, 25, 35},
    // Kayou Frames' four (kayou-frames.com/en/frames.html).
    // 85 g (R), 7.8 to 1 (M)
    {"KayouMini 2.5\"", "85 g, 2S. Quick to turn, good in gaps", 7.8f, 110, 15, 22},
    // The two 5" are 650 to 800 g (M), and the Kayouflip's frame is 46 g lighter (M). A 2207 1800 kV pulls 2098 g on the bench
    // (miniquadtestbench.com); a fifth is taken off for the battery's sag. Speed: 1950 and 1750 kV, the two ends of their range.
    {"Kayouflip 5\"", "715 g, 6S. Freestyle in open fields", 9.4f, 175, 23, 30},
    {"Kayoudur 5\"", "760 g, 6S. Tough, for bandos", 8.8f, 155, 27, 32},
    // 660 g (R) and a 6S 3300 of 530 g (M). A 2807 1300 kV pulls 2388 g on the bench with 7040 (MAD), less a fifth.
    {"Kayouloin 7\"", "1190 g, 6S. Long range, for mountains", 6.4f, 140, 42, 52},
    // BETAFPV Meteor65 Pro II: 22.6 g without its 1S battery (M), 5.17 to 1 (M)
    {"Tiny whoop 65 mm", "35 g, 1S. Light and slow, stops at once", 5.2f, 55, 20, 30},
    // GEPRC CineLog35 V2: 309 g without its 6S battery (R)
    {"Cinewhoop 3.5\"", "515 g, 6S, ducted. Soft and steady", 5, 90, 40, 45},
    // iFlight Nazgul5 V3: 682 g (M), 190 km/h (M)
    {"Freestyle 5\"", "682 g, 6S. Strong, carries its speed", 9, 190, 25, 30},
    // iFlight Mach R5 Sport: 525 g (M), 240 km/h (M)
    {"Racer 5\"", "525 g, 6S. Brutal: be gentle on the throttle", 13.5f, 240, 18, 22},
    // iFlight Chimera7 Pro V2: 1621 g (M)
    {"Long range 7\"", "1621 g, 6S. Heavy: turns late, glides far", 5.5f, 150, 50, 60},
};
constexpr int kModelCount = int(sizeof(kModels) / sizeof(kModels[0]));
inline int model(const Config& c) {  // -1: the player's own
    const quad::Setup& q = c.fly.quad;
    const auto like = [](float a, float b) { return std::fabs(a - b) < 0.05f; };
    for (int i = 0; i < kModelCount; i++) {
        const Model& m = kModels[i];
        if (like(q.power, m.power) && like(q.quick * 3.6f, m.kmh) && like(q.turnLag, m.turnLag) && like(q.pushLag, m.pushLag)) return i;
    }
    return -1;
}
inline void take(Config& c, const Model& m) {
    quad::Setup& q = c.fly.quad;
    q.power = m.power, q.quick = m.kmh / 3.6f, q.turnLag = m.turnLag, q.pushLag = m.pushLag;
}

// The simulated drone and its tune are a KayouMini 2.5's, as quad.h has it. (Gravity, rates and mode aren't the drone's.)
inline bool kayouMini(const Config& c) {
    static const quad::Setup u;
    const quad::Setup& q = c.fly.quad;
    const auto like = [](float a, float b) { return std::fabs(a - b) < 0.05f; };
    const auto tune = [&](const quad::Pid& a, const quad::Pid& b) { return like(a.p, b.p) && like(a.i, b.i) && like(a.d, b.d); };
    return like(q.weight, u.weight) && like(q.thrust, u.thrust) && like(q.topSpeed, u.topSpeed) && like(q.prop, u.prop) && like(q.tpa, u.tpa) &&
           like(q.idle, u.idle) && tune(q.tuneRoll, u.tuneRoll) && tune(q.tunePitch, u.tunePitch) && tune(q.tuneYaw, u.tuneYaw);
}
inline void makeKayouMini(Config& c) {
    static const quad::Setup u;
    quad::Setup& q = c.fly.quad;
    q.weight = u.weight, q.thrust = u.thrust, q.topSpeed = u.topSpeed, q.prop = u.prop, q.tpa = u.tpa, q.idle = u.idle;
    q.tuneRoll = u.tuneRoll, q.tunePitch = u.tunePitch, q.tuneYaw = u.tuneYaw;
}

inline std::string number(float v) {  // as short as it goes
    char t[24];
    snprintf(t, sizeof(t), "%.2f", v);
    std::string s = t;
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    return s == "-0" ? "0" : s;
}

// What the menu can change, as the ini has it: EACH(section, key, text).
template <class F>
void lines(const Config& c, F each) {
    const auto rate = [](const quad::Rate& r) { return number(r.center) + " " + number(r.max) + " " + number(r.expo); };
    const auto hex = [](int v) { char t[12]; snprintf(t, sizeof(t), "0x%02X", v); return std::string(t); };
    const quad::Setup& q = c.fly.quad;
    std::string back;
    for (int i = 0; i < 4; i++) if (c.back[i]) back += letters()[i];
    each("radio", "channels", channelsText(c.at)), each("radio", "reverse", back), each("radio", "arm_channel", std::to_string(c.arm));
    each("rates", "roll", rate(q.roll)), each("rates", "pitch", rate(q.pitch)), each("rates", "yaw", rate(q.yaw));
    each("rates", "mode", std::string(q.angle ? "angle" : "acro")), each("rates", "angle_limit", number(q.angleMost));
    const auto pid = [](const quad::Pid& t) { return number(t.p) + " " + number(t.i) + " " + number(t.d); };
    each("tune", "roll", pid(q.tuneRoll)), each("tune", "pitch", pid(q.tunePitch)), each("tune", "yaw", pid(q.tuneYaw));
    each("tune", "tpa", number(q.tpa)), each("tune", "idle", number(q.idle));
    each("drone", "flight", std::string(q.simulated ? "simulated" : "direct"));
    each("direct", "power", number(q.power)), each("direct", "top_speed", number(std::round(q.quick * 3.6f)));
    each("direct", "turn", number(q.turnLag)), each("direct", "motors", number(q.pushLag));
    each("drone", "weight", number(q.weight)), each("drone", "thrust", number(q.thrust)), each("drone", "top_speed", number(std::round(q.topSpeed * 3.6f)));
    each("drone", "gravity", number(q.gravity));
    each("camera", "fpv", std::string(c.fly.camera ? "1" : "0")), each("camera", "tilt", number(c.fly.tilt));
    each("camera", "fov", number(c.fly.lens)), each("camera", "hide_drone", std::string(c.fly.hide ? "1" : "0"));
    each("camera", "cross", std::string(c.fly.cross ? "1" : "0"));
    each("keys", "toggle", hex(c.key)), each("keys", "menu", hex(c.menuKey));
    each("pad", "menu", padText(c.padMenu)), each("pad", "toggle", padText(c.padToggle));
}

}  // namespace settings
