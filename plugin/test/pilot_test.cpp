// The flight and the race's rules in a stand-in game: no GTA, no Windows. scripts/build.sh runs it.
#include "../menu.h"
#include "../pilot.h"

#include <chrono>
#include <cstdio>
#include <string>

using quad::Vec;
static int g_bad, g_all;
#define CHECK(c, what) (g_all++, (c) ? void() : (g_bad++, void(printf("FAILED line %d: %s\n", __LINE__, what))))

struct World {
    Vec at{100, 200, 30}, v, rot{0, 0, 1.f}, camAt, camRot;
    bool frozen = false, plain = true, cam = false, camShown = true, camBroken = false, looseOnly = false, loose = false, shown = true;
    float wallY = 1e9f, hover = 0;  // HOVER: how much of the given speed the game takes off a frame
    int moves = 0, points = 0, camOffs = 0, backs = 0;
    std::string said;
    Vec position() { return at; }
    Vec rotation() { return rot; }
    float speed() { return quad::length(v); }
    void point(Vec a) { rot = a, points++; }
    void move(Vec to) { v = to, moves++; }
    bool plainView() { return plain && !cam; }
    Vec shownFrom() {
        if (!cam || !camShown || camBroken || (looseOnly && !loose)) return {0, 0, 500};
        return loose ? camAt : at + fix;
    }
    Vec fix;
    float fov = 0;
    bool cameraOn(float f, Vec nose) { return fov = f, fix = nose, loose = false, cam = true; }
    void cameraAt(Vec a, Vec r) { camAt = a, camRot = r; }
    void cameraTurn(Vec r) { camAt = at + fix, camRot = r; }
    void cameraLoose() { loose = true; }
    void lens(float f) { fov = f; }
    void show(bool on) { shown = on; }
    void cameraOff(bool back) { cam = false, camOffs++, backs += back; }
    void say(const char* t) { said = t; }
    void physics(float dt) {
        if (frozen) { v = {}; return; }
        v = v * (1 - hover);
        at = at + v * dt;
        if (at.y > wallY) at.y = wallY, v.y = 0;
    }
};

struct Run {
    World w;
    pilot::Pilot<World> p{w};
    pilot::Settings c;
    pilot::Radio r{true, true, false, {}};
    bool wanted = true;
    Run() { p.sit(); }
    void go(float s, float dt = 1 / 90.f) {
        for (float t = 0; t < s; t += dt) p.frame(r, c, wanted, dt), w.physics(dt);
    }
    void takeOff(float throttle = 0.5f) { r.sticks = {}, go(0.1f), r.sticks.throttle = throttle; }
};

static bool near(float a, float b, float by) { return std::fabs(a - b) < by; }

