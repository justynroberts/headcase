// MIT License - Copyright (c) fintonlabs.com
// Where a source is at a given moment. Shared by the audio engine and the drawing, so the
// path you see is the path you hear.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace headcase {

constexpr float kPi = 3.14159265358979f;

// Map space: x = right, y = forwards, z = up, each -1..1. The skull is a sphere of radius kSkull.
struct Vec3 { float x = 0, y = 0, z = 0; };
inline Vec3 operator+(Vec3 a, Vec3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline Vec3 operator*(Vec3 a, float k) { return { a.x * k, a.y * k, a.z * k }; }
inline float length(Vec3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }

constexpr float kSkull = 0.36f;         // head radius on the map
constexpr float kHeadRadius = 0.0875f;  // metres
constexpr float kFarthest = 3.5f;       // metres, at the edge of the map

// Distance is stretched so there is room to work close to the head.
inline float mapToMetres(float r) {
    if (r <= kSkull) return kHeadRadius * r / kSkull;
    static const float k = std::log(kFarthest / kHeadRadius) / (1.0f - kSkull);
    return kHeadRadius * std::exp(k * (std::min(r, 1.0f) - kSkull));
}

// 1 = fully inside the skull, 0 = outside.
inline float insideAmount(float r) {
    const float t = std::clamp((kSkull * 1.12f - r) / (kSkull * 0.40f), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

enum Motion { Still, Orbit, OrbitBack, Swing, Through, FigureEight, Wander, Drawn, kNumMotions };
constexpr const char* kMotionNames[kNumMotions] = { "Still", "Orbit right", "Orbit left", "Swing", "Through the head",
                                                    "Figure of eight", "Wander", "Drawn path" };

constexpr int kPathPoints = 128;
// A closed loop, stored relative to the source's own position.
struct Path { std::array<Vec3, kPathPoints> p{}; bool valid = false; };

inline Vec3 turn(Vec3 v, float a) {      // clockwise seen from above, so positive = to the right
    const float c = std::cos(a), s = std::sin(a);
    return { v.x * c + v.y * s, v.y * c - v.x * s, v.z };
}

inline Vec3 keepOnMap(Vec3 v) {
    const float r = length(v);
    return r > 1.0f ? v * (1.0f / r) : v;
}

// phase counts whole cycles; seed keeps wandering sources apart.
inline Vec3 motionPosition(Motion m, Vec3 base, float amount, double phase, const Path& path, int seed) {
    const float ph = (float)(phase - std::floor(phase));
    const float a = 2.0f * kPi * ph;
    Vec3 to = base;
    switch (m) {
        case Orbit:       to = turn(base, a); break;
        case OrbitBack:   to = turn(base, -a); break;
        case Swing:       return keepOnMap(turn(base, 0.5f * kPi * amount * std::sin(a)));
        case Through:     to = base * std::cos(a); break;
        case FigureEight: {
            // a lemniscate whose lobes point at the base and away from it, crossing in the head
            const float s = std::sin(a), c = std::cos(a), d = 1.0f / (1.0f + s * s);
            const Vec3 side { base.y, -base.x, 0 };
            to = base * (c * d) + side * (1.6f * s * c * d);
            break;
        }
        case Wander: {
            // whole-number frequencies, so it loops, but over 8 cycles
            const float w = 2.0f * kPi * (float)(std::fmod(phase, 8.0) / 8.0), k = (float)seed * 1.7f;
            const Vec3 n { 0.5f * std::sin(5 * w + k) + 0.35f * std::sin(11 * w + 2.1f * k),
                           0.5f * std::cos(7 * w + 1.3f * k) + 0.35f * std::sin(9 * w + k),
                           0.3f * std::sin(6 * w + 0.7f * k) };
            return keepOnMap(base + n * (0.8f * amount));
        }
        case Drawn: {
            if (!path.valid) break;
            const float f = ph * kPathPoints; const int i = (int)f % kPathPoints; const float t = f - std::floor(f);
            to = base + path.p[(size_t)i] * (1 - t) + path.p[(size_t)((i + 1) % kPathPoints)] * t;
            break;
        }
        case Still: case kNumMotions: default: break;
    }
    return keepOnMap(base + (to - base) * amount);
}

} // namespace headcase
