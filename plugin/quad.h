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

struct Pid {
    float p = 0, i = 0, d = 0;  // as in Betaflight
};

// The simulated drone is a KayouMini 2.5 (kayou-frames.com): 1103 8000 kV, Gemfan 2520 props, 2S. Its page gives the thrust
// to weight (7.8), the Betaflight 4.4 tune, the TPA and the idle. 85 g is a built one with its battery (rotorbuilds.com/build/33471).
// The page has no top speed: 110 km/h is what the motor's and the props' numbers come to. PROP is from those as well.
struct Setup {
    Rate roll, pitch, yaw;
    // How it flies. False: the direct flight of 0.1.0 and 0.2.0, with these four. True: the simulated KayouMini, with the rest.
    bool simulated = false;
    float power = 7;              // the most thrust over the weight
    float quick = 140 / 3.6f;     // m/s, level and flat out
    float turnLag = 25;           // ms until two thirds of the turn asked for is there
    float pushLag = 35;           // ms, the same for the thrust
    float weight = 85;            // grams, ready to fly
    float thrust = 663;           // grams, all four motors, standing still
    float topSpeed = 110 / 3.6f;  // m/s, level and flat out
    float prop = 165 / 3.6f;      // m/s: so fast through the air, a prop at full speed pulls no more
    float gravity = 1;
    Pid tuneRoll{75, 134, 50}, tunePitch{78, 141, 57}, tuneYaw{75, 134, 0};
    float tpa = 65;               // percent off D at full throttle, from 1350 us on
    float idle = 7;               // percent
    bool angle = false;           // self-levelling
    float angleMost = 55;         // degrees, in angle mode

    float ratio() const { return thrust / weight; }
};

// Two ways to fly. The direct one turns as the sticks say and pushes as the throttle says. The simulated one is a rigid body
// with four motors, flown by Betaflight's rate controller: its P, I and D with their scales, I-term relax, TPA on
// D, the X mixer with air mode, and the limits on what each axis may ask for. What only fights a real gyro's noise is left out.
class Drone {
public:
    Vec at, speed;
    Quat q;

    void reset(Vec where, float yaw, Vec v = {}) {
        at = where, speed = v, q = heading(yaw), spin_ = {}, thrust_ = 0, room_ = 1;
        for (float& m : motor_) m = 0;
        for (Axis& a : axis_) a = {};
    }