static void flight() {
    quad::Setup c;
    quad::Rate b;
    CHECK(near(quad::rate(1, b), 670 * quad::kRad, 1e-3f) && near(quad::rate(-1, b), -670 * quad::kRad, 1e-3f), "full stick is the max rate");
    CHECK(near(quad::rate(0.5f, b), (35 + 600 * 0.25f) * quad::kRad, 1e-3f), "half a stick, as Betaflight's Actual rates");
    CHECK(near(quad::rate(-0.5f, {200, 670, 0.54f}), -quad::rate(0.5f, {200, 670, 0.54f}), 1e-4f), "both ways the same");
    CHECK(quad::rate(0, b) == 0, "centre stick: no turn");
    auto fly = [&](quad::Sticks s, float time) { quad::Drone d; d.reset({}, 0); for (float t = 0; t < time; t += 0.01f) d.step(s, c, 0.01f); return d; };
    CHECK(quad::up(fly({0.5f, 0, 0, 0}, 0.2f).q).x > 0.1f, "roll right leans right");
    CHECK(quad::forward(fly({0, 0.5f, 0, 0}, 0.2f).q).z < -0.1f, "pitch forward drops the nose");
    CHECK(quad::forward(fly({0, 0, 0.5f, 0}, 0.2f).q).x > 0.1f, "yaw right turns the nose right");
    CHECK(fly({0, 0, 0, 1}, 1).speed.z > 15, "full throttle climbs");
    CHECK(fly({}, 1).speed.z < -5, "no throttle falls");
    // it stays where it was put: acro
    quad::Drone d;
    d.reset({}, 0);
    for (int i = 0; i < 20; i++) d.step({0, 0.5f, 0, 0.3f}, c, 0.01f);
    for (int i = 0; i < 20; i++) d.step({0, 0, 0, 0.3f}, c, 0.01f);
    const float held = quad::angles(d.q).x;
    for (int i = 0; i < 100; i++) d.step({0, 0, 0, 0.3f}, c, 0.01f);
    CHECK(held < -0.2f && near(quad::angles(d.q).x, held, 0.02f), "acro keeps its angle with the stick let go");
    // angle mode comes back level
    c.angle = true;
    for (int i = 0; i < 150; i++) d.step({0, 0, 0, 0.3f}, c, 0.01f);
    CHECK(near(quad::angles(d.q).x, 0, 0.02f), "angle mode levels itself");
    for (int i = 0; i < 150; i++) d.step({1, 0, 0, 0.3f}, c, 0.01f);
    CHECK(near(quad::angles(d.q).y, 55 * quad::kRad, 0.03f), "and leans to its limit");
    c.angle = false;
    // the direct flight is 0.2.0's: these are the place and the angles its own code gave
    {
        const Vec was[] = {{31.866f, -12.468f, -6.451f}, {0.055f, 0.833f, 0.270f},
                           {62.829f, -33.031f, -6.691f}, {0.590f, 1.517f, 1.455f},
                           {73.862f, -35.850f, -10.022f}, {0.294f, 1.669f, -0.923f},
                           {108.641f, -75.381f, -5.959f}, {0.634f, -0.868f, 1.142f},};
        quad::Drone o;
        o.reset({}, 0.5f);
        for (int i = 0; i < 600; i++) {
            const float t = float(i) / 60;
            o.step({0.5f * std::sin(t * 2), 0.4f * std::cos(t * 3), 0.3f * std::sin(t * 5), 0.5f + 0.4f * std::sin(t)}, c, 1 / 60.f);
            if (i % 150 == 149) CHECK(quad::length(o.at - was[i / 150 * 2]) < 0.05f && quad::length(quad::angles(o.q) - was[i / 150 * 2 + 1]) < 0.01f, "flies as 0.2.0 did");
        }
        CHECK(!c.simulated, "and it is the one you start with");
    }
    // the top speed set is the one it has
    d.reset({}, 0);
    d.q = quad::turn({-std::acos(1 / c.power), 0, 0});
    for (int i = 0; i < 3000; i++) d.step({0, 0, 0, 1}, c, 0.01f), d.speed.z = 0;
    CHECK(near(quad::length(d.speed), c.quick, 1.5f), "top speed");
    // every drone of the menu: as strong, fast and quick as it says, and none sinks, wobbles or runs away
    for (const settings::Model& m : settings::kModels) {
        settings::Config o;
        settings::take(o, m);
        CHECK(settings::kModels + settings::model(o) == &m, m.name);
        quad::Setup h = o.fly.quad;
        quad::Drone e;
        const auto run = [&](quad::Sticks k, float seconds) { for (float t = 0; t < seconds; t += 1 / 60.f) e.step(k, h, 1 / 60.f); };
        e.reset({}, 0), e.q = quad::turn({-std::acos(1 / h.power), 0, 0});
        for (int i = 0; i < 3000; i++) e.step({0, 0, 0, 1}, h, 0.01f), e.speed.z = 0;
        CHECK(near(quad::length(e.speed) * 3.6f, m.kmh, m.kmh * 0.04f), "its top speed");
        // the stick that hovers, then the same lean and a bit more: it goes forward and doesn't fall out of the air
        float low = 0, high = 1;
        for (int i = 0; i < 20; i++) { const float t = (low + high) / 2; (h.power * (0.01f + 0.99f * t * (0.35f + 0.65f * t)) < 1 ? low : high) = t; }
        CHECK(low > 0.1f && low < 0.45f, "it hovers at a stick one can hold");
        h.angle = true, h.angleMost = 35, e.reset({}, 0), run({0, 0, 0, low}, 2);
        CHECK(std::fabs(e.speed.z) < 1.5f, "hovers");
        e.reset({}, 0), run({0, 1, 0, low + 0.15f}, 4);
        CHECK(e.speed.z > 0.5f && e.speed.y > 2, "forward, it keeps its lift");
        printf("%-18s hover at %2.0f %%, forward at 35 degrees %3.0f km/h, climbing %3.0f\n", m.name, low * 100, e.speed.y * 3.6f, e.speed.z * 3.6f);
        h.angle = false, e.reset({}, 0);
        float most = 0, back = 0;
        for (int i = 0; i < 60; i++) e.step({1, 0, 0, 0.4f}, h, 1 / 60.f), most = std::max(most, e.spin().y);
        for (int i = 0; i < 60; i++) e.step({0, 0, 0, 0.4f}, h, 1 / 60.f), back = std::min(back, e.spin().y);
        CHECK(near(most, 670 * quad::kRad, 0.05f) && back > -0.01f && std::fabs(e.spin().y) < 0.01f, "turns as told, and stops there");
        e.reset({}, 0);
        for (int i = 0; i < 1200; i++) e.step({std::sin(i * 0.31f), std::cos(i * 0.17f), std::sin(i * 0.07f), 0.5f + 0.5f * std::sin(i * 0.05f)}, h, i % 97 ? 1 / 60.f : 0.1f);
        CHECK(quad::finite(e.at) && quad::length(e.speed) * 3.6f < m.kmh * 1.6f, "wild sticks and a stutter don't throw it off");
    }
    // ---- the simulated one
    c.simulated = true;
    d.reset({}, 0);
    c.angle = true, c.angleMost = 80;
    float quick = 0;
    for (float lean = 0.6f; lean <= 1; lean += 0.01f) {  // the lean that neither climbs nor falls, flat out
        d.reset({}, 0);
        for (int i = 0; i < 1000; i++) d.step({0, lean, 0, 1}, c, 0.01f);
        if (d.speed.z > -0.5f) quick = std::max(quick, std::hypot(d.speed.x, d.speed.y));
    }
    c.angle = false, c.angleMost = 55;
    printf("level, flat out: %.0f km/h\n", quick * 3.6);
    CHECK(near(quick, c.topSpeed, 2), "top speed");
    // the KayouMini's tune on its weight: quick, and it stops where it is told
    for (int axis = 0; axis < 3; axis++) for (float gas : {0.f, 0.33f, 1.f}) {
        d.reset({}, 0);
        const auto turn = [&](float stick) { d.step({axis == 0 ? stick : 0, axis == 1 ? stick : 0, axis == 2 ? stick : 0, gas}, c, 0.001f); const quad::Vec w = d.spin(); return (axis == 0 ? w.y : axis == 1 ? -w.x : -w.z) / quad::kRad; };
        for (int i = 0; i < 200; i++) turn(0);
        float at60 = 0, top = 0, back = 0;
        for (int i = 0; i < 400; i++) { const float w = turn(1); top = std::max(top, w); if (i == 60) at60 = w; }
        for (int i = 0; i < 300; i++) back = std::min(back, turn(0));
        CHECK(at60 > 600 && top < 670 * 1.12f && back > -80, "a sharp turn, without wobble");
    }
    // weight counts
    const auto climb = [&](float grams) { quad::Setup h = c; h.weight = grams; quad::Drone e; e.reset({}, 0); for (int i = 0; i < 50; i++) e.step({0, 0, 0, 1}, h, 0.01f); return e.speed.z; };
    CHECK(climb(85) > climb(120) * 1.25f, "heavier climbs slower");
    CHECK(near(c.ratio(), 7.8f, 0.01f), "7.8 to 1");
    // moving, it keeps the lift it hovers on
    {
        quad::Drone e;
        quad::Setup h = c;
        h.angle = true, h.angleMost = 40, e.reset({}, 0);
        for (int i = 0; i < 300; i++) e.step({0, 1, 0, 0.45f}, h, 0.01f);
        CHECK(e.speed.z > 1.5f && e.speed.y > 10, "forward at under half throttle it still climbs");
    }
    c.simulated = false;
    // the same flight at 30 and 240 frames a second
    auto at = [&](float dt) { quad::Drone e; e.reset({}, 0); for (int i = 0, n = int(std::lround(1 / dt)); i < n; i++) e.step({0.1f, 0.2f, 0, 0.5f}, c, dt); return e.at; };
    CHECK(quad::length(at(1 / 30.f) - at(1 / 240.f)) < 0.5f, "the frame rate doesn't change the flight");
    // the game's angles say the same as the quaternion, in any attitude
    for (float x = -3; x < 3; x += 0.37f) for (float y = -3; y < 3; y += 0.41f) {
        const quad::Quat q = quad::unit(quad::heading(x) * quad::turn({y, 0, 0}) * quad::turn({0, x * y / 3, 0}));
        const Vec a = quad::angles(q);
        const quad::Quat k = quad::heading(a.z) * quad::turn({a.x, 0, 0}) * quad::turn({0, a.y, 0});
        CHECK(quad::length(quad::up(q) - quad::up(k)) + quad::length(quad::forward(q) - quad::forward(k)) < 5e-3f, "angles");
    }
}

