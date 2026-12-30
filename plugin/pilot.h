// Who flies the race's drone, and when. The race stays the game's: its gates, clock, crashes and results. This only
// gives the drone its speed and the way it points, and puts a camera on its nose. GAME is the game as ViceFPV.cpp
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
    bool cross = true;   // a small cross in the middle of that camera's picture
    bool hide = true;    // the drone isn't drawn while its camera shows
};

struct Radio {
    bool there = false;
    bool held = false;  // the menu is open: the drone waits
    quad::Sticks sticks;
};

enum class Hint { NONE, NO_RADIO, THROTTLE_DOWN, READY };

template <class Game>
class Pilot {
public:
    explicit Pilot(Game& game) : g(game) {}

    bool flying() const { return on_; }
    bool moving() const { return on_ && up_; }  // by the sticks, now
    const quad::Drone& drone() const { return drone_; }
    Vec extra() const { return bias_; }                // what the last frame put on top of the flight's own speed
    int hits() const { return hits_; }                 // times it was taken to have hit something
    bool showing() const { return cam_; }  // the picture is the drone's camera's
    Hint hint() const { return hint_; }

    // The player has just sat down in the race's drone.
    void sit() {
        on_ = yielded_ = false, placedFor_ = 0, hint_ = Hint::NONE;
    }

    // One frame with the player in the drone. TIME: seconds since the last one. SPREAD: the game went on for frames without
    // this just now, and TIME doesn't show it, as their time is spread over all frames.
    void frame(const Radio& r, const Settings& c, bool wanted, float time, bool spread = false) {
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
        fly(at, r, c, time, spread);
    }

    // Lets go of everything. THERE: the drone still exists.
    void stop(bool there) {
        if (!on_) return;
        on_ = false;
        if (there && up_) g.point({0, 0, quad::angles(drone_.q).z});
        dropCamera(plain_, there);
    }

private:
    static constexpr float kHidden = -50, kIntro = 3, kJump = 5;
    static constexpr float kRighted = 0.2f;  // upside down ends here, a little past level with its side
    static constexpr Vec kNose{0, 0.18f, 0.05f};  // the camera's place on the drone

    void start(Vec at, bool plain, const Settings& c) {
        on_ = true, yielded_ = false, plain_ = plain;
        wait(at);
        refused_ = false;
        if (c.camera) raise(c);
    }

    void raise(const Settings& c) {
        cam_ = g.cameraOn(c.lens, kNose), refused_ = !cam_;
        lens_ = c.lens, fixed_ = true, camSeen_ = false, camAge_ = camAway_ = 0;
    }

    // The game holds the drone, until the throttle has been down once and comes up.
    void wait(Vec at) {
        up_ = low_ = moved_ = over_ = false, bias_ = {}, told_ = 0;
        drone_.reset(at, g.rotation().z);
        last_ = from_ = at;
    }

    void fly(Vec at, const Radio& r, const Settings& c, float time, bool spread) {
        const float step = quad::length(at - last_), longest = std::max(time, before_);
        const bool missed = usual_ > 0 && time > 1.5f * usual_;  // the game went on for a frame or more without this
        usual_ = usual_ > 0 ? usual_ + (std::min(time, 0.1f) - usual_) * (missed ? 0.1f : 0.3f) : time;
        before_ = time;
        if (step > kJump + 3 * told_ * longest) wait(at);  // set back to the start: the pilot begins again
        const float throttle = r.sticks.throttle;
        if (throttle < 0.05f) low_ = true;
        if (up_ && r.held) {  // the game holds it there, level
            g.point({0, 0, quad::angles(drone_.q).z}), g.move({});
            up_ = low_ = false;
        }
        if (r.held) low_ = false;
        if (!up_) {
            hint_ = !low_ ? Hint::THROTTLE_DOWN : Hint::READY;
            if (r.held) hint_ = Hint::NONE;
            if (low_ && throttle > 0.08f) wait(at), up_ = true, hint_ = Hint::NONE;
        }
        if (up_) {
            if (!over_) agree(at, step, missed || spread);
            else if (missed || !spread) agreeOver(at, time, missed);  // (over the wrong time, the way it went tells nothing)
            drone_.at = at;
            drone_.step(r.sticks, c.quad, std::min(time, 0.1f));
            const float upright = quad::up(drone_.q).z;
            if (!over_ && upright < 0) over_ = true, carry_ = bias_, owed_ = {};
            else if (over_ && upright > kRighted) over_ = false;
            else if (over_) carry_ = swung(carry_, leant_, drone_.q), bias_ = carry_ + owed_ * 2;
            leant_ = drone_.q;
            const Vec v = drone_.speed + bias_;
            told_ = quad::length(v);
            g.point(quad::angles(drone_.q));
            g.move(v);
        } else {
            drone_.reset(at, g.rotation().z);
            told_ = 0;
        }
        last_ = at;
        // the menu can switch the camera off and on
        if (cam_ && !c.camera) dropCamera(true, true);
        if (!cam_ && c.camera && !refused_) raise(c);
        if (cam_) look(c, time);
    }

