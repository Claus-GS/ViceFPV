// Who flies the race's drone, and when. The race stays the game's: its gates, clock, crashes and results. This only
// gives the drone its speed and the way it points, and puts a camera on its nose. GAME is the game as ViceDrone.cpp
// reaches it, or the stand-in of plugin/test/pilot_test.cpp.
#pragma once
#include <cstdint>

#include "quad.h"

namespace pilot {

using quad::Vec;

struct Settings {
    quad::Setup quad;
    float tilt = 25;     // the camera, degrees up
    float lens = 90;     // its field of view, degrees
    bool camera = true;  // false: the game's own view
};

struct Radio {
    bool there = false;
    bool armed = true;  // the arm switch, when one is set
    quad::Sticks sticks;
};

enum class Hint { NONE, NO_RADIO, THROTTLE_DOWN, ARM, READY };

template <class Game>
class Pilot {
public:
    explicit Pilot(Game& game) : g(game) {}

    bool flying() const { return on_; }
    Hint hint() const { return hint_; }

    // The player has just sat down in the race's drone.
    void sit() {
        on_ = yielded_ = false, placedFor_ = 0, hint_ = Hint::NONE;
    }

    // One frame with the player in the drone. TIME: seconds since the last one.
    void frame(const Radio& r, const Settings& c, bool wanted, float time) {
        hint_ = Hint::NONE;
        const Vec at = g.position();
        if (!quad::finite(at) || at.z < kHidden) {  // the game keeps it far under the map until a race is set up
            stop(true);
            placedFor_ = 0, yielded_ = false;
            return;
        }
        placedFor_ += time;
        if (!wanted || !r.there) {
            stop(true);
            if (wanted && placedFor_ < 8) hint_ = Hint::NO_RADIO;
            return;
        }
        if (!on_) {
            // The race opens with a camera of its own, and ends with one. After an end only the ordinary view counts.
            const bool plain = g.plainView();
            if (!plain && (yielded_ || placedFor_ < kIntro)) return;
            start(at, plain, c);
        }
        fly(at, r, c, time);
    }

    // Lets go of everything. THERE: the drone still exists.
    void stop(bool there) {
        if (!on_) return;
        on_ = false;
        if (there && up_) g.point({0, 0, quad::angles(drone_.q).z});
        dropCamera(plain_);
    }

private:
    static constexpr float kHidden = -50, kIntro = 3, kJump = 5;

    void start(Vec at, bool plain, const Settings& c) {
        on_ = true, yielded_ = false, plain_ = plain;
        wait(at);
        cam_ = c.camera && g.cameraOn(c.lens);
        camSeen_ = false, camAge_ = camAway_ = 0;
    }

    // The game holds the drone, until the throttle has been down once and comes up.
    void wait(Vec at) {
        up_ = low_ = moved_ = false, bias_ = {}, told_ = 0;
        drone_.reset(at, g.rotation().z);
        last_ = from_ = at;
    }

    void fly(Vec at, const Radio& r, const Settings& c, float time) {
        const float step = quad::length(at - last_), longest = std::max(time, before_);
        before_ = time;
        if (step > kJump + 3 * told_ * longest) wait(at);  // set back to the start: the pilot begins again
        const float throttle = r.sticks.throttle;
        if (throttle < 0.05f) low_ = true;
        if (up_ && !r.armed) up_ = false, low_ = false;
        if (!up_) {
            hint_ = !low_ ? Hint::THROTTLE_DOWN : !r.armed ? Hint::ARM : Hint::READY;
            if (low_ && r.armed && throttle > 0.08f) wait(at), up_ = true, hint_ = Hint::NONE;
        }
        if (up_) {
            agree(at, step);
            drone_.at = at;
            drone_.step(r.sticks, c.quad, std::min(time, 0.1f));
            const Vec v = drone_.speed + bias_;
            told_ = quad::length(v);
            g.point(quad::angles(drone_.q));
            g.move(v);
        } else {
            drone_.reset(at, g.rotation().z);
            told_ = 0;
        }
        last_ = at;
        if (cam_) look(c, time);
    }

    // What became of the speed it was given in the last frame?
    void agree(Vec at, float step) {
        const float speed = g.speed(), was = told_;
        if (!moved_) {
            moved_ = quad::length(at - from_) > 0.3f;
            // Held where it is (the countdown): it sits level on its pad, whatever the sticks do.
            if (!moved_ && was > 0.2f && speed < 0.1f) return drone_.reset(at, quad::angles(drone_.q).z);
        }
        if (was < 0.5f || step < 1e-4f) {
            if (was > 1.5f && speed < 0.1f) drone_.speed = bias_ = {};  // against something
            return;
        }
        const Vec went = (at - last_) * (1 / step), real = went * speed;
        const Vec asked = drone_.speed + bias_;
        const bool slower = speed < 0.6f * was - 1, aside = speed > 2 && quad::dot(went, asked) < 0.82f * was;
        if (slower || aside) {  // it hit something, and the game has settled how it goes on
            drone_.speed = went * std::min(speed, was), bias_ = {};
            return;
        }
        // The game's own hovering takes a little off every time. That much is put on top.
        bias_ = bias_ + (drone_.speed - real) * 0.1f;
        const float most = 0.5f + 0.2f * quad::length(drone_.speed), much = quad::length(bias_);
        if (much > most) bias_ = bias_ * (most / much);
    }

    void look(const Settings& c, float time) {
        // Does the picture come from this camera? The game takes it back for its results and its cutscenes.
        camAge_ += time;
        if (camAge_ > 0.4f) {
            const bool ours = quad::length(g.shownFrom() - eye_) < 3 + told_ * 0.2f;
            camAway_ = ours ? 0 : camAway_ + time;
            camSeen_ = camSeen_ || ours;
            if (camAway_ > 0.4f && camSeen_) {
                g.cameraOff(false), cam_ = false;
                yielded_ = true;
                return stop(true);
            }
            if (camAway_ > 1) {
                g.say("the game doesn't show the drone's camera: its own view stays");
                return dropCamera(plain_);
            }
        }
        eye_ = drone_.at + quad::forward(drone_.q) * 0.18f + quad::up(drone_.q) * 0.05f;
        g.cameraAt(eye_, quad::angles(drone_.q * quad::turn({c.tilt * quad::kRad, 0, 0})));
    }
    void dropCamera(bool back) {
        if (cam_) g.cameraOff(back);
        cam_ = false;
    }

    Game& g;
    quad::Drone drone_;
    bool on_ = false, yielded_ = false, plain_ = true;
    bool up_ = false, low_ = false, moved_ = false;  // flown from here; throttle seen down; has left its place
    bool cam_ = false, camSeen_ = false;
    float placedFor_ = 0, before_ = 0, told_ = 0, camAge_ = 0, camAway_ = 0;
    Vec last_, from_, bias_, eye_;
    Hint hint_ = Hint::NONE;
};

}  // namespace pilot