static void race() {
    {
        Run t;
        t.w.at.z = -200;
        t.go(1);
        CHECK(!t.p.flying() && !t.w.cam && !t.w.moves, "under the map: left alone");
        t.w.at = {100, 200, 30}, t.w.plain = false;
        t.go(2.5f);
        CHECK(!t.p.flying(), "the race's own opening is left alone");
        t.w.plain = true, t.go(0.05f);
        CHECK(t.p.flying() && t.w.cam, "then the view is the drone's");
    }
    {
        Run t;
        t.r.sticks.throttle = 0.6f, t.go(1);
        CHECK(!t.w.moves && !t.w.points && t.p.hint() == pilot::Hint::THROTTLE_DOWN, "throttle up at the start does nothing");
        t.r.sticks.throttle = 0, t.go(0.5f);
        CHECK(!t.w.moves && t.p.hint() == pilot::Hint::READY, "down: ready, and still the game's");
        t.r.sticks.throttle = 0.6f, t.go(1);
        CHECK(t.w.v.z > 5 && t.w.at.z > 32, "up: it flies");
        CHECK(near(t.w.rot.z, 1, 0.01f), "the way it stood");
        CHECK(quad::length(t.w.camAt - t.w.at) < 0.5f && near(t.w.camRot.x, 25 * quad::kRad, 0.02f), "the camera on its nose, tilted");
    }
    {
        Run t;  // the countdown holds the drone
        t.w.frozen = true, t.takeOff(0.7f), t.r.sticks.pitch = 0.4f, t.go(3);
        CHECK(quad::length(t.w.at - Vec{100, 200, 30}) < 0.01f && near(t.w.rot.x, 0, 0.35f), "held: it doesn't tip over on the pad");
        t.w.frozen = false, t.r.sticks.pitch = 0, t.go(0.03f);
        CHECK(quad::length(t.w.v) < 6, "no saved-up speed at GO");
        t.go(1);
        CHECK(t.w.v.z > 5, "and off it goes");
    }
    {
        Run t;  // a wall
        t.w.rot.z = 0, t.w.wallY = 215;
        t.takeOff(0.5f), t.r.sticks.pitch = 0.6f, t.go(0.25f), t.r.sticks.pitch = 0, t.go(3);
        CHECK(near(t.w.at.y, 215, 0.01f) && std::fabs(t.w.v.y) < 4, "a wall stops it, and it doesn't push on harder and harder");
        t.w.at.y = 214.9f, t.r.sticks.pitch = -0.6f, t.go(0.5f), t.r.sticks.pitch = 0, t.go(1);
        CHECK(t.w.at.y < 214, "it flies away from the wall");
    }
    {
        Run t;  // the game's hovering eats a little of the speed
        t.w.hover = 0.05f, t.takeOff(0.6f), t.go(2);
        Run u;
        u.takeOff(0.6f), u.go(2);
        CHECK(near(t.w.at.z, u.w.at.z, 0.15f * (u.w.at.z - 30)), "it is made up for");
    }
    {
        Run t;  // set back to the start by the game
        t.takeOff(0.6f), t.go(2);
        t.w.at = {100, 200, 30}, t.w.v = {}, t.w.rot = {0, 0, 1}, t.w.moves = 0;
        t.go(1);
        CHECK(!t.w.moves && t.p.hint() == pilot::Hint::THROTTLE_DOWN && t.p.flying(), "a restart waits for the throttle again");
        t.takeOff(0.6f), t.go(1);
        CHECK(t.w.moves > 0, "and flies again");
    }
    {
        Run t;  // a long frame at speed is no restart
        t.takeOff(1), t.go(3);
        t.p.frame(t.r, t.c, true, 0.4f), t.w.physics(0.4f), t.w.moves = 0;
        t.go(0.2f);
        CHECK(t.w.moves > 10, "a hitch doesn't take the drone away");
    }
    {
        Run t;  // the game shows its results
        t.takeOff(0.6f), t.go(2);
        t.w.camShown = false, t.w.plain = false, t.go(1);
        CHECK(!t.p.flying() && !t.w.cam && t.w.camOffs == 1 && !t.w.backs, "the game's own camera is left on, the drone let go");
        CHECK(near(t.w.rot.x, 0, 0.01f) && near(t.w.rot.y, 0, 0.01f), "level");
        t.go(5);
        CHECK(!t.p.flying(), "and it stays the game's");
        t.w.plain = true, t.w.camShown = true, t.go(0.1f);
        CHECK(t.p.flying(), "until the ordinary view is back");
    }
    {
        Run t;  // a camera that never shows
        t.w.camBroken = true, t.takeOff(0.6f), t.go(3);
        CHECK(!t.w.cam && t.p.flying() && t.w.moves > 0 && !t.w.said.empty(), "the flight goes on in the game's view");
    }
    {
        Run t;  // the radio unplugged, the key pressed, the arm switch
        t.takeOff(0.6f), t.go(1), t.r.there = false, t.go(0.1f);
        CHECK(!t.p.flying() && !t.w.cam && t.w.backs == 1, "no radio: all the game's again");
        t.r.there = true, t.go(0.1f), t.takeOff(0.6f), t.go(0.5f), t.wanted = false, t.w.moves = 0, t.go(0.5f);
        CHECK(!t.p.flying() && !t.w.moves, "the key gives it back");
        t.wanted = true, t.r.armed = false, t.takeOff(0.6f), t.go(0.5f);
        CHECK(!t.w.moves, "not armed: nothing");
        t.r.armed = true, t.takeOff(0.6f), t.go(0.5f);
        CHECK(t.w.moves > 0, "armed: it flies");
        t.r.armed = false, t.w.moves = 0, t.go(0.5f);
        CHECK(t.w.moves == 1 && quad::length(t.w.v) == 0, "disarmed in the air: the game holds it");
    }
}

