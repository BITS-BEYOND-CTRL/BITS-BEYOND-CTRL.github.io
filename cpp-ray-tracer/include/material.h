#pragma once

#include <algorithm>
#include <cmath>

#include "hittable.h"
#include "ray.h"
#include "vec3.h"

class Material {
public:
    virtual ~Material() = default;
    // Returns false if the ray is absorbed. On success, `attenuation` is the
    // colour multiplier and `scattered` is the bounced ray.
    virtual bool scatter(const Ray& r_in, const HitRecord& rec,
                         Color& attenuation, Ray& scattered) const = 0;
};

// Matte (Lambertian) diffuse reflection.
class Diffuse : public Material {
public:
    explicit Diffuse(const Color& albedo) : albedo_(albedo) {}

    bool scatter(const Ray& /*r_in*/, const HitRecord& rec,
                 Color& attenuation, Ray& scattered) const override {
        Vec3 direction = rec.normal + random_unit_vector();
        if (direction.near_zero()) direction = rec.normal;
        scattered = Ray(rec.p, direction);
        attenuation = albedo_;
        return true;
    }

private:
    Color albedo_;
};

// Reflective metal; fuzz in [0, 1] blurs the reflection.
class Metal : public Material {
public:
    Metal(const Color& albedo, double fuzz)
        : albedo_(albedo), fuzz_(std::clamp(fuzz, 0.0, 1.0)) {}

    bool scatter(const Ray& r_in, const HitRecord& rec,
                 Color& attenuation, Ray& scattered) const override {
        Vec3 reflected = reflect(unit_vector(r_in.direction()), rec.normal);
        reflected = unit_vector(reflected) + fuzz_ * random_unit_vector();
        scattered = Ray(rec.p, reflected);
        attenuation = albedo_;
        return dot(scattered.direction(), rec.normal) > 0.0;
    }

private:
    Color albedo_;
    double fuzz_;
};

// Glass-like dielectric with Schlick's Fresnel approximation and total
// internal reflection.
class Glass : public Material {
public:
    explicit Glass(double refraction_index) : ri_(refraction_index) {}

    bool scatter(const Ray& r_in, const HitRecord& rec,
                 Color& attenuation, Ray& scattered) const override {
        attenuation = Color(1.0, 1.0, 1.0);
        double ratio = rec.front_face ? (1.0 / ri_) : ri_;

        Vec3 unit_dir = unit_vector(r_in.direction());
        double cos_theta = std::fmin(dot(-unit_dir, rec.normal), 1.0);
        double sin_theta = std::sqrt(1.0 - cos_theta * cos_theta);

        bool cannot_refract = ratio * sin_theta > 1.0;
        Vec3 direction;
        if (cannot_refract ||
            reflectance(cos_theta, ratio) > random_double()) {
            direction = reflect(unit_dir, rec.normal);
        } else {
            direction = refract(unit_dir, rec.normal, ratio);
        }
        scattered = Ray(rec.p, direction);
        return true;
    }

    static double reflectance(double cosine, double ratio) {
        double r0 = (1.0 - ratio) / (1.0 + ratio);
        r0 = r0 * r0;
        return r0 + (1.0 - r0) * std::pow(1.0 - cosine, 5.0);
    }

private:
    double ri_;
};
