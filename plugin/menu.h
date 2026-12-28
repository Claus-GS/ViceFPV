// The settings menu: its pages, what the buttons do in it, and how it is drawn. Nothing of the game or of Windows in it.
// Changes count at once. ViceDrone.cpp writes them to the ini when the menu closes.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "settings.h"

namespace menu {

using settings::Config;

enum Move { NOTHING, UP, DOWN, LEFT, RIGHT, OK, BACK, PAGE_BACK, PAGE_ON, RESET };

struct Input {
    Move press = NOTHING;    // pressed since the last frame
    Move held = NOTHING;     // LEFT, RIGHT, UP or DOWN while held: it repeats
    int key = 0;             // a keyboard key pressed since the last frame (a Windows key code), for a new binding
    uint32_t pad = 0;        // the pad's buttons held now
    bool radio = false;      // there is one
    float channels[settings::kChannels] = {};
    float time = 0;          // seconds since the last frame
};

class Menu {
public:
    bool isOpen() const { return open_; }
    bool binding() const { return wait_ != Wait::NONE; }
    void open() { open_ = true, wait_ = Wait::NONE, repeat_ = 0; }
    void close() { open_ = false, wait_ = Wait::NONE; }

    void frame(const Input& in, Config& c) {
        if (!open_) return;
        if (binding()) return bindFrom(in, c);
        Move m = in.press;
        // held: again after 0.4 s, then ever faster
        if (in.held == NOTHING || in.held != last_) repeat_ = 0, fast_ = 0, last_ = in.held;
        else if ((repeat_ += in.time) > (fast_ ? 0.06f : 0.4f)) {
            repeat_ = 0, fast_++;
            if (m == NOTHING) m = in.held;
        }
        if (m == NOTHING) return;
        const std::vector<Row> rows = list(c);
        const int n = int(rows.size());
        int& row = row_[page_];
        if (m == UP) row = (row + n - 1) % n;
        else if (m == DOWN) row = (row + 1) % n;
        else if (m == PAGE_BACK) page_ = (page_ + kPages - 1) % kPages;
        else if (m == PAGE_ON) page_ = (page_ + 1) % kPages;
        else if (m == BACK) close();
        else act(rows[size_t(row)], m, c);
    }

    // CANVAS has rect(x, y, w, h, rgba) and text(string, x, y, size, rgba, align), in parts of the window.
    template <class Canvas>
    void draw(Canvas& to, const Config& c, const Input& in) const {
        if (!open_) return;
        constexpr float x = 0.035f, w = 0.33f, line = 0.034f, top = 0.13f, size = 0.02f;
        constexpr uint32_t back = 0x0B1118E6, bar = 0xFF7A3DFF, white = 0xFFFFFFFF, grey = 0xA9B4C0FF, lit = 0xFFFFFF22;
        const std::vector<Row> rows = list(c);
        const float high = 0.115f + line * float(rows.size()) + 0.075f;
        to.rect(x, top, w, high, back), to.rect(x, top, w, 0.004f, bar);
        to.text("ViceDrone", x + 0.012f, top + 0.016f, 0.028f, white, 0);
        to.text("the drone waits while this is open", x + w - 0.012f, top + 0.024f, 0.015f, grey, 2);
        for (int i = 0; i < kPages; i++) {
            const float each = (w - 0.024f) / kPages, at = x + 0.012f + each * float(i);
            if (i == page_) to.rect(at, top + 0.092f, each, 0.003f, bar);
            to.text(kPageNames[i], at + each / 2, top + 0.066f, size, i == page_ ? white : grey, 1);
        }
        float y = top + 0.107f;
        for (size_t i = 0; i < rows.size(); i++, y += line) {
            const Row& r = rows[i];
            const bool here = int(i) == row_[page_];
            if (here) to.rect(x + 0.006f, y, w - 0.012f, line, lit), to.rect(x + 0.006f, y, 0.002f, line, bar);
            to.text(r.name, x + 0.016f, y + 0.005f, size, here ? white : grey, 0);
            const std::string v = here && binding() ? "..." : here && r.step ? "<  " + r.value + "  >" : r.value;
            to.text(v.c_str(), x + w - 0.016f, y + 0.005f, size, here ? bar : white, 2);
            if (r.kind == AXIS && in.radio) {  // where the stick is now
                const float s = in.channels[c.at[r.which]] * (c.back[r.which] ? -1.f : 1.f), mid = x + w * 0.52f, half = 0.03f;
                to.rect(mid - half, y + line / 2 - 0.002f, half * 2, 0.004f, lit);
                to.rect(mid + half * s - 0.002f, y + line / 2 - 0.007f, 0.004f, 0.014f, bar);
            }
        }
        const Row& r = rows[size_t(row_[page_])];
        to.text(binding() ? ask(r).c_str() : r.about, x + 0.012f, y + 0.012f, 0.017f, white, 0);
        to.text(binding() ? "wait 6 seconds to leave it as it was" : "L1 / R1 page     Cross choose     Square default     Circle close",
                x + 0.012f, y + 0.042f, 0.015f, grey, 0);
    }

