// How the drone flies: sticks in, attitude and speed out. Nothing of the game or of Windows in it.
// Body axes: x right, y forward, z up. Metres, seconds, radians.
#pragma once
#include <algorithm>
#include <cmath>

namespace quad {

constexpr float kG = 9.81f, kPi = 3.14159265f, kRad = kPi / 180.f;

struct Vec {
    float x = 0, y = 0, z = 0;
};
inline Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(Vec a) { return std::sqrt(dot(a, a)); }
inline bool finite(Vec a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }

struct Quat {
    float w = 1, x = 0, y = 0, z = 0;
};
inline Quat operator*(Quat a, Quat b) {
    return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}
inline Quat turn(Vec v) {  // a turn round V by its length
    const float a = length(v);
    if (a < 1e-9f) return {};
    const float s = std::sin(a / 2) / a;
    return {std::cos(a / 2), v.x * s, v.y * s, v.z * s};
}
inline Quat unit(Quat q) {
    const float n = 1.f / std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    return {q.w * n, q.x * n, q.y * n, q.z * n};
}
inline Vec right(Quat q) {
    return {1 - 2 * (q.y * q.y + q.z * q.z), 2 * (q.x * q.y + q.w * q.z), 2 * (q.x * q.z - q.w * q.y)};
}
inline Vec forward(Quat q) {
    return {2 * (q.x * q.y - q.w * q.z), 1 - 2 * (q.x * q.x + q.z * q.z), 2 * (q.y * q.z + q.w * q.x)};
}
inline Vec up(Quat q) {
    return {2 * (q.x * q.z + q.w * q.y), 2 * (q.y * q.z - q.w * q.x), 1 - 2 * (q.x * q.x + q.y * q.y)};
}
// The game's angles for its rotation order 2: x pitch, y roll, z heading; heading first, then pitch, then roll.
inline Vec angles(Quat q) {
    const Vec r = right(q), f = forward(q), u = up(q);
    const float flat = std::hypot(f.x, f.y);
    if (flat < 1e-4f) return {std::atan2(f.z, flat), 0, std::atan2(r.y, r.x)};  // straight up or down
    return {std::atan2(f.z, flat), std::atan2(-r.z, u.z), std::atan2(-f.x, f.y)};
}
inline Quat heading(float yaw) { return turn({0, 0, yaw}); }

struct Rate {
    float center = 70, max = 670, expo = 0;  // degrees a second, as Betaflight's "Actual" rates; expo 0 to 1
};
inline float rate(float stick, const Rate& r) {
    const float a = std::fabs(stick), a5 = a * a * a * a * a;
    const float bend = a * (std::copysign(a5, stick) * r.expo + stick * (1 - r.expo));
    return (stick * r.center + std::max(r.max - r.center, 0.f) * bend) * kRad;
}

struct Sticks {
    float roll = 0, pitch = 0, yaw = 0;  // -1 to 1: right, forward, right
    float throttle = 0;                  // 0 to 1
};

struct Setup {
    Rate roll, pitch, yaw;
    float power = 7;              // the most thrust over the weight
    float quick = 140 / 3.6f;     // m/s, level and flat out
    float turnLag = 25;           // ms until two thirds of the turn asked for is there
    float pushLag = 35;           // ms, the same for the thrust
    float gravity = 1;
    bool angle = false;           // self-levelling
    float angleMost = 55;         // degrees, in angle mode
};

// It turns as the sticks say and pushes as the throttle says. pilot_test.cpp holds it to the flight of 0.2.0.
class Drone {
public:
    Vec at, speed;
    Quat q;

    void reset(Vec where, float yaw, Vec v = {}) {
        at = where, speed = v, q = heading(yaw), spin_ = {}, thrust_ = 0;
    }

    void step(const Sticks& s, const Setup& c, float time) {
        if (!(time > 0)) return;
        constexpr float kStep = 0.004f;
        const int n = std::max(1, int(std::ceil(time / kStep)));
        const float dt = time / float(n), g = kG * c.gravity;
        // More thrust per bit of stick the higher it is, as props do; a little at zero keeps it steerable (air mode).
        const float t = std::clamp(s.throttle, 0.f, 1.f);
        const float push = kG * c.power * (0.01f + 0.99f * t * (0.35f + 0.65f * t));
        // Drag is what makes the wanted top speed come out: level flight at full thrust.
        const float drag = kG * std::sqrt(std::max(c.power * c.power - 1, 0.1f)) / (c.quick * c.quick);
        for (int i = 0; i < n; i++) {
            Vec want{-rate(s.pitch, c.pitch), rate(s.roll, c.roll), -rate(s.yaw, c.yaw)};
            if (c.angle) {
                const Vec now = angles(q);
                want.x = std::clamp((-s.pitch * c.angleMost * kRad - now.x) * 9, -12.f, 12.f);
                want.y = std::clamp((s.roll * c.angleMost * kRad - now.y) * 9, -12.f, 12.f);
            }
            spin_ = spin_ + (want - spin_) * (1 - std::exp(-dt * 1000 / c.turnLag));
            thrust_ += (push - thrust_) * (1 - std::exp(-dt * 1000 / c.pushLag));
            q = unit(q * turn(spin_ * dt));
            const Vec a = up(q) * thrust_ - Vec{0, 0, g} - speed * (drag * length(speed));
            speed = speed + a * dt;
            at = at + speed * dt;
        }
    }

    Vec spin() const { return spin_; }  // body axes, radians a second

private:
    Vec spin_;
    float thrust_ = 0;
};

}  // namespace quad