static void view() {
    Run t;
    t.takeOff(0.6f), t.go(1);
    CHECK(!t.w.loose && !t.w.shown, "the camera is the game's to carry, the body not drawn");
    t.c.hide = false, t.c.lens = 110, t.go(0.1f);
    CHECK(t.w.shown && t.w.fov == 110, "both change in flight");
    t.c.hide = true, t.go(0.1f), t.c.camera = false, t.go(0.1f);
    CHECK(!t.w.cam && t.w.shown && t.w.backs == 1 && t.p.flying(), "the FPV camera off: the game's view, with the drone in it");
    t.c.camera = true, t.go(0.1f);
    CHECK(t.w.cam && !t.w.shown, "and on again");
    t.r.sticks.pitch = 0.5f, t.go(0.2f), t.r.held = true, t.w.moves = 0, t.go(1);
    CHECK(t.w.moves == 1 && quad::length(t.w.v) == 0 && near(t.w.rot.x, 0, 0.01f) && t.w.cam, "the menu open: it waits, level");
    t.r.sticks.throttle = 0, t.go(0.1f), t.r.sticks.throttle = 0.6f, t.go(0.1f), t.r.held = false, t.go(0.5f);
    CHECK(t.w.moves == 1 && t.p.hint() == pilot::Hint::THROTTLE_DOWN, "closed: not before the throttle was down");
    t.takeOff(0.6f), t.go(0.5f);
    CHECK(t.w.moves > 1, "then it flies");
    t.w.camShown = false, t.w.plain = false, t.go(1);
    CHECK(t.w.shown, "the game's results: the drone is drawn again");
    Run u;
    u.w.looseOnly = true, u.takeOff(0.6f), u.go(3);
    CHECK(u.w.cam && u.w.loose && !u.w.shown, "a camera that can't be fixed is moved along instead");
    Run n;
    n.w.camBroken = true, n.takeOff(0.6f), n.go(4);
    CHECK(!n.w.cam && n.w.shown && n.w.camOffs == 1, "one that never shows is given up once, the drone drawn");
}