    int page() const { return page_; }
    int row() const { return row_[page_]; }
    void go(int page, int row) { page_ = page, row_[page] = row; }

private:
    enum Kind { NUMBER, SWITCH, PRESET, DRONE, AXIS, ARM, KEY, PAD };
    struct Row {
        const char* name;
        std::string value;
        const char* about;
        Kind kind;
        bool step;              // left and right change it
        float* number = nullptr;
        float by = 0, least = 0, most = 0, normal = 0;
        bool* on = nullptr;
        bool usual = false;
        int which = 0;          // the axis
        int* key = nullptr;
        uint32_t* pad = nullptr;
    };
    enum class Wait { NONE, LET_GO, READY };
    static constexpr int kPages = 5;
    static constexpr const char* kPageNames[kPages] = {"Rates", "Drone", "Tune", "Camera", "Controls"};

    // The page's rows. (Its pointers go into C; drawing only reads them.)
    std::vector<Row> list(const Config& from) const {
        Config& c = const_cast<Config&>(from);
        static const Config usual;
        quad::Setup& q = c.fly.quad;
        const quad::Setup& u = usual.fly.quad;
        std::vector<Row> v;
        const auto number = [&](const char* name, const char* about, float& at, float by, float least, float most, float normal,
                                const char* unit, float shown = 1) {
            Row r{name, settings::number(shown == 1 ? at : std::round(at * shown)) + unit, about, NUMBER, true};
            r.number = &at, r.by = by, r.least = least, r.most = most, r.normal = normal;
            v.push_back(r);
        };
        const auto flip = [&](const char* name, const char* about, bool& on, bool normal, const char* yes, const char* no) {
            Row r{name, on ? yes : no, about, SWITCH, true};
            r.on = &on, r.usual = normal;
            v.push_back(r);
        };
        const auto key = [&](const char* name, const char* about, int& at, int normal) {
            Row r{name, keyText(at), about, KEY, false};
            r.key = &at, r.normal = float(normal);
            v.push_back(r);
        };
        const auto pad = [&](const char* name, const char* about, uint32_t& at, uint32_t normal) {
            Row r{name, settings::padText(at), about, PAD, false};
            r.pad = &at, r.normal = float(normal);
            v.push_back(r);
        };
        if (page_ == 0) {
            const int p = settings::preset(c);
            v.push_back({"Preset", p < 0 ? "Your own" : settings::kPresets[p].name, "All three axes at once. Change any below for your own", PRESET, true});
            struct Axis { const char *a, *b, *e; quad::Rate& r; const quad::Rate& u; };
            for (const Axis& x : {Axis{"Roll center", "Roll max", "Roll expo", q.roll, u.roll}, Axis{"Pitch center", "Pitch max", "Pitch expo", q.pitch, u.pitch},
                                  Axis{"Yaw center", "Yaw max", "Yaw expo", q.yaw, u.yaw}}) {
                number(x.a, "How quick it is around the middle of the stick (Actual rates)", x.r.center, 10, 10, 500, x.u.center, "");
                number(x.b, "The fastest turn, at full stick, in degrees a second", x.r.max, 10, 100, 1800, x.u.max, "");
                number(x.e, "Higher: softer in the middle, sharper at the end", x.r.expo, 0.05f, 0, 1, x.u.expo, "");
            }
            flip("Flight mode", "Acro holds its angle. Angle levels itself when you let go", q.angle, u.angle, "Angle", "Acro");
            number("Angle limit", "The most it leans, in angle mode only", q.angleMost, 5, 10, 80, u.angleMost, " deg");
        } else if (page_ == 1) {
            v.push_back({"Drone", settings::kayouMini(c) ? "KayouMini 2.5" : "Your own", "Cross: the KayouMini 2.5 again, with its tune", DRONE, false});
            number("Weight", "Ready to fly, with the battery. Heavier is slower to climb and to turn", q.weight, 5, 40, 1000, u.weight, " g");
            number("Thrust", "All four motors at full throttle", q.thrust, 20, 100, 8000, u.thrust, " g");
            v.back().value += "  (" + settings::number(std::round(q.ratio() * 10) / 10) + " : 1)";
            number("Top speed", "Level and flat out", q.topSpeed, 5 / 3.6f, 30 / 3.6f, 300 / 3.6f, u.topSpeed, " km/h", 3.6f);
            number("Gravity", "1 is real. Lower floats more", q.gravity, 0.1f, 0.2f, 3, u.gravity, "");
        } else if (page_ == 2) {
            struct Axis { const char *p, *i, *d; quad::Pid& t; const quad::Pid& u; };
            for (const Axis& x : {Axis{"Roll P", "Roll I", "Roll D", q.tuneRoll, u.tuneRoll}, Axis{"Pitch P", "Pitch I", "Pitch D", q.tunePitch, u.tunePitch},
                                  Axis{"Yaw P", "Yaw I", "Yaw D", q.tuneYaw, u.tuneYaw}}) {
                number(x.p, "As in Betaflight: how hard it goes for the turn you ask for", x.t.p, 1, 10, 200, x.u.p, "");
                number(x.i, "As in Betaflight: how firmly it holds its angle", x.t.i, 1, 0, 250, x.u.i, "");
                number(x.d, "As in Betaflight: brakes the turn. Too little and it overshoots", x.t.d, 1, 0, 150, x.u.d, "");
            }
            number("TPA", "Less D at high throttle", q.tpa, 5, 0, 100, u.tpa, " %");
            number("Motor idle", "How fast the props turn at zero throttle", q.idle, 0.5f, 2, 20, u.idle, " %");
        } else if (page_ == 3) {
            flip("FPV camera", "Off: the game's own view", c.fly.camera, true, "On", "Off");
            number("Camera tilt", "More tilt for more speed", c.fly.tilt, 5, -30, 80, usual.fly.tilt, " deg");
            number("Field of view", "Wider shows more and feels faster", c.fly.lens, 5, 40, 130, usual.fly.lens, " deg");
            flip("Center cross", "A small cross in the middle of the FPV picture", c.fly.cross, true, "On", "Off");
            flip("Hide the drone", "Keeps its body and props out of the FPV picture", c.fly.hide, true, "On", "Off");
        } else {
            static const char* const names[4] = {"Roll", "Pitch", "Throttle", "Yaw"};
            for (int i = 0; i < 4; i++) {
                Row r{names[i], "CH" + std::to_string(c.at[i] + 1) + (c.back[i] ? " reversed" : ""),
                      "Cross: set it by moving the stick. Left or right: reverse it", AXIS, true};
                r.which = i;
                v.push_back(r);
            }
            v.push_back({"Arm switch", c.arm ? "CH" + std::to_string(std::abs(c.arm)) + (c.arm < 0 ? " low" : " high") : "none",
                         "Cross: set it by flipping the switch. None: throttle down arms", ARM, false});
            pad("Menu, pad", "Two or more buttons, held together for half a second", c.padMenu, usual.padMenu);
            pad("Radio on/off, pad", "Between the radio and the game's own controls", c.padToggle, usual.padToggle);
            key("Menu, keyboard", "Opens and closes this menu", c.menuKey, usual.menuKey);
            key("Radio on/off, keyboard", "Between the radio and the game's own controls", c.key, usual.key);
        }
        return v;
    }

