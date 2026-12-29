#pragma once

#include <cmath>

#include "ray.h"
#include "vec3.h"

// Simple pinhole camera (no depth of field).
class Camera {
public:
    Camera(double aspect_ratio, double vfov_degrees, const Point3& lookfrom,
           const Point3& lookat, const Vec3& vup)
        : center_(lookfrom) {
        double theta = vfov_degrees * 3.1415926535897932385 / 180.0;
        double h = std::tan(theta / 2.0);
        double viewport_height = 2.0 * h;
        double viewport_width = aspect_ratio * viewport_height;

        w_ = unit_vector(lookfrom - lookat);       // backward
        u_ = unit_vector(cross(vup, w_));          // right
        v_ = cross(w_, u_);                        // up

        Vec3 viewport_u = viewport_width * u_;
        Vec3 viewport_v = -viewport_height * v_;   // v grows downward in image

        pixel_delta_u_ = viewport_u;  // scaled by 1/width in get_ray via s,t
        pixel_delta_v_ = viewport_v;
        upper_left_ = center_ - w_ - viewport_u / 2.0 - viewport_v / 2.0;
    }

    // s, t in [0, 1]: s left->right, t top->bottom.
    Ray get_ray(double s, double t) const {
        Point3 target = upper_left_ + s * pixel_delta_u_ + t * pixel_delta_v_;
        return Ray(center_, target - center_);
    }

    const Point3& center() const { return center_; }
    Vec3 forward() const { return -w_; }

private:
    Point3 center_;
    Point3 upper_left_;
    Vec3 pixel_delta_u_, pixel_delta_v_;
    Vec3 u_, v_, w_;
};
