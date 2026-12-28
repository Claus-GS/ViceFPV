// The settings menu: its pages, what the buttons do in it, and what panel.h draws of it. Nothing of the game or of Windows in it.
// Changes count at once. ViceDrone.cpp writes them to the ini when the menu closes.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "panel.h"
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
    const char* missing = "No radio on USB";  // while there is none: what is wrong
    float channels[settings::kChannels] = {};
    float time = 0;          // seconds since the last frame
    panel::Prompts prompts = panel::Prompts::PLAYSTATION;  // what is in the player's hands, for the foot's buttons
};

class Menu {
public:
    bool isOpen() const { return open_; }
    bool binding() const { return wait_ != Wait::NONE; }
    void open() { open_ = true, wait_ = Wait::NONE, repeat_ = 0, page_ = kHome, row_[kHome] = first_ = 0; }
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
        if (page_ == kHome) return home(m);
        const std::vector<Row> rows = list(c);
        const int n = int(rows.size());
        int& row = row_[page_];
        if (m == UP) row = (row + n - 1) % n;
        else if (m == DOWN) row = (row + 1) % n;
        else if (m == PAGE_BACK) turnTo((page_ + kPages - 1) % kPages);
        else if (m == PAGE_ON) turnTo((page_ + 1) % kPages);
        else if (m == BACK) row_[kHome] = page_, page_ = kHome, first_ = 0;
        else act(rows[size_t(row)], m, c);
    }

    // CANVAS: see panel.h.
    template <class Canvas>
    void draw(Canvas& to, const Config& c, const Input& in) {
        if (!open_) return;
        using panel::Kind;
        panel::Look look;
        look.prompts = in.prompts;
        std::vector<panel::Row> shown;
        if (page_ == kHome) {
            look.title = "ViceDrone";
            look.status = in.radio ? std::string("Radio connected, the drone waits") : std::string(in.missing);
            look.statusColor = in.radio ? panel::kGood : panel::kWarn;
            const int p = settings::preset(c);
            const std::string values[kPages] = {p < 0 ? "Your own" : settings::kPresets[p].name, settings::kayouMini(c) ? "KayouMini 2.5" : "Your own",
                                                "", c.fly.camera ? "FPV" : "Game's own", settings::channelsText(c.at)};
            for (int i = 0; i < kPages; i++) shown.push_back({Kind::PAGE, kPageNames[i], values[i], kPageTips[i], kPageIcons[i]});
            look.hints = {{'a', "Open"}, {'b', "Close"}};
        } else {
            look.title = kPageNames[page_];
            for (const Row& r : list(c)) shown.push_back(shownAs(r, c, in));
            const Row r = list(c)[size_t(row_[page_])];
            if (binding()) {
                shown[size_t(row_[page_])].value = "...";
                look.note = "Wait 6 seconds to leave it as it was";
            } else {
                if (r.kind == SWITCH && isOnOff(r)) look.hints = {{'a', "Change"}};
                else if (r.kind == DRONE) look.hints = {{'a', "Select"}};
                else if (r.kind >= AXIS) look.hints = {{'a', "Set"}};
                look.hints.push_back({'b', "Back"});
                if (r.kind == AXIS) look.hints.push_back({'<', "Reverse"});
                else if (r.step && !(r.kind == SWITCH && isOnOff(r))) look.hints.push_back({'<', "Change"});
                if (r.kind != DRONE) look.hints.push_back({'x', "Default"});
            }
            if (binding()) shown[size_t(row_[page_])].tip = ask(r);
        }
        if (page_ == kControls) {
            look.live = true, look.radio = in.radio, look.missing = in.missing;
            for (int i = 0; i < 4; i++) look.sticks[i] = in.channels[c.at[i]] * (c.back[i] ? -1.f : 1.f);
            for (int i = 0; i < settings::kChannels; i++) look.channels[i] = in.channels[i];
        }
        const int hot = row_[page_];
        first_ = panel::scroll(first_, hot, int(shown.size()));
        look.tip = shown[size_t(hot)].tip;
        panel::Painter<Canvas>(to).draw(look, shown, hot, first_);
    }

    int page() const { return page_; }
    int row() const { return row_[page_]; }
    void go(int page, int row) { page_ = page, row_[page] = row, first_ = 0; }
    static constexpr int kPages = 5, kControls = 4, kHome = kPages;  // (the first page, which leads to the others)

