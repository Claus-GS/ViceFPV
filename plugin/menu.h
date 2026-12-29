// The settings menu: its pages, what the buttons do in it, and what panel.h draws of it. Nothing of the game or of Windows in it.
// Changes count at once. ViceFPV.cpp writes them to the ini when the menu closes.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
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
    float channels[settings::kInputs] = {};
    int launch = 0;          // the first page's first row: 1 Launch drone, 2 Stop drone, 0 no such row (in a race)
    float time = 0;          // seconds since the last frame
    panel::Prompts prompts = panel::Prompts::PLAYSTATION;  // what is in the player's hands, for the foot's buttons
};

class Menu {
public:
    bool isOpen() const { return open_; }
    bool binding() const { return wait_ != Wait::NONE; }
    bool launched() { return std::exchange(launched_, false); }  // that row was chosen, and the menu has closed
    void open() { launched_ = false, open_ = true, wait_ = Wait::NONE, repeat_ = 0, page_ = kHome, row_[kHome] = first_ = 0; }
    void close() { open_ = false, wait_ = Wait::NONE; }

    void frame(const Input& in, Config& c) {
        if (!open_) return;
        extra_ = in.launch ? 2 : 0;
        row_[kHome] = std::min(row_[kHome], kPages + extra_ - 1);
        if (binding()) return bindFrom(in, c);
        Move m = in.press;
        // held: again after 0.4 s, then ever faster
        if (in.held == NOTHING || in.held != last_) repeat_ = 0, fast_ = 0, last_ = in.held;
        else if ((repeat_ += in.time) > (fast_ ? 0.06f : 0.4f)) {
            repeat_ = 0, fast_++;
            if (m == NOTHING) m = in.held;
        }
        if (m == NOTHING) return;
        if (page_ == kHome) return home(m, c);
        const std::vector<Row> rows = list(c);
        const int n = int(rows.size());
        int& row = row_[page_];
        if (m == UP) row = (row + n - 1) % n;
        else if (m == DOWN) row = (row + 1) % n;
        else if (m == PAGE_BACK) turnTo((page_ + kPages - 1) % kPages);
        else if (m == PAGE_ON) turnTo((page_ + 1) % kPages);
        else if (m == BACK) row_[kHome] = page_ + extra_, page_ = kHome, first_ = 0;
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
            look.title = "ViceFPV";
            look.status = in.radio ? std::string(in.launch == 1 ? "Radio connected" : "Radio connected, the drone waits") : std::string(in.missing);
            look.statusColor = in.radio ? panel::kGood : panel::kWarn;
            const std::string values[kPages] = {c.fly.camera ? "FPV" : "Game's own", settings::channelsText(c.at)};
            if (in.launch) shown.push_back({Kind::ACTION, in.launch == 1 ? "Launch drone" : "Stop drone", "",
                                            in.launch == 1 ? "From where you stand. On foot only" : "Back to where you launched it", "drone"});
            if (in.launch) {
                shown.push_back({Kind::SWITCH, "Suicide drone", "", "It blows up on whatever it hits", "drone"});
                shown.back().on = c.suicide;
            }
            for (int i = 0; i < kPages; i++) shown.push_back({Kind::PAGE, kPageNames[i], values[i], kPageTips[i], kPageIcons[i]});
            look.hints = {{'a', in.launch && !row_[kHome] ? "Go" : in.launch && row_[kHome] == 1 ? "Change" : "Open"}, {'b', "Close"}};
        } else {
            look.title = kPageNames[page_];
            for (const Row& r : list(c)) shown.push_back(shownAs(r, c, in));
            const Row r = list(c)[size_t(row_[page_])];
            if (binding()) {
                shown[size_t(row_[page_])].value = "...";
                look.note = "Wait 6 seconds to leave it as it was";
            } else {
                if (r.kind == SWITCH && isOnOff(r)) look.hints = {{'a', "Change"}};
                else if (r.kind >= AXIS) look.hints = {{'a', "Set"}};
                look.hints.push_back({'b', "Back"});
                if (r.kind == AXIS) look.hints.push_back({'<', "Reverse"});
                else if (r.step && !(r.kind == SWITCH && isOnOff(r))) look.hints.push_back({'<', "Change"});
                look.hints.push_back({'x', "Default"});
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
    static constexpr int kPages = 2, kControls = 1, kHome = kPages;  // (the first page, which leads to the others)

private:
    enum Kind { NUMBER, SWITCH, AXIS, KEY, PAD, RADIO };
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
        settings::Switch* button = nullptr;
    };
    enum class Wait { NONE, LET_GO, READY };
    static constexpr const char* kPageNames[kPages] = {"Camera", "Controls"};
    static constexpr const char* kPageIcons[kPages] = {"camera", "controls"};
    static constexpr const char* kPageTips[kPages] = {"FPV view, tilt, center cross",
                                                      "Sticks, buttons and keys"};

    void turnTo(int page) { page_ = page, row_[page] = first_ = 0; }
    void home(Move m, Config& c) {
        int& row = row_[kHome];
        const int n = kPages + extra_;
        if (m == UP) row = (row + n - 1) % n;
        else if (m == DOWN) row = (row + 1) % n;
        else if (extra_ && row == 0) { if (m == OK) launched_ = true, close(); else if (m == BACK) close(); }
        else if (extra_ && row == 1) { if (m == BACK) close(); else if (m == OK || m == LEFT || m == RIGHT) c.suicide = !c.suicide; else if (m == RESET) c.suicide = false; }
        else if (m == OK || m == RIGHT) turnTo(row - extra_);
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
            const auto button = [&](const char* name, const char* about, settings::Switch& at) {
                Row r{name, settings::switchText(at), about, RADIO, false};
                r.button = &at;
                v.push_back(r);
            };
            button("Circle, radio", "In a race: Circle. Else: launch or stop", c.circle);
            button("Square, radio", "In a race: Square. Own flight: the view", c.square);
            button("Suicide, radio", "Own drone: blows up while the switch is on", c.suicideOn);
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
            case AXIS:
                if (m == RESET) settings::bind(c, r.which, r.which), c.back[r.which] = false;
                else if (turn) c.back[r.which] = !c.back[r.which];
                else wait_ = Wait::LET_GO;
                break;
            case KEY:
                if (m == RESET) setKey(r, int(r.normal), c);
                else if (m == OK) wait_ = Wait::LET_GO;
                break;
            case PAD:
                if (m == RESET) setPad(r, uint32_t(r.normal), c);
                else if (m == OK) wait_ = Wait::LET_GO;
                break;
            case RADIO:
                if (m == RESET) *r.button = {};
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
        const bool stick = r.kind == AXIS || r.kind == RADIO;
        if ((waited_ += in.time) > 6 || (stick && !in.radio)) return void(wait_ = Wait::NONE);
        if (wait_ == Wait::LET_GO) {  // the press that began this is let go first
            if (in.pad || waited_ < 0.2f) return;
            wait_ = Wait::READY;
            for (int i = 0; i < settings::kInputs; i++) rest_[i] = in.channels[i];
            return;
        }
        if (r.kind == RADIO) {  // the first that goes to one of its ends; the sticks' own channels don't count
            for (int i = 0; i < settings::kInputs; i++) {
                const float now = in.channels[i];
                if (i == c.at[0] || i == c.at[1] || i == c.at[2] || i == c.at[3] || std::fabs(now) < 0.6f || std::fabs(now - rest_[i]) < 0.6f) continue;
                const settings::Switch to{i, now < 0};
                for (settings::Switch* other : {&c.circle, &c.square, &c.suicideOn}) if (other != r.button && *other == to) *other = *r.button;
                *r.button = to;
                return void(wait_ = Wait::NONE);
            }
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
            for (int i = 0; i < settings::kChannels; i++)
                if (most < 0 || std::fabs(in.channels[i] - rest_[i]) > std::fabs(in.channels[most] - rest_[most])) most = i;
            const float by = in.channels[most] - rest_[most];
            if (std::fabs(by) < 0.6f) return;
            settings::bind(c, r.which, most), c.back[r.which] = by < 0;
        }
        wait_ = Wait::NONE;
    }

    std::string ask(const Row& r) const {
        static const char* const ways[4] = {"Push roll to the right", "Push pitch forward", "Push the throttle up from the bottom", "Push yaw to the right"};
        if (r.kind == AXIS) return ways[r.which];
        if (r.kind == RADIO) return "Press the button or flip the switch";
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
    float rest_[settings::kInputs] = {};
    int extra_ = 0;  // the first page's rows above its pages: Launch and Suicide drone, or none (in a race)
    bool launched_ = false;
};

}  // namespace menu