static void menuTest() {
    using namespace menu;
    settings::Config c;
    const settings::Config usual;
    Menu m;
    Input in;
    in.time = 1 / 60.f, in.radio = true;
    in.channels[2] = -1;
    const auto press = [&](Move p) { in.press = p, m.frame(in, c), in.press = NOTHING, m.frame(in, c); };
    const auto run = [&](float s) { for (float t = 0; t < s; t += in.time) m.frame(in, c); };
    press(RIGHT);
    CHECK(settings::preset(c) == 0, "closed: nothing");
    m.open();
    CHECK(m.page() == Menu::kHome && m.row() == 0, "it opens on the first page");
    press(UP), press(OK);
    CHECK(m.page() == 4, "up from the top: the last row, Controls");
    press(DOWN), press(BACK);
    CHECK(m.isOpen() && m.page() == Menu::kHome && m.row() == 4, "Circle: back, on the row that led there");
    press(DOWN), press(RIGHT);
    CHECK(m.page() == 0 && m.row() == 0 && settings::preset(c) == 0, "right opens a page too, and changes nothing in it");
    press(PAGE_ON), press(PAGE_BACK), CHECK(m.page() == 0, "R1 and L1 turn the page");
    press(RIGHT);
    CHECK(settings::preset(c) == 1, "the next preset");
    press(LEFT), press(DOWN), press(RIGHT);
    CHECK(c.fly.quad.roll.center == 80 && settings::preset(c) == -1, "one step makes them your own");
    in.held = RIGHT, run(2), in.held = NOTHING, m.frame(in, c);
    CHECK(c.fly.quad.roll.center > 200 && c.fly.quad.roll.center <= 500, "held, it runs on");
    press(RESET);
    CHECK(c.fly.quad.roll.center == 70, "Square: the default");
    press(DOWN), press(DOWN);
    for (int i = 0; i < 30; i++) press(RIGHT);
    CHECK(near(c.fly.quad.roll.expo, 1, 1e-4f), "expo ends at 1");
    for (int i = 0; i < 10; i++) press(LEFT);
    CHECK(settings::number(c.fly.quad.roll.expo) == "0.5", "in whole steps");
    // every row of every page takes every button, and stays within its limits
    struct None {
        int empty = 0, outside = 0, small = 0;
        void in(float x, float y) { outside += !(x >= 48 / 1280.f - 1e-4f && x <= 408 / 1280.f + 1e-4f && y >= 40 / 720.f - 1e-4f && y <= 700 / 720.f + 1e-4f); }
        void box(float x, float y, float w, float h, uint32_t, float, float) { in(x, y), in(x + w, y + h), small += !(w > 0 && h > 0); }
        void shape(const float* xy, int n, uint32_t) { for (int i = 0; i < n; i++) in(xy[2 * i], xy[2 * i + 1]); }
        void text(const char* t, float x, float y, float, uint32_t, int, panel::Font) { empty += !t || !*t, in(x, y); }
        bool image(const char*, float x, float y, float w, float h) { return in(x, y), in(x + w, y + h), true; }
        bool has(panel::Font) const { return true; }
        float shape_of_window() const { return 16 / 9.f; }
    } none;
    settings::Config d;
    for (bool sim : {false, true}) for (int page = 0; page < 5; page++) for (int row = 0; row < 13; row++) for (Move k : {LEFT, RIGHT, RESET, OK}) {
        d.fly.quad.simulated = sim;
        Menu o;
        o.open(), o.go(page, 0);
        for (int i = 0; i < row; i++) in.press = DOWN, o.frame(in, d);
        for (int i = 0; i < 200; i++) in.press = k, o.frame(in, d), o.draw(none, d, in);
        in.press = NOTHING;
    }
    CHECK(!none.empty, "every text is there");
    CHECK(!none.outside && !none.small, "all of it inside the panel");
    CHECK(panel::scroll(0, 12, 13) == 5 && panel::scroll(5, 5, 13) == 5 && panel::scroll(5, 4, 13) == 4 && panel::scroll(3, 0, 5) == 0, "the cursor's row is always shown");
    // the Controls page shows the sticks as they fly and the channels as they come, with and without a radio
    for (bool there : {true, false}) {
        struct Boxes : None { int hot = 0; float x = 0, y = 0; std::string said; void box(float x, float y, float w, float h, uint32_t c, float r, float l) { None::box(x, y, w, h, c, r, l); if (c == panel::in::HOT && std::fabs(h * 720 - 18) < 0.1f) hot++, this->x = x * 1280 + 9, this->y = y * 720 + 9; } void text(const char* t, float, float, float, uint32_t, int, panel::Font) { said += t, said += '|'; } } to;
        settings::Config e;
        Menu o;
        menu::Input at;
        at.radio = there, at.missing = "It looks set to USB Storage", at.channels[0] = 1, at.channels[1] = -1;
        o.open(), o.go(4, 0), o.draw(to, e, at);
        CHECK(to.hot == (there ? 2 : 0) && !to.outside && !to.small, "two sticks with a radio");
        if (there) CHECK(near(to.x, 48 + 360 - 18 - 11, 0.2f) && near(to.y, 40 + 84 + 14 + 89, 0.2f), "the right one: roll right, pitch back");
        CHECK((to.said.find("USB Storage") != std::string::npos) == !there, "and says what is wrong without one");
        o.go(0, 0), to.hot = 0, o.draw(to, e, at), CHECK(!to.hot, "on that page only");
    }
    // every foot line fits as it is, and so does what is beside it
    for (bool sim : {false, true}) for (int page = 0; page < 5; page++) for (int row = 0; row < 13; row++) {
        d.fly.quad.simulated = sim;
        Menu o;
        struct Texts : None { std::vector<std::string> all; void text(const char* t, float, float, float size, uint32_t, int, panel::Font f) { if (f == panel::SMALL && size < 14.99f / 720) all.push_back(t); } } texts;
        o.open(), o.go(page, 0);
        for (int i = 0; i < row; i++) in.press = DOWN, o.frame(in, d);
        in.press = NOTHING, o.draw(texts, d, in);
        CHECK(texts.all.empty(), texts.all.empty() ? "" : texts.all[0].c_str());
    }
    CHECK(d.fly.quad.topSpeed >= 30 / 3.61f && d.fly.quad.weight >= 40 && d.fly.quad.thrust <= 8000 && d.fly.lens <= 130, "within limits");
    // top speed goes by 5 km/h; the drone's row brings the KayouMini back
    c.fly.quad.simulated = true, m.go(1, 3), c.fly.quad.topSpeed = 140 / 3.6f, press(RIGHT);
    CHECK(std::lround(c.fly.quad.topSpeed * 3.6f) == 145, "145 km/h");
    CHECK(!settings::kayouMini(c), "no KayouMini any more");
    m.go(2, 1), press(RIGHT), CHECK(c.fly.quad.tuneRoll.p == 76, "roll P 76");
    m.go(1, 0), press(OK), CHECK(settings::kayouMini(c), "Cross: all of it again");
    m.go(1, 5), press(RIGHT), CHECK(!c.fly.quad.simulated, "the simulation off again");
    m.go(1, 0), CHECK(settings::model(c) == 0, "the original drone");
    press(RIGHT), CHECK(settings::model(c) == 1 && near(c.fly.quad.power, 7.8f, 0.01f), "one on: the KayouMini");
    press(DOWN), press(RIGHT), CHECK(settings::model(c) == -1 && c.fly.quad.power == 8, "changed: your own");
    press(UP), press(RESET), CHECK(settings::model(c) == 0, "Square: the original");
    press(LEFT), CHECK(settings::model(c) == settings::kModelCount - 1, "and round to the last"), press(RIGHT);
    // a stick: pitch by moving CH4 down; yaw gets CH2
    m.go(4, 1), press(OK), run(0.3f);
    CHECK(m.binding(), "waits for the stick");
    in.channels[3] = -0.9f, run(0.1f), in.channels[3] = 0;
    CHECK(!m.binding() && c.at[1] == 3 && c.back[1] && c.at[3] == 1, "pitch on CH4 reversed, yaw on CH2");
    CHECK(settings::channelsText(c.at) == "ARTE", "in the ini's letters");
    int at[4] = {0, 1, 2, 3};
    CHECK(settings::channelsFrom("ARTE", at) && at[1] == 3 && settings::channelsFrom("1 2 5 4", at) && at[2] == 4 && settings::channelsText(at) == "1 2 5 4" &&
          !settings::channelsFrom("AETT", at) && !settings::channelsFrom("1 1 2 3", at) && !settings::channelsFrom("1 2 3 9", at), "read back");
    press(OK), run(7);
    CHECK(!m.binding() && c.at[1] == 3, "no stick moved: as it was");
    // the arm switch, by its low end
    m.go(4, 4), in.channels[5] = 1, press(OK), run(0.3f), in.channels[5] = -1, run(0.1f);
    CHECK(c.arm == -6, "CH6 low");
    // the pad: one button isn't enough
    m.go(4, 5), press(OK), run(0.3f), in.pad = 0x100, run(0.1f), in.pad = 0, run(0.1f);
    CHECK(m.binding() && c.padMenu == usual.padMenu, "one alone isn't taken");
    in.pad = 0x100, run(0.05f), in.pad = 0x102, run(0.05f), in.pad = 2, run(0.02f), in.pad = 0, run(0.1f);
    CHECK(!m.binding() && c.padMenu == 0x102 && settings::padText(c.padMenu) == "L1 + Down", "L1 and down");
    uint32_t mask = 0;
    CHECK(settings::padFrom("l1 + down", mask) && mask == 0x102 && settings::padFrom("none", mask) && !mask && !settings::padFrom("R1", mask) &&
          !settings::padFrom("R1 + Banana", mask) && !settings::padFrom("", mask), "read back");
    // keys: the two swap rather than share one
    m.go(4, 8), press(OK), run(0.3f), in.key = 0x78, m.frame(in, c), in.key = 0;
    CHECK(c.key == 0x78 && c.menuKey == 0x76, "F9 for the radio: the menu gets F7");
    press(BACK), press(BACK);
    CHECK(!m.isOpen(), "Circle twice: back, and closed");
}

int main() {
    flight(), race(), view(), menuTest();
    quad::Drone d;
    d.reset({}, 0);
    quad::Setup c;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 100000; i++) d.step({0.1f, 0.1f, 0.1f, 0.4f}, c, 1 / 60.f);
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 1e5;
    printf("flight sums: %.2f us a frame at 60 fps (%.0f)\n%d checks, %d failed\n", us, d.at.x, g_all, g_bad);
    return g_bad != 0;
}