private:
    enum Kind { NUMBER, SWITCH, PRESET, MODEL, DRONE, AXIS, ARM, KEY, PAD };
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
    static constexpr const char* kPageNames[kPages] = {"Rates", "Drone", "Tune", "Camera", "Controls"};
    static constexpr const char* kPageIcons[kPages] = {"rates", "drone", "tune", "camera", "controls"};
    static constexpr const char* kPageTips[kPages] = {"How fast it turns, acro or angle", "Whoop to 7 inch, or your own",
                                                      "P, I and D, for the motor simulation only", "FPV view, tilt, center cross",
                                                      "Sticks, arm switch, buttons and keys"};

    void turnTo(int page) { page_ = page, row_[page] = first_ = 0; }
    void home(Move m) {
        int& row = row_[kHome];
        if (m == UP) row = (row + kPages - 1) % kPages;
        else if (m == DOWN) row = (row + 1) % kPages;
        else if (m == OK || m == RIGHT) turnTo(row);
        else if (m == BACK) close();
    }

    static bool isOnOff(const Row& r) { return r.value == "On" || r.value == "Off"; }
    static panel::Row shownAs(const Row& r, const Config& c, const Input& in) {
        using panel::Kind;
        panel::Row to{Kind::ACTION, r.name, r.value, r.about};
        if (r.kind == NUMBER) to.kind = Kind::SLIDER, to.part = (*r.number - r.least) / (r.most - r.least);
        else if (r.kind == SWITCH && isOnOff(r)) to.kind = Kind::SWITCH, to.on = *r.on, to.value.clear();
        else if (r.step) to.kind = Kind::PICK;
        if (r.kind == AXIS && in.radio) to.mark = in.channels[c.at[r.which]] * (c.back[r.which] ? -1.f : 1.f);
        return to;
    }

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
            v.push_back({"Preset", p < 0 ? "Your own" : settings::kPresets[p].name, "All three axes at once, or set your own below", PRESET, true});
            struct Axis { const char *a, *b, *e; quad::Rate& r; const quad::Rate& u; };
            for (const Axis& x : {Axis{"Roll center", "Roll max", "Roll expo", q.roll, u.roll}, Axis{"Pitch center", "Pitch max", "Pitch expo", q.pitch, u.pitch},
                                  Axis{"Yaw center", "Yaw max", "Yaw expo", q.yaw, u.yaw}}) {
                number(x.a, "How quick it is near the middle of the stick", x.r.center, 10, 10, 500, x.u.center, "");
                number(x.b, "Degrees a second at full stick", x.r.max, 10, 100, 1800, x.u.max, "");
                number(x.e, "Higher: softer in the middle, sharper at the end", x.r.expo, 0.05f, 0, 1, x.u.expo, "");
            }
            flip("Flight mode", "Acro holds its angle, Angle levels itself", q.angle, u.angle, "Angle", "Acro");
            number("Angle limit", "The most it leans, in angle mode only", q.angleMost, 5, 10, 80, u.angleMost, "\u00B0");
        } else if (page_ == 1) {
            const auto simulation = [&] {
                flip("Motor simulation", "An experiment: a KayouMini by its weight and PIDs", q.simulated, u.simulated, "On", "Off");
            };
            if (!q.simulated) {
                const int m = settings::model(c);
                v.push_back({"Drone", m < 0 ? "Your own" : settings::kModels[m].name,
                             m < 0 ? "Left or right: a ready one. Your changes go" : settings::kModels[m].about, MODEL, true});
                number("Power", "Thrust to weight. Higher climbs harder", q.power, 0.5f, 1.5f, 20, u.power, " : 1");
                number("Top speed", "Level and flat out", q.quick, 5 / 3.6f, 30 / 3.6f, 300 / 3.6f, u.quick, " km/h", 3.6f);
                number("Turn delay", "Small drones follow the sticks sooner", q.turnLag, 5, 10, 100, u.turnLag, " ms");
                number("Motor delay", "Small props speed up sooner", q.pushLag, 5, 10, 150, u.pushLag, " ms");
                number("Gravity", "1 is real. Lower floats more", q.gravity, 0.1f, 0.2f, 3, u.gravity, "");
                simulation();
                return v;
            }
            v.push_back({"Drone", settings::kayouMini(c) ? "KayouMini 2.5" : "Your own", "Puts the KayouMini 2.5 and its tune back", DRONE, false});
            number("Weight", "With the battery. Heavier climbs and turns slower", q.weight, 5, 40, 1000, u.weight, " g");
            number("Thrust", "All four motors at full throttle", q.thrust, 20, 100, 8000, u.thrust, " g");
            v.back().value += "  (" + settings::number(std::round(q.ratio() * 10) / 10) + " : 1)";
            number("Top speed", "Level and flat out", q.topSpeed, 5 / 3.6f, 30 / 3.6f, 300 / 3.6f, u.topSpeed, " km/h", 3.6f);
            number("Gravity", "1 is real. Lower floats more", q.gravity, 0.1f, 0.2f, 3, u.gravity, "");
            simulation();
        } else if (page_ == 2) {
            flip("Motor simulation", "The tune only counts with this on", q.simulated, u.simulated, "On", "Off");
            if (!q.simulated) return v;
            struct Axis { const char *p, *i, *d; quad::Pid& t; const quad::Pid& u; };
            for (const Axis& x : {Axis{"Roll P", "Roll I", "Roll D", q.tuneRoll, u.tuneRoll}, Axis{"Pitch P", "Pitch I", "Pitch D", q.tunePitch, u.tunePitch},
                                  Axis{"Yaw P", "Yaw I", "Yaw D", q.tuneYaw, u.tuneYaw}}) {
                number(x.p, "How hard it goes for the turn you ask for", x.t.p, 1, 10, 200, x.u.p, "");
                number(x.i, "How firmly it holds its angle", x.t.i, 1, 0, 250, x.u.i, "");
                number(x.d, "Brakes the turn. Too little and it overshoots", x.t.d, 1, 0, 150, x.u.d, "");
            }
            number("TPA", "Less D at high throttle", q.tpa, 5, 0, 100, u.tpa, " %");
            number("Motor idle", "How fast the props turn at zero throttle", q.idle, 0.5f, 2, 20, u.idle, " %");
        } else if (page_ == 3) {
            flip("FPV camera", "Off: the game's own view", c.fly.camera, true, "On", "Off");
            number("Camera tilt", "More tilt for more speed", c.fly.tilt, 5, -30, 80, usual.fly.tilt, "\u00B0");
            number("Field of view", "Wider shows more and feels faster", c.fly.lens, 5, 40, 130, usual.fly.lens, "\u00B0");
            flip("Center cross", "A small cross in the middle of the FPV picture", c.fly.cross, true, "On", "Off");
            flip("Hide the drone", "Keeps its body and props out of the picture", c.fly.hide, true, "On", "Off");
        } else {
            static const char* const names[4] = {"Roll", "Pitch", "Throttle", "Yaw"};
            for (int i = 0; i < 4; i++) {
                Row r{names[i], "CH" + std::to_string(c.at[i] + 1) + (c.back[i] ? " reversed" : ""),
                      "Set it by moving the stick", AXIS, true};
                r.which = i;
                v.push_back(r);
            }
            v.push_back({"Arm switch", c.arm ? "CH" + std::to_string(std::abs(c.arm)) + (c.arm < 0 ? " low" : " high") : "none",
                         "Set by flipping it. None: throttle down arms", ARM, false});
            pad("Menu, pad", "Two buttons or more, held for half a second", c.padMenu, usual.padMenu);
            pad("Radio on/off, pad", "Switches between the radio and the game's own", c.padToggle, usual.padToggle);
            key("Menu, keyboard", "Opens and closes this menu", c.menuKey, usual.menuKey);
            key("Radio on/off, keyboard", "Switches between the radio and the game's own", c.key, usual.key);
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
            case MODEL: {
                const int n = settings::kModelCount, p = settings::model(c);
                settings::take(c, settings::kModels[m == RESET ? 0 : p < 0 ? (way > 0 ? 0 : n - 1) : (p + way + n) % n]);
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
    int page_ = kHome, row_[kPages + 1] = {};
    int first_ = 0;  // the first row drawn
    Move last_ = NOTHING;
    float repeat_ = 0, waited_ = 0;
    int fast_ = 0;
    Wait wait_ = Wait::NONE;
    uint32_t buttons_ = 0;
    float rest_[settings::kChannels] = {};
};

}  // namespace menu
