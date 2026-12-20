#pragma once

#include <cmath>

struct Vec2 {
    float x, y;
};

struct Vec3 {
    float x, y, z;
};

struct Quat {
    float x, y, z, w;
};

struct Color {
    float r, g, b, a;
};

struct Pose {
    Vec3 pos;
    Quat rot;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }

inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline Vec3 normalize(Vec3 a) {
    float l = length(a);
    return l > 1e-6f ? a * (1.0f / l) : Vec3{0, 0, 1};
}

inline Quat conj(Quat q) { return {-q.x, -q.y, -q.z, q.w}; }

inline Quat operator*(Quat a, Quat b) {
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
    };
}

inline Vec3 operator*(Quat q, Vec3 v) {
    Vec3 u{q.x, q.y, q.z};
    Vec3 t = cross(u, v) * 2.0f;
    return v + t * q.w + cross(u, t);
}

inline Quat lookRotation(Vec3 forward, Vec3 up) {
    Vec3 f = normalize(forward);
    Vec3 side = cross(up, f);
    if (length(side) < 1e-4f) side = cross(Vec3{0, 0, 1}, f);
    Vec3 r = normalize(side);
    Vec3 u = cross(f, r);
    float trace = r.x + u.y + f.z;
    if (trace > 0) {
        float s = std::sqrt(trace + 1.0f) * 2.0f;
        return {(u.z - f.y) / s, (f.x - r.z) / s, (r.y - u.x) / s, 0.25f * s};
    }
    if (r.x > u.y && r.x > f.z) {
        float s = std::sqrt(1.0f + r.x - u.y - f.z) * 2.0f;
        return {0.25f * s, (u.x + r.y) / s, (f.x + r.z) / s, (u.z - f.y) / s};
    }
    if (u.y > f.z) {
        float s = std::sqrt(1.0f + u.y - r.x - f.z) * 2.0f;
        return {(u.x + r.y) / s, 0.25f * s, (f.y + u.z) / s, (f.x - r.z) / s};
    }
    float s = std::sqrt(1.0f + f.z - r.x - u.y) * 2.0f;
    return {(f.x + r.z) / s, (f.y + u.z) / s, 0.25f * s, (r.y - u.x) / s};
}
