#pragma once

#include <cmath>
#include <random>

// Deterministic RNG so renders and self-tests are reproducible.
// --seed reseeds it; the default seed is fixed. The engine is thread_local:
// each render worker owns its stream, and the renderer reseeds per row
// (seed ^ row), so the image is identical for any thread count/schedule.
inline std::mt19937& rng() {
    thread_local std::mt19937 engine(42u);
    return engine;
}
inline void set_seed(unsigned int seed) { rng().seed(seed); }
inline double random_double() {
    thread_local std::uniform_real_distribution<double> dist(0.0, 1.0);
    return dist(rng());
}
inline double random_double(double min, double max) {
    return min + (max - min) * random_double();
}

class Vec3 {
public:
    double e[3];

    Vec3() : e{0, 0, 0} {}
    Vec3(double e0, double e1, double e2) : e{e0, e1, e2} {}

    double x() const { return e[0]; }
    double y() const { return e[1]; }
    double z() const { return e[2]; }

    Vec3 operator-() const { return Vec3(-e[0], -e[1], -e[2]); }
    double operator[](int i) const { return e[i]; }
    double& operator[](int i) { return e[i]; }

    Vec3& operator+=(const Vec3& v) {
        e[0] += v.e[0]; e[1] += v.e[1]; e[2] += v.e[2];
        return *this;
    }
    Vec3& operator*=(double t) {
        e[0] *= t; e[1] *= t; e[2] *= t;
        return *this;
    }
    Vec3& operator/=(double t) { return *this *= 1.0 / t; }

    double length_squared() const { return e[0]*e[0] + e[1]*e[1] + e[2]*e[2]; }
    double length() const { return std::sqrt(length_squared()); }
    bool near_zero() const {
        const double s = 1e-8;
        return std::fabs(e[0]) < s && std::fabs(e[1]) < s && std::fabs(e[2]) < s;
    }

    static Vec3 random() {
        return Vec3(random_double(), random_double(), random_double());
    }
    static Vec3 random(double min, double max) {
        return Vec3(random_double(min, max), random_double(min, max),
                    random_double(min, max));
    }
};

using Point3 = Vec3;
using Color = Vec3;

inline Vec3 operator+(const Vec3& u, const Vec3& v) {
    return Vec3(u.e[0] + v.e[0], u.e[1] + v.e[1], u.e[2] + v.e[2]);
}
inline Vec3 operator-(const Vec3& u, const Vec3& v) {
    return Vec3(u.e[0] - v.e[0], u.e[1] - v.e[1], u.e[2] - v.e[2]);
}
inline Vec3 operator*(const Vec3& u, const Vec3& v) {
    return Vec3(u.e[0] * v.e[0], u.e[1] * v.e[1], u.e[2] * v.e[2]);
}
inline Vec3 operator*(double t, const Vec3& v) {
    return Vec3(t * v.e[0], t * v.e[1], t * v.e[2]);
}
inline Vec3 operator*(const Vec3& v, double t) { return t * v; }
inline Vec3 operator/(const Vec3& v, double t) { return (1.0 / t) * v; }

inline double dot(const Vec3& u, const Vec3& v) {
    return u.e[0]*v.e[0] + u.e[1]*v.e[1] + u.e[2]*v.e[2];
}
inline Vec3 cross(const Vec3& u, const Vec3& v) {
    return Vec3(u.e[1]*v.e[2] - u.e[2]*v.e[1],
                u.e[2]*v.e[0] - u.e[0]*v.e[2],
                u.e[0]*v.e[1] - u.e[1]*v.e[0]);
}
inline Vec3 unit_vector(const Vec3& v) { return v / v.length(); }

inline Vec3 random_in_unit_sphere() {
    while (true) {
        Vec3 p = Vec3::random(-1.0, 1.0);
        // Lower bound guards the (astronomically rare) near-zero sample:
        // unit_vector(p) would divide by ~0 and produce NaNs.
        double lensq = p.length_squared();
        if (lensq > 1e-160 && lensq < 1.0) return p;
    }
}
inline Vec3 random_unit_vector() { return unit_vector(random_in_unit_sphere()); }

// Reflect v about unit normal n.
inline Vec3 reflect(const Vec3& v, const Vec3& n) {
    return v - 2.0 * dot(v, n) * n;
}

// Refract unit vector uv through a surface with unit normal n.
// eta = n_incident / n_transmitted.
inline Vec3 refract(const Vec3& uv, const Vec3& n, double eta) {
    double cos_theta = std::fmin(dot(-uv, n), 1.0);
    Vec3 r_out_perp = eta * (uv + cos_theta * n);
    Vec3 r_out_parallel =
        -std::sqrt(std::fabs(1.0 - r_out_perp.length_squared())) * n;
    return r_out_perp + r_out_parallel;
}
