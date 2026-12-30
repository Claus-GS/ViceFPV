// The flight and the race's rules in a stand-in game: no GTA, no Windows. scripts/build.sh runs it.
#include "../between.h"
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
    float snap = 0;  // times the game's push on a drone that is upside down, as recorded
    bool leans = false;  // that push as it goes with the lean, not as it went by in time
    float over = 0, floorZ = -1e9f;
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
    // Where the game took it, on top of its speed: the flight of 2026-12-28, 36.5 to 39.4 s, metres a second.
    static Vec push(float t) {
        static constexpr float kAt[] = {0, 0.08f, 0.19f, 0.27f, 0.36f, 0.44f, 0.52f, 0.69f, 1.03f, 1.21f, 1.3f, 1.38f, 1.55f, 1.72f, 1.97f, 2.32f, 2.58f, 2.75f, 2.91f};
        static constexpr Vec kPush[] = {{0.2f, -0.6f, 2.4f}, {0.3f, -1.1f, 4.1f}, {-0.1f, -0.2f, 10}, {-3.6f, 3.9f, 17.7f}, {-10.2f, 7.2f, 23.3f},
                                        {-15.1f, 9, 29.4f}, {-16, 9.9f, 31.9f}, {-14.3f, 10.9f, 32.5f}, {-11.6f, 12, 33.7f}, {-0.1f, 15.1f, 34.6f},
                                        {27.2f, 6.7f, 13.1f}, {19.1f, -0.1f, 1.5f}, {15.3f, -1.8f, 1.1f}, {6, -1.4f, 2.2f}, {4.5f, -1.5f, 3.4f},
                                        {3.6f, -1.6f, 4.9f}, {2.2f, -1.3f, 7.6f}, {0.4f, -1, 2.3f}, {0, -0.5f, 2.1f}};
        constexpr int kLast = int(std::size(kAt)) - 1;
        int i = 0;
        while (i < kLast && kAt[i + 1] < t) i++;
        if (i == kLast) return kPush[kLast];
        return kPush[i] + (kPush[i + 1] - kPush[i]) * ((t - kAt[i]) / (kAt[i + 1] - kAt[i]));
    }
    // The same by the lean, as fitted to the flight of 04:19 UTC that day: side and height of the push by degrees from upside down.
    static Vec pushFor(Vec angles) {
        static constexpr float kFrom[] = {0, 4.5f, 7.5f, 10.5f, 14, 18, 25, 37, 52, 90}, kSide[] = {30, 17.5f, 11.8f, 8.2f, 6.1f, 4.4f, 3.1f, 1.3f, 0.4f, 0},
                               kHigh[] = {43, 38, 27.6f, 20.2f, 14.5f, 8.7f, 5.5f, 5.4f, 3.3f, 0};
        const quad::Quat q = quad::heading(angles.z) * quad::turn({angles.x, 0, 0}) * quad::turn({0, angles.y, 0});
        const float x = -quad::forward(q).z, y = quad::right(q).z, much = std::max(std::hypot(x, y), 1e-5f);
        const float from = std::min(std::acos(std::clamp(-quad::up(q).z, -1.f, 1.f)) / quad::kRad, 89.f);
        int i = 0;
        while (kFrom[i + 1] < from) i++;
        const float k = (from - kFrom[i]) / (kFrom[i + 1] - kFrom[i]);
        const float side = kSide[i] + (kSide[i + 1] - kSide[i]) * k, high = kHigh[i] + (kHigh[i + 1] - kHigh[i]) * k;
        return (quad::right(q) * (y * side) - quad::forward(q) * (x * side) - quad::up(q) * (x * high)) * (1 / much);
    }
    void physics(float dt) {
        if (frozen) { v = {}; return; }
        v = v * (1 - hover);
        at = at + v * dt;
        if (snap > 0 && std::cos(rot.x) * std::cos(rot.y) < 0) at = at + (leans ? pushFor(rot) : push(over += dt)) * (snap * dt);
        else over = 0;
        if (at.z < floorZ) at.z = floorZ, v.z = std::max(v.z, 0.f);
        if (at.y > wallY) at.y = wallY, v.y = 0;
    }
};

