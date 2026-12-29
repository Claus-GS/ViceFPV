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
constexpr int kInputs = 32;  // CH1 to CH8, and CH9 to CH32, which a radio sends as 24 buttons

struct Switch {              // one of the radio's buttons or switches
    int at = -1;             // its channel, from 0; -1: none
    bool low = false;        // on at the channel's lower end
    bool operator==(const Switch& o) const { return at == o.at && low == o.low; }
    bool on(const float* inputs) const { return at >= 0 && (low ? -inputs[at] : inputs[at]) > 0.5f; }
};

struct Config {
    pilot::Settings fly;
    int at[4] = {0, 1, 2, 3};  // the channels of roll, pitch, throttle and yaw, from 0
    bool back[4] = {};         // those that go the wrong way
    Switch circle, square;     // the radio's own Circle and Square
    bool suicide = false;      // a drone of the player's own blows up on what it hits
    Switch suicideOn;          // the same, for as long as this switch of the radio's is on
    int key = 0x76, menuKey = 0x78;             // F7: the radio or the game's own controls; F9: the menu
    uint32_t padMenu = 0x0200 | 0x0002;         // R1 and D-pad down (XINPUT_GAMEPAD_*)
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

inline std::string switchText(const Switch& s) {
    return s.at < 0 ? "none" : "CH" + std::to_string(s.at + 1) + (s.low ? " low" : "");
}
inline bool switchFrom(const char* t, Switch& to) {  // "CH6", "CH6 low", "none"
    if (same(t, strlen(t), "none") || !*t) return to = {}, true;
    int n = 0, used = 0;
    if (sscanf(t, "%*[Cc]%*[Hh]%d%n", &n, &used) != 1 || n < 1 || n > kInputs) return false;
    for (t += used; *t == ' ';) t++;
    if (*t && !same(t, strlen(t), "low")) return false;
    return to = {n - 1, *t != 0}, true;
}

// ---- the ini -------------------------------------------------------------------------------------------------------------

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
    const auto hex = [](int v) { char t[12]; snprintf(t, sizeof(t), "0x%02X", v); return std::string(t); };
    std::string back;
    for (int i = 0; i < 4; i++) if (c.back[i]) back += letters()[i];
    each("radio", "channels", channelsText(c.at)), each("radio", "reverse", back);
    each("radio", "circle", switchText(c.circle)), each("radio", "square", switchText(c.square));
    each("radio", "suicide", switchText(c.suicideOn)), each("suicide", "on", std::string(c.suicide ? "1" : "0"));
    each("camera", "fpv", std::string(c.fly.camera ? "1" : "0")), each("camera", "tilt", number(c.fly.tilt));
    each("camera", "fov", number(c.fly.lens)), each("camera", "hide_drone", std::string(c.fly.hide ? "1" : "0"));
    each("camera", "cross", std::string(c.fly.cross ? "1" : "0"));
    each("keys", "toggle", hex(c.key)), each("keys", "menu", hex(c.menuKey));
    each("pad", "menu", padText(c.padMenu)), each("pad", "toggle", padText(c.padToggle));
}

}  // namespace settings