    // What became of the speed it was given in the last frame?
    void agree(Vec at, float step, bool missed) {
        const float speed = g.speed(), was = told_;
        if (!moved_) {
            moved_ = quad::length(at - from_) > 0.3f;
            // Held where it is (the countdown): it sits level on its pad, whatever the sticks do.
            if (!moved_ && was > 0.2f && speed < 0.1f) return drone_.reset(at, quad::angles(drone_.q).z);
        }
        if (was < 0.5f || step < 1e-4f) {
            if (was > 1.5f && speed < 0.1f) drone_.speed = bias_ = {}, hits_++;  // against something
            return;
        }
        // In a frame MISSED here the game brakes the drone by itself, down to half its speed. That says nothing: the speed is
        // given again, and if there is something in its way the next frame tells.
        if (missed) return;
        const Vec went = (at - last_) * (1 / step), real = went * speed;
        const Vec asked = drone_.speed + bias_;
        const bool slower = speed < 0.6f * was - 1, aside = speed > 2 && quad::dot(went, asked) < 0.82f * was;
        if (slower || aside) {  // it hit something, and the game has settled how it goes on
            drone_.speed = went * std::min(speed, was), bias_ = {}, hits_++;
            return;
        }
        // The game's own hovering takes a little off every time. That much is put on top.
        bias_ = bias_ + (drone_.speed - real) * 0.1f;
        const float most = 0.5f + 0.2f * quad::length(drone_.speed), much = quad::length(bias_);
        if (much > most) bias_ = bias_ * (most / much);
    }

    // The same, upside down. Past some 60 degrees the game turns the drone back by 24 degrees every frame, and that takes
    // it along, by up to 40 m/s, which its speed doesn't show. The way it went tells. Measured in recorded flights: this
    // push doesn't depend on the speed given and changes slowly for the way the drone leans, so what it was in the last
    // frame is taken off in the next, swung round with the lean. In a frame MISSED here it is another: nothing to learn.
    void agreeOver(Vec at, float time, bool missed) {
        if (!(time > 1e-4f)) return;
        const float speed = g.speed(), was = told_, own = quad::length(drone_.speed);
        const Vec went = (at - last_) * (1 / time);
        const bool stopped = was > 1.5f && speed < 0.1f, slower = speed < 0.6f * was - 1;
        // Only a drone that has lost its speed and hasn't come along either has hit something.
        if (stopped || (slower && !missed && quad::dot(went, drone_.speed) < (0.6f * own - 1) * own)) {
            const float much = quad::length(went);
            drone_.speed = stopped || much < 1e-3f ? Vec{} : went * (std::min(much, own) / much);
            bias_ = carry_ = owed_ = {}, hits_++;
            return;
        }
        if (speed > 0.8f * was - 1) {  // not while it leans on something: that would pile up
            if (!missed) carry_ = most(carry_ + (drone_.speed + owed_ * 2 - went) * 0.8f, 45);
            owed_ = most(owed_ + (drone_.speed - went) * time, 1);  // metres it is off its way
        }
        bias_ = carry_ + owed_ * 2;
    }
    // The game turns the drone back round the level axis square to its lean, and pushes it square to that axis: (y, -x, -1.5 x)
    // times a strength, in the drone's own axes, for an axis (x, y). Nearly upside down a small move of the stick swings that
    // axis right round, and the push with it. What C has besides that shape stays as it is on the drone.
    static Vec swung(Vec c, quad::Quat was, quad::Quat now) {
        const auto axis = [](quad::Quat q) {
            const float x = -quad::forward(q).z, y = quad::right(q).z, much = std::hypot(x, y);
            return much > 1e-4f ? Vec{x / much, y / much, 0} : Vec{};
        };
        const Vec a = axis(was), b = axis(now);
        Vec own{quad::dot(c, quad::right(was)), quad::dot(c, quad::forward(was)), quad::dot(c, quad::up(was))};
        if (quad::length(a) > 0.5f && quad::length(b) > 0.5f) {
            const float strength = own.x * a.y - own.y * a.x;
            own = own + Vec{b.y - a.y, a.x - b.x, -1.5f * (b.x - a.x)} * strength;
        }
        return most(quad::right(now) * own.x + quad::forward(now) * own.y + quad::up(now) * own.z, 45);
    }
    static Vec most(Vec v, float limit) {
        const float much = quad::length(v);
        return much > limit ? v * (limit / much) : v;
    }