    void act(const Row& r, Move m, Config& c) {
        const int way = m == LEFT ? -1 : 1;
        const bool turn = m == LEFT || m == RIGHT;
        quad::Setup& q = c.fly.quad;
        switch (r.kind) {
            case NUMBER:
                if (m == RESET) *r.number = r.normal;
                else if (turn) {  // onto the next whole step
                    const float at = *r.number / r.by, to = way > 0 ? std::floor(at + 1.001f) : std::ceil(at - 1.001f);
                    *r.number = std::clamp(to * r.by, r.least, r.most);
                }
                break;
            case SWITCH:
                *r.on = m == RESET ? r.usual : !*r.on;
                break;
            case PRESET: {
                const int n = settings::kPresetCount, p = settings::preset(c);
                const int to = m == RESET ? 0 : p < 0 ? (way > 0 ? 0 : n - 1) : (p + way + n) % n;
                q.roll = q.pitch = q.yaw = settings::kPresets[to].rate;
                break;
            }
            case DRONE:
                if (m == OK || m == RESET) settings::makeKayouMini(c);
                break;
            case AXIS:
                if (m == RESET) settings::bind(c, r.which, r.which), c.back[r.which] = false;
                else if (turn) c.back[r.which] = !c.back[r.which];
                else wait_ = Wait::LET_GO;
                break;
            case ARM:
                if (m == RESET) c.arm = 0;
                else if (m == OK) wait_ = Wait::LET_GO;
                break;
            case KEY:
                if (m == RESET) setKey(r, int(r.normal), c);
                else if (m == OK) wait_ = Wait::LET_GO;
                break;
            case PAD:
                if (m == RESET) setPad(r, uint32_t(r.normal), c);
                else if (m == OK) wait_ = Wait::LET_GO;
                break;
        }
        waited_ = 0, buttons_ = 0;
    }

