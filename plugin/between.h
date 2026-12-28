// The frames in between. ViceHook runs a plugin only in the frames in which one of the game's own scripts comes by, and
// the drone's view turned only in those: each other frame it stood still, which is the twitch. Here the view is
// turned on in them too, by the flight's own sums (quad.h) with the sticks as they were last.
// This half has nothing of the game or of Windows in it; the way into the game is eachframe.h.
#pragma once
#include <algorithm>
#include <cstdint>

#include "quad.h"

namespace between {

using quad::Quat;
using quad::Vec;

struct Word {  // what the last tick told the game, or nothing to turn (ON false)
    bool on = false;
    uint32_t count = 0;
    quad::Drone drone;
    quad::Sticks sticks;
    quad::Setup quad;
    float tilt = 0;  // the camera's, degrees
};
struct Axes {
    Vec right, forward, up;
};

constexpr float kLongest = 0.1f;  // seconds the view goes on by itself at most: the most a tick makes up for

inline Axes axes(Quat q) { return {quad::right(q), quad::forward(q), quad::up(q)}; }
inline Quat view(const Word& w, float ahead) {  // the camera's attitude AHEAD seconds after that tick
    quad::Drone d = w.drone;
    if (ahead > 0) d.step(w.sticks, w.quad, ahead);
    return d.q * quad::turn({w.tilt * quad::kRad, 0, 0});
}
inline bool same(const Axes& a, const Axes& b) {  // within about 1.5 degrees
    constexpr float kSame = 0.99966f;
    return quad::dot(a.forward, b.forward) > kSame && quad::dot(a.up, b.up) > kSame;
}

enum class Did { NOTHING, AS_IT_WAS, TURNED, NOT_OURS };

class Rule {
public:
    // One drawn frame, which the game made with the axes A. LENGTH: its length, seconds. A is changed when TURNED.
    Did frame(const Word& w, Axes& a, float length) {
        if (!w.on) return had_ = false, since_ = 0, Did::NOTHING;
        if (!had_ || w.count != count_) {
            before_ = had_ ? told_ : axes(view(w, 0)), told_ = axes(view(w, 0));
            had_ = true, count_ = w.count, since_ = 0;
        } else if (length > 0 && length < 0.5f) {
            since_ += length;
        }
        // The game's camera stands as the last tick had it, or as the one before. Any other picture is another camera's.
        const bool now = same(a, told_);
        if (!now && !same(a, before_)) return Did::NOT_OURS;
        if (now && !(since_ > 0)) return Did::AS_IT_WAS;
        a = axes(view(w, std::min(since_, kLongest)));
        return Did::TURNED;
    }
    float since() const { return since_; }  // seconds drawn since the last tick's own frame

private:
    bool had_ = false;
    uint32_t count_ = 0;
    float since_ = 0;
    Axes told_, before_;
};

}  // namespace between