    void look(const Settings& c, float time) {
        // Does the picture come from this camera? The game takes it back for its results and its cutscenes.
        camAge_ += time;
        if (camAge_ > 0.4f) {
            const bool ours = quad::length(g.shownFrom() - eye_) < 3 + told_ * 0.2f;
            camAway_ = ours ? 0 : camAway_ + time;
            camSeen_ = camSeen_ || ours;
            if (camAway_ > 0.4f && camSeen_) {
                dropCamera(false, true);
                yielded_ = true;
                return stop(true);
            }
            if (camAway_ > 0.5f && !camSeen_ && fixed_) {
                g.say("the camera can't be fixed to the drone here: it is moved along with it");
                g.cameraLoose(), fixed_ = false, camAway_ = 0;
            } else if (camAway_ > 1) {
                refused_ = true;
                g.say("the game doesn't show the drone's camera: its own view stays");
                return dropCamera(plain_, true);
            }
        }
        if (c.lens != lens_) g.lens(c.lens), lens_ = c.lens;
        // Not drawn: at speed or in a fast spin the picture can be a frame off the drone, and its body would come into it.
        if (c.hide != hidden_) g.show(!c.hide), hidden_ = c.hide;
        // Fixed to the drone, the game carries the camera along after it has moved the drone. Only its turn is given here.
        eye_ = drone_.at + quad::forward(drone_.q) * kNose.y + quad::up(drone_.q) * kNose.z;
        const Vec turned = quad::angles(drone_.q * quad::turn({c.tilt * quad::kRad, 0, 0}));
        if (fixed_) g.cameraTurn(turned);
        else g.cameraAt(eye_, turned);
    }
    void dropCamera(bool back, bool there) {
        if (cam_) g.cameraOff(back);
        if (hidden_ && there) g.show(true);
        cam_ = hidden_ = false;
    }

    Game& g;
    quad::Drone drone_;
    bool on_ = false, yielded_ = false, plain_ = true;
    bool up_ = false, low_ = false, moved_ = false;  // flown from here; throttle seen down; has left its place
    bool cam_ = false, camSeen_ = false, fixed_ = false, refused_ = false, hidden_ = false;
    float lens_ = 0;
    int hits_ = 0;
    float placedFor_ = 0, before_ = 0, usual_ = 0, told_ = 0, camAge_ = 0, camAway_ = 0;
    bool over_ = false;   // upside down
    quad::Quat leant_;    // as it was pointed in the last frame
    Vec last_, from_, bias_, eye_, carry_, owed_;
    Hint hint_ = Hint::NONE;
};

}  // namespace pilot