    static void setKey(const Row& r, int to, Config& c) {
        int& other = r.key == &c.key ? c.menuKey : c.key;
        if (other == to) other = *r.key;  // the two never share one
        *r.key = to;
    }
    static void setPad(const Row& r, uint32_t to, Config& c) {
        uint32_t& other = r.pad == &c.padMenu ? c.padToggle : c.padMenu;
        if (to && other == to) other = *r.pad;
        *r.pad = to;
    }

    void bindFrom(const Input& in, Config& c) {
        const std::vector<Row> rows = list(c);
        const Row& r = rows[size_t(row_[page_])];
        const bool stick = r.kind == AXIS || r.kind == ARM;
        if ((waited_ += in.time) > 6 || (stick && !in.radio)) return void(wait_ = Wait::NONE);
        if (wait_ == Wait::LET_GO) {  // the press that began this is let go first
            if (in.pad || waited_ < 0.2f) return;
            wait_ = Wait::READY;
            for (int i = 0; i < settings::kChannels; i++) rest_[i] = in.channels[i];
            return;
        }
        if (r.kind == KEY) {
            if (!in.key) return;
            if (in.key != 0x1B) setKey(r, in.key, c);  // (Escape leaves it as it was)
        } else if (r.kind == PAD) {
            if (in.pad) return void(buttons_ |= in.pad);
            if (!buttons_) return;
            uint32_t known = 0;
            int n = 0;
            for (const settings::Button& b : settings::kButtons) if (buttons_ & b.bit) known |= b.bit, n++;
            buttons_ = 0;
            if (n < 2) return;  // one alone would take a button from the game: still waiting
            setPad(r, known, c);
        } else {
            int most = -1;
            for (int i = r.kind == ARM ? 4 : 0; i < settings::kChannels; i++)
                if (most < 0 || std::fabs(in.channels[i] - rest_[i]) > std::fabs(in.channels[most] - rest_[most])) most = i;
            const float by = in.channels[most] - rest_[most];
            if (std::fabs(by) < 0.6f) return;
            if (r.kind == ARM) c.arm = by > 0 ? most + 1 : -(most + 1);
            else settings::bind(c, r.which, most), c.back[r.which] = by < 0;
        }
        wait_ = Wait::NONE;
    }

    std::string ask(const Row& r) const {
        static const char* const ways[4] = {"Push roll to the right", "Push pitch forward", "Push the throttle up from the bottom", "Push yaw to the right"};
        if (r.kind == AXIS) return ways[r.which];
        if (r.kind == ARM) return "Flip the switch to armed";
        return r.kind == KEY ? "Press the new key" : "Press the new buttons together, then let go";
    }

    static std::string keyText(int vk) {
        if (vk >= 0x70 && vk <= 0x87) return "F" + std::to_string(vk - 0x6F);
        if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) return std::string(1, char(vk));
        struct Name { int vk; const char* name; };
        static constexpr Name kNames[] = {{0x20, "Space"}, {0x0D, "Enter"}, {0x09, "Tab"}, {0x08, "Backspace"}, {0x21, "Page Up"}, {0x22, "Page Down"},
                                          {0x23, "End"}, {0x24, "Home"}, {0x2D, "Insert"}, {0x2E, "Delete"}, {0x25, "Left"}, {0x26, "Up"},
                                          {0x27, "Right"}, {0x28, "Down"}, {0x10, "Shift"}, {0x11, "Ctrl"}, {0x12, "Alt"}};
        for (const Name& n : kNames) if (n.vk == vk) return n.name;
        char t[16];
        snprintf(t, sizeof(t), "key 0x%02X", unsigned(vk) & 0xFF);
        return t;
    }

    bool open_ = false;
    int page_ = 0, row_[kPages] = {};
    Move last_ = NOTHING;
    float repeat_ = 0, waited_ = 0;
    int fast_ = 0;
    Wait wait_ = Wait::NONE;
    uint32_t buttons_ = 0;
    float rest_[settings::kChannels] = {};
};

}  // namespace menu
