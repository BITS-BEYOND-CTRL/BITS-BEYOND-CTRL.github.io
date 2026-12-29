#pragma once

#include <cmath>
#include <memory>
#include <vector>

#include "interval.h"
#include "ray.h"
#include "vec3.h"

class Material;

struct HitRecord {
    Point3 p;
    Vec3 normal;
    std::shared_ptr<Material> mat;
    double t = 0.0;
    bool front_face = false;

    // outward_normal must be unit length. Stores the normal opposing the ray.
    void set_face_normal(const Ray& r, const Vec3& outward_normal) {
        front_face = dot(r.direction(), outward_normal) < 0.0;
        normal = front_face ? outward_normal : -outward_normal;
    }
};

class Hittable {
public:
    virtual ~Hittable() = default;
    virtual bool hit(const Ray& r, Interval ray_t, HitRecord& rec) const = 0;
};

class Sphere : public Hittable {
public:
    Sphere(const Point3& center, double radius,
           std::shared_ptr<Material> mat)
        // Negative radius is allowed: it flips the outward normal, which
        // models a hollow glass shell.
        : center_(center), radius_(radius), mat_(std::move(mat)) {}

    bool hit(const Ray& r, Interval ray_t, HitRecord& rec) const override {
        Vec3 oc = center_ - r.origin();
        double a = r.direction().length_squared();
        double h = dot(r.direction(), oc);
        double c = oc.length_squared() - radius_ * radius_;
        double discriminant = h * h - a * c;
        if (discriminant < 0.0) return false;

        double sqrtd = std::sqrt(discriminant);
        double root = (h - sqrtd) / a;
        if (!ray_t.surrounds(root)) {
            root = (h + sqrtd) / a;
            if (!ray_t.surrounds(root)) return false;
        }

        rec.t = root;
        rec.p = r.at(rec.t);
        Vec3 outward = (rec.p - center_) / radius_;
        rec.set_face_normal(r, outward);
        rec.mat = mat_;
        return true;
    }

private:
    Point3 center_;
    double radius_;
    std::shared_ptr<Material> mat_;
};

// Infinite plane through `point` with the given (not necessarily unit) normal.
class Plane : public Hittable {
public:
    Plane(const Point3& point, const Vec3& normal,
          std::shared_ptr<Material> mat)
        : point_(point), normal_(unit_vector(normal)), mat_(std::move(mat)) {}

    bool hit(const Ray& r, Interval ray_t, HitRecord& rec) const override {
        double denom = dot(r.direction(), normal_);
        if (std::fabs(denom) < 1e-8) return false;  // parallel
        double t = dot(point_ - r.origin(), normal_) / denom;
        if (!ray_t.surrounds(t)) return false;

        rec.t = t;
        rec.p = r.at(t);
        rec.set_face_normal(r, normal_);
        rec.mat = mat_;
        return true;
    }

private:
    Point3 point_;
    Vec3 normal_;
    std::shared_ptr<Material> mat_;
};

class HittableList : public Hittable {
public:
    std::vector<std::shared_ptr<Hittable>> objects;

    void add(std::shared_ptr<Hittable> object) {
        objects.push_back(std::move(object));
    }
    void clear() { objects.clear(); }

    bool hit(const Ray& r, Interval ray_t, HitRecord& rec) const override {
        HitRecord temp;
        bool hit_anything = false;
        double closest = ray_t.max;
        for (const auto& object : objects) {
            if (object->hit(r, Interval(ray_t.min, closest), temp)) {
                hit_anything = true;
                closest = temp.t;
                rec = temp;
            }
        }
        return hit_anything;
    }
};
