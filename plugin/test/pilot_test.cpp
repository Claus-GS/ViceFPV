// The flight and the race's rules in a stand-in game: no GTA, no Windows. scripts/build.sh runs it.
#include "../pilot.h"

#include <chrono>
#include <cstdio>
#include <string>

using quad::Vec;
static int g_bad, g_all;
#define CHECK(c, what) (g_all++, (c) ? void() : (g_bad++, void(printf("FAILED line %d: %s\n", __LINE__, what))))

struct World {
    Vec at{100, 200, 30}, v, rot{0, 0, 1.f}, camAt, camRot;
    bool frozen = false, plain = true, cam = false, camShown = true, camBroken = false;
    float wallY = 1e9f, hover = 0;  // HOVER: how much of the given speed the game takes off a frame
    int moves = 0, points = 0, camOffs = 0, backs = 0;
    std::string said;
    Vec position() { return at; }
    Vec rotation() { return rot; }
    float speed() { return quad::length(v); }
    void point(Vec a) { rot = a, points++; }
    void move(Vec to) { v = to, moves++; }
    bool plainView() { return plain && !cam; }
    Vec shownFrom() { return cam && camShown && !camBroken ? camAt : Vec{0, 0, 500}; }
    bool cameraOn(float) { return cam = true; }
    void cameraAt(Vec a, Vec r) { camAt = a, camRot = r; }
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
    pilot::Radio r{true, true, {}};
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
    CHECK(fly({}, 1).speed.z < -7, "no throttle falls");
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
    // the top speed set is the one it has
    d.reset({}, 0);
    d.q = quad::turn({-std::acos(1 / c.power), 0, 0});
    for (int i = 0; i < 3000; i++) d.step({0, 0, 0, 1}, c, 0.01f), d.speed.z = 0;
    CHECK(near(quad::length(d.speed), c.topSpeed, 1.5f), "top speed");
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
        CHECK(!t.w.moves, "disarmed in the air: the game holds it");
    }
}

int main() {
    flight(), race();
    quad::Drone d;
    d.reset({}, 0);
    quad::Setup c;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 100000; i++) d.step({0.1f, 0.1f, 0.1f, 0.4f}, c, 1 / 60.f);
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 1e5;
    printf("flight sums: %.2f us a frame at 60 fps (%.0f)\n%d checks, %d failed\n", us, d.at.x, g_all, g_bad);
    return g_bad != 0;
}