    void step(const Sticks& s, const Setup& c, float time) {
        if (!(time > 0)) return;
        if (c.simulated) simulate(s, c, time);
        else direct(s, c, time);
    }
    Vec spin() const { return spin_; }  // body axes, radians a second

private:
    // As flown and liked in 0.2.0: pilot_test.cpp holds it to that.
    void direct(const Sticks& s, const Setup& c, float time) {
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

    void simulate(const Sticks& s, const Setup& c, float time) {
        const int n = std::max(1, int(std::ceil(time / kStep)));
        const float dt = time / float(n), g = kG * c.gravity, kg = c.weight / 1000;
        const float each = c.thrust / 1000 * kG / 4, drag = dragOf(c);
        // The motors weigh the same whatever is carried. The rest sits near the middle.
        const float rest = std::max(kg - 4 * kMotor, 0.01f);
        const Vec inertia{4 * kMotor * kArmY * kArmY + rest * 0.02f * 0.02f, 4 * kMotor * kArmX * kArmX + rest * 0.015f * 0.015f,
                          4 * kMotor * (kArmX * kArmX + kArmY * kArmY) + rest * 0.021f * 0.021f};
        const float throttle = std::clamp(s.throttle, 0.f, 1.f), idle = c.idle / 100;
        const float ease = 1 - c.tpa / 100 * std::max(throttle - 0.35f, 0.f) / 0.65f;
        const float motorLag = 1 - std::exp(-dt / kMotorLag);
        Vec want{-rate(s.pitch, c.pitch), rate(s.roll, c.roll), -rate(s.yaw, c.yaw)};
        for (int i = 0; i < n; i++) {
            if (c.angle) {
                const Vec now = angles(q);
                want.x = std::clamp((-s.pitch * c.angleMost * kRad - now.x) * 9, -12.f, 12.f);
                want.y = std::clamp((s.roll * c.angleMost * kRad - now.y) * 9, -12.f, 12.f);
            }
            const float x = axis_[0].ask(want.x, spin_.x, c.tunePitch, ease, 0.5f, true, room_, dt);
            const float y = axis_[1].ask(want.y, spin_.y, c.tuneRoll, ease, 0.5f, true, room_, dt);
            const float z = axis_[2].ask(want.z, spin_.z, c.tuneYaw, ease, 0.4f, false, room_, dt);
            // The mixer. Front right, back right, back left, front left. Air mode: the throttle gives way to the turn.
            float mix[4], least = 1e9f, most = -1e9f;
            for (int m = 0; m < 4; m++) {
                mix[m] = x * kY[m] - y * kX[m] + z * kTurn[m];
                least = std::min(least, mix[m]), most = std::max(most, mix[m]);
            }
            const float range = most - least, fit = range > 1 ? 1 / range : 1;
            room_ = std::clamp((1 - range) / 0.15f, 0.f, 1.f);  // no more I while the motors are at their ends
            const float lift = std::clamp(throttle, -least * fit, 1 - most * fit);
            // The thrust: with the square of the prop's speed, and less as it flies that way nearly as fast as the props push air.
            const Vec u = up(q);
            const float through = dot(speed, u);
            Vec torque;
            float all = 0;
            for (int m = 0; m < 4; m++) {
                const float to = idle + (1 - idle) * std::clamp(lift + mix[m] * fit, 0.f, 1.f);
                const float more = (to - motor_[m]) * motorLag;
                motor_[m] += more;
                const float here = through + spin_.x * kArmY * kY[m] - spin_.y * kArmX * kX[m];
                const float f = each * pull(motor_[m], here / c.prop);
                all += f;
                torque = torque + Vec{f * kArmY * kY[m], -f * kArmX * kX[m], (each * motor_[m] * motor_[m] * kSpinArm + kRotor * more / dt) * kTurn[m]};
            }
            spin_ = {std::clamp(spin_.x + torque.x / inertia.x * dt, -45.f, 45.f), std::clamp(spin_.y + torque.y / inertia.y * dt, -45.f, 45.f),
                     std::clamp(spin_.z + torque.z / inertia.z * dt, -45.f, 45.f)};
            q = unit(q * turn(spin_ * dt));
            speed = speed + (u * (all / kg) - Vec{0, 0, g} - speed * (drag * length(speed))) * dt;
            at = at + speed * dt;
        }
    }
    static constexpr float kStep = 0.0005f, kMotorLag = 0.02f;
    static constexpr float kMotor = 0.0046f;                  // kg: a 1103 and its prop
    static constexpr float kArmX = 0.041f, kArmY = 0.036f;    // m: the motors' places, a squished X for 65 mm props
    static constexpr float kSpinArm = 0.012f;                 // m: a prop's drag torque over its thrust
    static constexpr float kRotor = 2e-7f * 4600;           // a prop and its bell: inertia by full speed, for the kick as it spins up
    static constexpr float kX[4] = {1, 1, -1, -1}, kY[4] = {1, -1, -1, 1}, kTurn[4] = {1, -1, 1, -1};

    struct Axis {
        float i = 0, slow = 0, was = 0, d = 0;
        // WANT and IS in radians a second. Gives a part of the motors' range.
        float ask(float want, float is, const Pid& t, float ease, float limit, bool relax, float room, float dt) {
            constexpr float kDeg = 1 / kRad;
            const float off = (want - is) * kDeg;
            float gain = room;
            if (relax) {  // Betaflight's I-term relax: no I while the stick moves (15 Hz, 40 degrees a second)
                slow += (want * kDeg - slow) * (1 - std::exp(-dt * 2 * kPi * 15));
                gain *= std::max(0.f, 1 - std::fabs(want * kDeg - slow) / 40);
            }
            i = std::clamp(i + 0.244381f * t.i * off * gain * dt, -400.f, 400.f);
            const float turning = (is - was) * kDeg / dt;
            was = is;
            d += (turning - d) * (1 - std::exp(-dt * 2 * kPi * 150));
            return std::clamp((0.032029f * t.p * off + i - 0.000529f * t.d * ease * d) / 1000, -limit, limit);
        }
    };

    // SPIN: the prop's speed, a part of its most. THROUGH: the air's through it, a part of what stops it pulling at full speed.
    static float pull(float spin, float through) {
        return through <= 0 ? spin * spin : std::max(spin * spin - through * through, 0.f);
    }
    // The drag that makes the wanted top speed come out: level, flat out, with what the props still pull at that speed.
    static float dragOf(const Setup& c) {
        const float most = kG * c.ratio(), v = std::min(c.topSpeed, c.prop / 1.05f);
        float low = 0, high = kPi / 2;
        const auto lift = [&](float lean) { return most * pull(1, v * std::sin(lean) / c.prop); };
        for (int i = 0; i < 16; i++) {
            const float lean = (low + high) / 2;
            (lift(lean) * std::cos(lean) > kG * c.gravity ? low : high) = lean;
        }
        return std::max(lift(low) * std::sin(low) / (v * v), 0.0005f);
    }

    Vec spin_;
    float thrust_ = 0, motor_[4] = {}, room_ = 1;
    Axis axis_[3];
};

}  // namespace quad