struct Run {
    World w;
    pilot::Pilot<World> p{w};
    pilot::Settings c;
    pilot::Radio r{true, false, {}};
    bool wanted = true;
    Run() { p.sit(); }
    void go(float s, float dt = 1 / 90.f) {
        for (float t = 0; t < s; t += dt) p.frame(r, c, wanted, dt), w.physics(dt);
    }
    // The same with every so many frames missed: the game goes on alone, and brakes the drone, as it was recorded to.
    // SPREAD: their time is spread over all frames, as where the view isn't turned in between, and only the count tells.
    void goMissing(float s, int every, bool spread = false, float dt = 1 / 60.f) {
        int i = 0;
        const float each = dt * (1 + 1.f / float(every));
        for (float t = 0; t < s; t += dt, i++) {
            const bool missed = i % every == every - 1;
            if (missed) w.v = w.v * 0.45f, w.physics(dt), t += dt;
            p.frame(r, c, wanted, spread ? each : missed ? 2 * dt : dt, spread && missed), w.physics(dt);
        }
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
    }
    // the top speed set is the one it has
    d.reset({}, 0);
    d.q = quad::turn({-std::acos(1 / c.power), 0, 0});
    for (int i = 0; i < 3000; i++) d.step({0, 0, 0, 1}, c, 0.01f), d.speed.z = 0;
    CHECK(near(quad::length(d.speed), c.quick, 1.5f), "top speed");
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

// The view on every drawn frame, with ticks missing, held against the flight with none missing. LATE: the game's camera shows
// each tick's word a frame later. FILL: between.h on; else the picture as it was up to 0.11.0.
struct Smooth { float worst = 0, jerk = 0; int turned = 0, others = 0; };
static Smooth drawn(int every, bool fill, bool late, bool moveSticks) {
    constexpr float kFrame = 1 / 60.f;
    const quad::Setup c;
    quad::Drone all, ours;
    all.reset({}, 0.3f), ours.reset({}, 0.3f);
    between::Rule rule;
    between::Word w;
    between::Axes game{}, gameWas{};
    Smooth s;
    Vec was, stepWas;
    for (int i = 0; i < 900; i++) {
        const float t = float(i) * kFrame;
        quad::Sticks k{0.6f, -0.3f, 0.2f, 0.5f};
        if (moveSticks) k = {0.8f * std::sin(t * 3), 0.6f * std::cos(t * 4), 0.4f * std::sin(t * 2), 0.5f};
        all.step(k, c, kFrame);
        gameWas = game;
        if (every == 0 || i % every != every - 1) {  // a tick
            const float missed = rule.since();
            ours.step(k, c, kFrame + (fill ? missed : every && i % every == 0 && i ? kFrame : 0));
            w.on = true, w.count++, w.drone = ours, w.sticks = k, w.quad = c, w.tilt = 25;
            game = between::axes(between::view(w, 0));
        }
        between::Axes a = late && i ? gameWas : game;
        if (fill) {
            const auto did = rule.frame(w, a, kFrame);
            s.turned += did == between::Did::TURNED, s.others += did == between::Did::NOT_OURS;
        }
        const between::Axes right = between::axes(all.q * quad::turn({25 * quad::kRad, 0, 0}));
        if (i > 30) s.worst = std::max(s.worst, quad::length(a.forward - right.forward));
        const Vec step = a.forward - was;
        if (i > 30) s.jerk = std::max(s.jerk, quad::length(step - stepWas));
        was = a.forward, stepWas = step;
    }
    return s;
}
static void inBetween() {
    const Smooth clean = drawn(0, true, false, true), none = drawn(0, false, false, true);
    CHECK(clean.turned == 0 && clean.others == 0 && clean.worst == 0 && none.worst == 0, "nothing missing: not one frame is touched");
    for (const int every : {2, 3, 4, 11}) {
        const Smooth before = drawn(every, false, false, true), now = drawn(every, true, false, true), steady = drawn(every, true, false, false);
        printf("  a tick missing every %2d frames: a step of the view is off by up to %.4f, was %.4f; with all there %.4f\n", every, now.jerk, before.jerk, none.jerk);
        CHECK(now.turned == 900 / every && now.others == 0, "every missing frame is turned");
        CHECK(now.jerk < before.jerk * 0.35f && now.jerk < none.jerk + 0.012f, "and moves on as if it were there");
        CHECK(steady.worst < 2e-3f, "sticks held: the very same view");
        const Smooth late = drawn(every, true, true, true);
        CHECK(late.others == 0 && late.jerk < before.jerk * 0.35f, "the same where the game shows a tick's word a frame late");
    }
    between::Rule rule;
    between::Word w;
    between::Axes a = between::axes(quad::heading(2)), b = a;
    CHECK(rule.frame(w, a, 0.02f) == between::Did::NOTHING, "nothing to turn");
    w.on = true, w.count = 1, w.sticks.roll = 1, w.drone.reset({}, 0);
    CHECK(rule.frame(w, a, 0.02f) == between::Did::NOT_OURS && rule.frame(w, a, 0.02f) == between::Did::NOT_OURS &&
          quad::length(a.forward - b.forward) == 0, "another camera's picture stays as it is");
    const between::Axes start = between::axes(between::view(w, 0));
    between::Axes one = start, two = start;
    for (int i = 0; i < 40; i++) one = start, rule.frame(w, one, 0.02f);
    rule.frame(w, two, 0.02f);
    CHECK(quad::length(one.up - two.up) == 0, "the scripts held for long: the view stops after a tenth of a second");
}

// The right way up, with frames missed.
static void missing() {
    for (const bool spread : {false, true}) for (const int every : {4, 11, 37}) {
        Run t[2];
        for (Run& u : t) u.takeOff(0.6f), u.r.sticks.pitch = 0.3f, u.go(0.2f, 1 / 60.f), u.r.sticks.pitch = 0;
        t[0].goMissing(3, 1 << 20), t[1].goMissing(3, every, spread);
        const float speed = quad::length(t[1].p.drone().speed) / quad::length(t[0].p.drone().speed);
        printf("  a frame missed every %2d%s: %.0f %% of the speed, taken to hit something %d times\n", every, spread ? ", its time spread" : "", speed * 100, t[1].p.hits());
        CHECK(!t[1].p.hits() && near(speed, 1, 0.03f), "a missed frame doesn't take the drone's speed");
    }
    for (const bool spread : {false, true}) {
        Run t;  // a wall, with frames missed
        t.w.rot.z = 0, t.w.wallY = 215;
        t.takeOff(0.5f), t.r.sticks.pitch = 0.6f, t.go(0.25f), t.r.sticks.pitch = 0, t.goMissing(3, 5, spread);
        CHECK(near(t.w.at.y, 215, 0.01f) && t.p.hits() > 0 && std::fabs(t.p.drone().speed.y) < 4, "a wall is still a wall");
        Run o;  // upside down
        o.w.at.z = 300, o.w.snap = 1, o.takeOff(0.6f), o.go(1.5f, 1 / 60.f), o.r.sticks.roll = 1;
        for (int i = 0; i < 30 && quad::up(o.p.drone().q).z > -0.97f; i++) o.go(0.5f / 60, 1 / 60.f);
        o.r.sticks.roll = 0, o.r.sticks.throttle = 0.2f, o.goMissing(3, 11, spread);
        CHECK(!o.p.hits() && o.w.v.z < -5, "nor upside down");
    }
    Run u;  // half the frame rate from here on: every frame counts again soon
    u.w.rot.z = 0, u.w.wallY = 215;
    u.takeOff(0.5f), u.r.sticks.pitch = 0.6f, u.go(0.25f), u.r.sticks.pitch = 0, u.go(3, 1 / 30.f);
    CHECK(near(u.w.at.y, 215, 0.01f) && u.p.hits() > 0 && std::fabs(u.p.drone().speed.y) < 4, "and at half the frame rate too");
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
        t.wanted = true, t.takeOff(0.6f), t.go(0.5f);
        CHECK(t.w.moves > 0, "and on again");
    }
}

// Upside down, with the push the game was recorded to give it there.
static void upsideDown() {
    for (const float throttle : {0.f, 0.1f, 0.3f, 1.f}) for (const float dt : {1 / 60.f, 1 / 90.f}) {
        Run t[2];
        float apart = 0, climb = -1e9f;
        for (Run& u : t) u.w.at.z = 300, u.w.snap = &u == &t[1], u.takeOff(0.6f), u.go(1.5f, dt), u.r.sticks.roll = 1;
        for (int i = 0; i < 30 && quad::up(t[0].p.drone().q).z > -0.97f; i++) for (Run& u : t) u.go(dt * 0.5f, dt);
        for (Run& u : t) u.r.sticks.roll = 0, u.r.sticks.throttle = throttle;
        for (float s = 0; s < 3; s += dt) {
            const float z = t[1].w.at.z;
            for (Run& u : t) u.go(dt * 0.5f, dt);
            apart = std::max(apart, quad::length(t[1].w.at - t[0].w.at));
            if (s > 1.7f) climb = std::max(climb, (t[1].w.at.z - z) / dt);
        }
        printf("  upside down, throttle %.1f, %2.0f fps: up to %.2f m off its way, taken to hit something %d times\n", throttle, 1 / dt, apart, t[1].p.hits());
        CHECK(quad::up(t[1].p.drone().q).z < -0.8f, "it is upside down");
        CHECK(apart < 1.5f, "the game's push doesn't move it off its way");
        CHECK(!t[1].p.hits(), "and isn't taken for a wall");
        CHECK(climb < -5, "it falls, and never goes up");
        for (Run& u : t) u.r.sticks = {1, 0, 0, 0.4f};
        for (int i = 0; i < 60 && quad::up(t[0].p.drone().q).z < 0.97f; i++) for (Run& u : t) u.go(dt * 0.5f, dt);
        for (Run& u : t) u.r.sticks.roll = 0, u.go(1, dt);
        CHECK(quad::length(t[1].w.at - t[0].w.at) < 2.5f && quad::length(t[1].w.v - t[0].w.v) < 1, "and upright again it flies on as if nothing had been");
    }
    // Rocked through exactly upside down, past it on one side by a degree or two: the push swings right round.
    for (const float past : {0.004f, 0.02f, 0.06f}) {
        Run t[2];
        constexpr float dt = 1 / 60.f;
        for (Run& u : t) u.w.at.z = 300, u.w.leans = true, u.w.snap = &u == &t[1], u.takeOff(0.6f), u.go(1.5f, dt), u.r.sticks.roll = 1;
        for (int i = 0; i < 30 && quad::up(t[0].p.drone().q).z > -0.9f; i++) for (Run& u : t) u.go(dt * 0.5f, dt);
        float shake = 0, apart = 0;
        Vec off;
        for (int i = 0; i < 180; i++) {
            const quad::Quat q = t[0].p.drone().q;
            const float s = float(i) * dt, want = 0.35f * std::cos(s * 5);  // the lean to each side, and PAST fore and aft
            const auto stick = [](float rate) { return std::clamp(rate / (70 * quad::kRad), -0.6f, 0.6f); };
            for (Run& u : t) u.r.sticks = {stick((want - quad::right(q).z) * 14), stick((past - quad::forward(q).z) * 14), 0, 0.1f};
            for (Run& u : t) u.go(dt * 0.5f, dt);
            const Vec now = t[1].w.at - t[0].w.at;
            if (i > 40) shake = std::max(shake, quad::length(now - off));
            off = now, apart = std::max(apart, quad::length(now));
        }
        printf("  rocked %.1f degrees past upside down: shakes by up to %.2f m a frame, %.2f m off its way\n", past / quad::kRad, shake, apart);
        CHECK(quad::up(t[0].p.drone().q).z < -0.85f, "it is still upside down");
        CHECK(!t[1].p.hits() && shake < 0.15f && apart < 0.8f, "the push is taken off as it swings");
    }
    Run t;  // onto the ground, upside down
    t.w.floorZ = 25, t.w.snap = 0.1f, t.takeOff(0.6f), t.go(0.5f), t.r.sticks.roll = 1;
    for (int i = 0; i < 60 && quad::up(t.p.drone().q).z > -0.97f; i++) t.go(0.005f, 1 / 90.f);
    t.r.sticks = {0, 0, 0, 0.3f}, t.go(4);
    CHECK(near(t.w.at.z, 25, 0.1f), "it stays on the ground");
    CHECK(quad::length(t.p.extra()) < 6, "and saves nothing up there");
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
    CHECK(!m.isOpen(), "closed: nothing");
    m.open();
    CHECK(m.page() == Menu::kHome && m.row() == 0, "it opens on the first page");
    press(UP), press(OK);
    CHECK(m.page() == 1, "up from the top: the last row, Controls");
    press(DOWN), press(BACK);
    CHECK(m.isOpen() && m.page() == Menu::kHome && m.row() == 1, "Circle: back, on the row that led there");
    press(DOWN), press(RIGHT);
    CHECK(m.page() == 0 && m.row() == 0 && c.fly.camera, "right opens a page too, and changes nothing in it");
    press(PAGE_ON), press(PAGE_BACK), CHECK(m.page() == 0, "R1 and L1 turn the page");
    press(DOWN), press(RIGHT);
    CHECK(c.fly.tilt == 30, "a step more tilt");
    in.held = RIGHT, run(2), in.held = NOTHING, m.frame(in, c);
    CHECK(c.fly.tilt == 80, "held, it runs on, to its limit");
    press(RESET);
    CHECK(c.fly.tilt == 25, "Square: the default");
    press(UP);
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
    for (int page = 0; page < 2; page++) for (int row = 0; row < 13; row++) for (Move k : {LEFT, RIGHT, RESET, OK}) {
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
        o.open(), o.go(1, 0), o.draw(to, e, at);
        CHECK(to.hot == (there ? 2 : 0) && !to.outside && !to.small, "two sticks with a radio");
        if (there) CHECK(near(to.x, 48 + 360 - 18 - 11, 0.2f) && near(to.y, 40 + 84 + 14 + 89, 0.2f), "the right one: roll right, pitch back");
        CHECK((to.said.find("USB Storage") != std::string::npos) == !there, "and says what is wrong without one");
        o.go(0, 0), to.hot = 0, o.draw(to, e, at), CHECK(!to.hot, "on that page only");
    }
    // every foot line fits as it is, and so does what is beside it
    for (int page = 0; page < 2; page++) for (int row = 0; row < 13; row++) {
        Menu o;
        struct Texts : None { std::vector<std::string> all; void text(const char* t, float, float, float size, uint32_t, int, panel::Font f) { if (f == panel::SMALL && size < 14.99f / 720) all.push_back(t); } } texts;
        o.open(), o.go(page, 0);
        for (int i = 0; i < row; i++) in.press = DOWN, o.frame(in, d);
        in.press = NOTHING, o.draw(texts, d, in);
        CHECK(texts.all.empty(), texts.all.empty() ? "" : texts.all[0].c_str());
    }
    CHECK(d.fly.lens >= 40 && d.fly.lens <= 130 && d.fly.tilt >= -30 && d.fly.tilt <= 80, "within limits");
    CHECK(quad::Setup{}.power == d.fly.quad.power && d.fly.quad.roll.max == 670 && d.fly.quad.yaw.center == 70, "no row reaches the flight");
    // a stick: pitch by moving CH4 down; yaw gets CH2
    m.go(1, 1), press(OK), run(0.3f);
    CHECK(m.binding(), "waits for the stick");
    in.channels[3] = -0.9f, run(0.1f), in.channels[3] = 0;
    CHECK(!m.binding() && c.at[1] == 3 && c.back[1] && c.at[3] == 1, "pitch on CH4 reversed, yaw on CH2");
    CHECK(settings::channelsText(c.at) == "ARTE", "in the ini's letters");
    int at[4] = {0, 1, 2, 3};
    CHECK(settings::channelsFrom("ARTE", at) && at[1] == 3 && settings::channelsFrom("1 2 5 4", at) && at[2] == 4 && settings::channelsText(at) == "1 2 5 4" &&
          !settings::channelsFrom("AETT", at) && !settings::channelsFrom("1 1 2 3", at) && !settings::channelsFrom("1 2 3 9", at), "read back");
    press(OK), run(7);
    CHECK(!m.binding() && c.at[1] == 3, "no stick moved: as it was");
    // the pad: one button isn't enough
    m.go(1, 7), press(OK), run(0.3f), in.pad = 0x100, run(0.1f), in.pad = 0, run(0.1f);
    CHECK(m.binding() && c.padMenu == usual.padMenu, "one alone isn't taken");
    in.pad = 0x100, run(0.05f), in.pad = 0x102, run(0.05f), in.pad = 2, run(0.02f), in.pad = 0, run(0.1f);
    CHECK(!m.binding() && c.padMenu == 0x102 && settings::padText(c.padMenu) == "L1 + Down", "L1 and down");
    uint32_t mask = 0;
    CHECK(settings::padFrom("l1 + down", mask) && mask == 0x102 && settings::padFrom("none", mask) && !mask && !settings::padFrom("R1", mask) &&
          !settings::padFrom("R1 + Banana", mask) && !settings::padFrom("", mask), "read back");
    // keys: the two swap rather than share one
    m.go(1, 10), press(OK), run(0.3f), in.key = 0x78, m.frame(in, c), in.key = 0;
    CHECK(c.key == 0x78 && c.menuKey == 0x76, "F9 for the radio: the menu gets F7");
    press(BACK), press(BACK);
    CHECK(!m.isOpen(), "Circle twice: back, and closed");
    // the radio's Circle and Square: a stick doesn't count, a button or either end of a switch does
    for (int i = 4; i < settings::kInputs; i++) in.channels[i] = -1;
    m.open(), m.go(1, 4), press(OK), run(0.3f), in.channels[0] = 1, run(0.1f), in.channels[0] = 0;
    CHECK(m.binding() && c.circle.at < 0, "a stick isn't taken");
    in.channels[9] = 1, run(0.05f), in.channels[9] = -1;
    CHECK(!m.binding() && settings::switchText(c.circle) == "CH10", "a button is");
    in.channels[5] = 1, m.go(1, 5), press(OK), run(0.3f), in.channels[5] = -1, run(0.05f);
    CHECK(settings::switchText(c.square) == "CH6 low", "a switch flipped the other way");
    press(OK), run(0.3f), in.channels[9] = 1, run(0.05f), in.channels[9] = -1;
    CHECK(c.square.at == 9 && c.circle.at == 5 && c.circle.low, "the two swap rather than share one");
    CHECK(c.circle.on(in.channels) && !c.square.on(in.channels), "on and off");
    press(RESET), CHECK(c.square.at == -1 && !c.square.on(in.channels), "Square: none");
    in.channels[7] = -1, m.go(1, 6), press(OK), run(0.3f), in.channels[7] = 1, run(0.05f);
    CHECK(settings::switchText(c.suicideOn) == "CH8" && c.suicideOn.on(in.channels) && !c.suicide, "a switch for the suicide drone");
    in.channels[7] = -1, m.go(1, 5), press(OK), run(0.3f), in.channels[7] = 1, run(0.05f), in.channels[7] = -1;
    CHECK(c.square.at == 7 && c.suicideOn.at == -1 && c.circle.at == 5, "which no other button shares");
    settings::Switch s;
    CHECK(settings::switchFrom("ch12", s) && s.at == 11 && !s.low && settings::switchFrom("CH6 low", s) && s.at == 5 && s.low &&
          settings::switchFrom("none", s) && s.at == -1 && !settings::switchFrom("CH33", s) && !settings::switchFrom("CH0", s) &&
          !settings::switchFrom("SA", s) && !settings::switchFrom("CH6 high", s), "read back");
    // the first page's Launch row, out of a race only
    in.launch = 1, m.open(), press(RIGHT);
    CHECK(m.isOpen() && m.row() == 0 && !m.launched(), "right doesn't launch");
    press(DOWN), press(OK), CHECK(c.suicide && m.isOpen() && m.row() == 1, "Suicide drone: on");
    press(RIGHT), CHECK(!c.suicide, "and off"), press(OK), press(RESET), CHECK(!c.suicide, "Square: off, the default");
    press(DOWN), press(OK);
    CHECK(m.page() == 0, "Camera is below it");
    press(BACK), CHECK(m.row() == 2, "and Circle leads back there");
    press(UP), press(UP), press(OK);
    CHECK(!m.isOpen() && m.launched() && !m.launched(), "Cross launches, once");
    for (int i : {1, 2}) in.launch = i, m.open(), m.frame(in, c), m.draw(none, c, in);
    CHECK(!none.empty && !none.outside && !none.small, "it fits");
}

int main() {
    flight(), inBetween(), race(), missing(), upsideDown(), view(), menuTest();
    quad::Drone d;
    d.reset({}, 0);
    quad::Setup c;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 100000; i++) d.step({0.1f, 0.1f, 0.1f, 0.4f}, c, 1 / 60.f);
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 1e5;
    printf("flight sums: %.2f us a frame at 60 fps (%.0f)\n%d checks, %d failed\n", us, d.at.x, g_all, g_bad);
    return g_bad != 0;
}
