// Crimson Ray Tracer — a small, dependency-free C++17 path tracer.
//
// Scene: diffuse / metal / glass spheres on an infinite plane, antialiased
// by jittered multi-sampling, gamma-corrected, written as a PPM image
// (text P3 by default, binary P6 with --binary). Rows render in parallel
// across std::thread workers with a deterministic per-row RNG stream.
//
// Usage:
//   raytracer [--width N] [--samples N] [--depth N] [--seed N]
//             [--threads N] [--binary] [--output FILE]
//   raytracer --self-test
//   raytracer --help

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "camera.h"
#include "hittable.h"
#include "interval.h"
#include "material.h"
#include "ray.h"
#include "vec3.h"

namespace {

// ---------------------------------------------------------------- options
struct Options {
    int width = 640;
    int samples = 32;   // samples per pixel (antialiasing)
    int depth = 16;     // max ray bounces
    unsigned int seed = 42;
    int threads = 0;    // 0 = auto (hardware concurrency), 1 = single-threaded
    bool binary = false;  // binary PPM (P6) instead of text (P3)
    std::string output = "render.ppm";
    bool self_test = false;
    bool help = false;
};

int parse_positive_int(const std::string& value, const std::string& flag,
                       int max_value, int min_value = 1) {
    std::size_t used = 0;
    long n = -1;
    try {
        n = std::stol(value, &used);
    } catch (...) {
        throw std::runtime_error(flag + " expects an integer, got '" + value + "'");
    }
    if (used != value.size() || n < min_value || n > max_value) {
        throw std::runtime_error(flag + " must be between " +
                                 std::to_string(min_value) + " and " +
                                 std::to_string(max_value) + ", got '" + value + "'");
    }
    return static_cast<int>(n);
}

Options parse_args(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto need_value = [&](const std::string& flag) -> std::string {
            if (i + 1 >= argc) throw std::runtime_error(flag + " needs a value");
            return argv[++i];
        };
        if (arg == "--help" || arg == "-h") {
            opt.help = true;
        } else if (arg == "--self-test") {
            opt.self_test = true;
        } else if (arg == "--width") {
            opt.width = parse_positive_int(need_value(arg), arg, 8192);
        } else if (arg == "--samples") {
            opt.samples = parse_positive_int(need_value(arg), arg, 100000);
        } else if (arg == "--depth") {
            opt.depth = parse_positive_int(need_value(arg), arg, 256);
        } else if (arg == "--seed") {
            opt.seed = static_cast<unsigned int>(
                parse_positive_int(need_value(arg), arg, 2000000000));
        } else if (arg == "--threads") {
            opt.threads = parse_positive_int(need_value(arg), arg, 1024, 0);
        } else if (arg == "--binary" || arg == "--p6") {
            opt.binary = true;
        } else if (arg == "--output" || arg == "-o") {
            opt.output = need_value(arg);
        } else {
            throw std::runtime_error("unknown argument '" + arg +
                                     "' (try --help)");
        }
    }
    return opt;
}

void print_help() {
    std::cout <<
        "Crimson Ray Tracer (C++17, zero dependencies)\n\n"
        "Usage: raytracer [options]\n"
        "  --width N     image width in pixels        (default 640)\n"
        "  --samples N   samples per pixel, AA        (default 32)\n"
        "  --depth N     max ray bounces              (default 16)\n"
        "  --seed N      RNG seed for reproducibility (default 42)\n"
        "  --threads N   render threads, 0 = auto     (default 0)\n"
        "  --binary      binary PPM (P6), ~3x smaller (default text P3)\n"
        "  --output FILE PPM output path, -o          (default render.ppm)\n"
        "  --self-test   run built-in assertions and exit\n"
        "  --help, -h    show this help\n\n"
        "Height is width * 9/16. Example:\n"
        "  ./raytracer --width 800 --samples 64 --output crimson.ppm\n";
}

// ------------------------------------------------------------------ scene
HittableList build_scene() {
    HittableList world;

    auto ground = std::make_shared<Diffuse>(Color(0.32, 0.07, 0.09));
    auto crimson = std::make_shared<Diffuse>(Color(0.75, 0.04, 0.10));
    auto charcoal = std::make_shared<Diffuse>(Color(0.12, 0.12, 0.14));
    auto glass = std::make_shared<Glass>(1.5);
    auto gold = std::make_shared<Metal>(Color(0.95, 0.72, 0.30), 0.04);
    auto silver = std::make_shared<Metal>(Color(0.85, 0.87, 0.90), 0.18);
    auto rose_metal = std::make_shared<Metal>(Color(0.90, 0.45, 0.48), 0.08);

    // Infinite ground plane.
    world.add(std::make_shared<Plane>(Point3(0, -0.55, 0), Vec3(0, 1, 0),
                                      ground));

    // Hero row.
    world.add(std::make_shared<Sphere>(Point3(-1.08, -0.05, -1.35), 0.5, crimson));
    world.add(std::make_shared<Sphere>(Point3(0.0, -0.05, -1.35), 0.5, glass));
    // Hollow glass shell: a negative-radius inner sphere flips its normals.
    world.add(std::make_shared<Sphere>(Point3(0.0, -0.05, -1.35), -0.42, glass));
    world.add(std::make_shared<Sphere>(Point3(1.08, -0.05, -1.35), 0.5, gold));

    // Supporting spheres.
    world.add(std::make_shared<Sphere>(Point3(-0.55, -0.32, -0.55), 0.23, silver));
    world.add(std::make_shared<Sphere>(Point3(0.62, -0.36, -0.62), 0.19, rose_metal));
    world.add(std::make_shared<Sphere>(Point3(-1.85, -0.25, -2.30), 0.30, charcoal));
    world.add(std::make_shared<Sphere>(Point3(1.90, -0.20, -2.45), 0.35, crimson));
    world.add(std::make_shared<Sphere>(Point3(0.15, 0.55, -2.80), 0.28, silver));

    return world;
}

Color ray_color(const Ray& r, int depth, const Hittable& world) {
    if (depth <= 0) return Color(0, 0, 0);

    HitRecord rec;
    // 0.001 epsilon avoids shadow acne from re-hitting the same surface.
    if (world.hit(r, Interval(0.001, Interval::universe.max), rec)) {
        Ray scattered;
        Color attenuation;
        if (rec.mat->scatter(r, rec, attenuation, scattered)) {
            return attenuation * ray_color(scattered, depth - 1, world);
        }
        return Color(0, 0, 0);
    }

    // Crimson-tinted sky gradient.
    Vec3 unit_dir = unit_vector(r.direction());
    double a = 0.5 * (unit_dir.y() + 1.0);
    return (1.0 - a) * Color(0.98, 0.90, 0.88) + a * Color(0.42, 0.04, 0.11);
}

// Average `samples` accumulated colour, apply gamma-2 correction, clamp,
// and quantise to 0-255.
std::array<int, 3> to_rgb_bytes(const Color& accumulated, int samples) {
    static const Interval intensity(0.0, 0.999);
    std::array<int, 3> out{};
    for (int i = 0; i < 3; ++i) {
        double c = accumulated[i] / samples;
        c = c > 0.0 ? std::sqrt(c) : 0.0;  // gamma correction
        out[i] = static_cast<int>(256.0 * intensity.clamp(c));
    }
    return out;
}

using Framebuffer = std::vector<std::array<unsigned char, 3>>;

// 0 (auto) -> hardware concurrency; always at least 1, never more than rows.
int resolve_threads(int requested, int height) {
    unsigned int n = requested > 0
                         ? static_cast<unsigned int>(requested)
                         : std::thread::hardware_concurrency();
    if (n == 0) n = 1;  // hardware_concurrency may report 0
    return static_cast<int>(
        std::min<unsigned int>(n, static_cast<unsigned int>(std::max(1, height))));
}

// Write the framebuffer as PPM: text P3, or binary P6 (~3x smaller, and
// much faster to write at 1080p+). P6 payload is exactly width*height*3 bytes.
void write_ppm(std::ostream& out, const Framebuffer& frame, int width,
               int height, bool binary) {
    out << (binary ? "P6\n" : "P3\n") << width << ' ' << height << "\n255\n";
    if (binary) {
        out.write(reinterpret_cast<const char*>(frame.data()),
                  static_cast<std::streamsize>(frame.size() * 3));
    } else {
        for (const auto& px : frame) {
            out << static_cast<int>(px[0]) << ' ' << static_cast<int>(px[1])
                << ' ' << static_cast<int>(px[2]) << '\n';
        }
    }
}

int render(const Options& opt) {
    const double aspect = 16.0 / 9.0;
    const int width = opt.width;
    const int height = std::max(1, static_cast<int>(width / aspect));
    const int threads = resolve_threads(opt.threads, height);

    HittableList world = build_scene();
    Camera camera(aspect, 42.0, Point3(0.0, 0.55, 1.65),
                  Point3(0.0, -0.05, -1.35), Vec3(0, 1, 0));

    // Fail fast on an unwritable path before spending time rendering.
    std::ofstream out(opt.output, std::ios::binary);
    if (!out) {
        std::cerr << "error: cannot open '" << opt.output
                  << "' for writing (does the directory exist?)\n";
        return 1;
    }

    Framebuffer frame(static_cast<std::size_t>(width) * height);
    std::atomic<int> next_row{0};
    std::atomic<int> done_rows{0};

    auto worker = [&]() {
        while (true) {
            int j = next_row.fetch_add(1);
            if (j >= height) break;
            // Deterministic per-row stream: same image for any thread
            // count or scheduling order.
            set_seed(opt.seed ^ static_cast<unsigned int>(j));
            for (int i = 0; i < width; ++i) {
                Color pixel(0, 0, 0);
                for (int s = 0; s < opt.samples; ++s) {
                    double u = (i + random_double()) / width;
                    double v = (j + random_double()) / height;
                    pixel += ray_color(camera.get_ray(u, v), opt.depth, world);
                }
                auto rgb = to_rgb_bytes(pixel, opt.samples);
                frame[static_cast<std::size_t>(j) * width + i] = {
                    static_cast<unsigned char>(rgb[0]),
                    static_cast<unsigned char>(rgb[1]),
                    static_cast<unsigned char>(rgb[2])};
            }
            done_rows.fetch_add(1);
        }
    };

    std::vector<std::thread> pool;
    pool.reserve(static_cast<std::size_t>(threads));
    for (int t = 0; t < threads; ++t) pool.emplace_back(worker);
    while (done_rows.load() < height) {
        std::fprintf(stderr, "\rRendering %d/%d rows (%d threads)",
                     done_rows.load(), height, threads);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    for (auto& th : pool) th.join();

    write_ppm(out, frame, width, height, opt.binary);
    out.flush();
    std::fprintf(stderr, "\rDone: %dx%d, %d samples/pixel, %d threads, %s -> %s\n",
                 width, height, opt.samples, threads,
                 opt.binary ? "P6" : "P3", opt.output.c_str());
    return out ? 0 : 1;
}

// -------------------------------------------------------------- self-test
int run_self_test() {
    int checks = 0;
    int failures = 0;
    auto check = [&](bool ok, const char* name) {
        ++checks;
        if (!ok) {
            ++failures;
            std::cerr << "FAIL: " << name << '\n';
        }
    };
    auto near = [](double a, double b, double eps = 1e-9) {
        return std::fabs(a - b) <= eps;
    };
    auto vec_near = [&](const Vec3& a, const Vec3& b, double eps = 1e-9) {
        return near(a.x(), b.x(), eps) && near(a.y(), b.y(), eps) &&
               near(a.z(), b.z(), eps);
    };

    set_seed(1234);

    // Vec3 arithmetic
    check(vec_near(Vec3(1, 2, 3) + Vec3(4, 5, 6), Vec3(5, 7, 9)), "vec add");
    check(vec_near(Vec3(4, 5, 6) - Vec3(1, 2, 3), Vec3(3, 3, 3)), "vec sub");
    check(vec_near(Vec3(1, 2, 3) * Vec3(2, 3, 4), Vec3(2, 6, 12)), "vec component mul");
    check(vec_near(2.0 * Vec3(1, -2, 3), Vec3(2, -4, 6)), "vec scalar mul");
    check(vec_near(Vec3(2, 4, 6) / 2.0, Vec3(1, 2, 3)), "vec scalar div");
    check(vec_near(-Vec3(1, -2, 3), Vec3(-1, 2, -3)), "vec negate");
    check(near(dot(Vec3(1, 2, 3), Vec3(4, -5, 6)), 12.0), "dot product");
    check(vec_near(cross(Vec3(1, 0, 0), Vec3(0, 1, 0)), Vec3(0, 0, 1)), "cross x*y=z");
    check(near(Vec3(3, 4, 0).length(), 5.0), "length 3-4-5");
    check(near(unit_vector(Vec3(0, 3, 4)).length(), 1.0), "unit vector length");
    check(Vec3(1e-9, 0, 0).near_zero() && !Vec3(0.1, 0, 0).near_zero(), "near_zero");

    // Random helpers stay in range / on the sphere.
    bool rand_ok = true;
    for (int i = 0; i < 200; ++i) {
        double d = random_double(-2.0, 3.0);
        if (d < -2.0 || d >= 3.0) rand_ok = false;
        if (!near(random_unit_vector().length(), 1.0, 1e-9)) rand_ok = false;
    }
    check(rand_ok, "random ranges + unit vectors");
    set_seed(7);
    double first = random_double();
    set_seed(7);
    check(near(first, random_double(), 0.0), "seeded RNG is reproducible");

    // Ray
    Ray ray(Point3(1, 2, 3), Vec3(0, 1, 0));
    check(vec_near(ray.at(0.0), Point3(1, 2, 3)), "ray at t=0");
    check(vec_near(ray.at(2.5), Point3(1, 4.5, 3)), "ray at t=2.5");

    // Interval
    Interval iv(1.0, 3.0);
    check(iv.contains(1.0) && iv.contains(3.0) && !iv.contains(3.1), "interval contains");
    check(iv.surrounds(2.0) && !iv.surrounds(1.0), "interval surrounds");
    check(near(iv.clamp(-5.0), 1.0) && near(iv.clamp(9.0), 3.0) &&
          near(iv.clamp(2.0), 2.0), "interval clamp");

    // Reflection / refraction / Schlick
    check(vec_near(reflect(Vec3(1, -1, 0), Vec3(0, 1, 0)), Vec3(1, 1, 0)), "reflect");
    Vec3 straight = refract(Vec3(0, -1, 0), Vec3(0, 1, 0), 1.0 / 1.5);
    check(vec_near(straight, Vec3(0, -1, 0), 1e-9), "refract head-on goes straight");
    Vec3 bent = refract(unit_vector(Vec3(1, -1, 0)), Vec3(0, 1, 0), 1.0 / 1.5);
    check(near(bent.length(), 1.0, 1e-9) && bent.x() > 0 && bent.y() < 0,
          "refract stays unit, bends toward normal");
    check(near(Glass::reflectance(1.0, 1.0 / 1.5), 0.04, 1e-9), "schlick head-on = 0.04");
    check(near(Glass::reflectance(0.0, 1.0 / 1.5), 1.0, 1e-9), "schlick grazing = 1");

    auto diffuse = std::make_shared<Diffuse>(Color(0.5, 0.25, 0.125));

    // Sphere hit / miss / inside
    Sphere sphere(Point3(0, 0, -5), 1.0, diffuse);
    HitRecord rec;
    check(sphere.hit(Ray(Point3(0, 0, 0), Vec3(0, 0, -1)),
                     Interval(0.001, 100), rec), "sphere hit");
    check(near(rec.t, 4.0) && vec_near(rec.p, Point3(0, 0, -4)), "sphere hit point/t");
    check(rec.front_face && vec_near(rec.normal, Vec3(0, 0, 1)), "sphere front normal");
    check(!sphere.hit(Ray(Point3(0, 3, 0), Vec3(0, 0, -1)),
                      Interval(0.001, 100), rec), "sphere miss");
    check(!sphere.hit(Ray(Point3(0, 0, 0), Vec3(0, 0, 1)),
                      Interval(0.001, 100), rec), "sphere behind ray misses");
    check(sphere.hit(Ray(Point3(0, 0, -5), Vec3(0, 0, -1)),
                     Interval(0.001, 100), rec) && !rec.front_face &&
          vec_near(rec.normal, Vec3(0, 0, 1)), "sphere inside hit flips normal");

    // Plane hit / parallel / behind
    Plane plane(Point3(0, -1, 0), Vec3(0, 2, 0), diffuse);  // non-unit normal
    check(plane.hit(Ray(Point3(0, 0, 0), Vec3(0, -1, 0)),
                    Interval(0.001, 100), rec) && near(rec.t, 1.0) &&
          vec_near(rec.normal, Vec3(0, 1, 0)), "plane hit, normal normalised");
    check(!plane.hit(Ray(Point3(0, 0, 0), Vec3(1, 0, 0)),
                     Interval(0.001, 100), rec), "plane parallel miss");
    check(!plane.hit(Ray(Point3(0, 0, 0), Vec3(0, 1, 0)),
                     Interval(0.001, 100), rec), "plane behind miss");

    // List returns the closest hit regardless of insertion order.
    HittableList list;
    list.add(std::make_shared<Sphere>(Point3(0, 0, -8), 1.0, diffuse));
    list.add(std::make_shared<Sphere>(Point3(0, 0, -4), 1.0, diffuse));
    check(list.hit(Ray(Point3(0, 0, 0), Vec3(0, 0, -1)),
                   Interval(0.001, 100), rec) && near(rec.t, 3.0),
          "hittable list picks closest");

    // Materials
    HitRecord surf;
    surf.p = Point3(0, 0, 0);
    surf.normal = Vec3(0, 1, 0);
    surf.front_face = true;
    Ray scattered;
    Color attenuation;

    check(diffuse->scatter(Ray(Point3(0, 1, 0), Vec3(0, -1, 0)), surf,
                           attenuation, scattered), "diffuse always scatters");
    check(vec_near(attenuation, Color(0.5, 0.25, 0.125)), "diffuse attenuation = albedo");
    check(dot(scattered.direction(), surf.normal) > 0.0, "diffuse scatters above surface");

    Metal mirror(Color(0.9, 0.9, 0.9), 0.0);
    check(mirror.scatter(Ray(Point3(-1, 1, 0), unit_vector(Vec3(1, -1, 0))),
                         surf, attenuation, scattered), "metal scatters");
    check(vec_near(unit_vector(scattered.direction()),
                   unit_vector(Vec3(1, 1, 0)), 1e-9), "perfect metal reflection angle");

    Glass glass(1.5);
    check(glass.scatter(Ray(Point3(0, 1, 0), Vec3(0, -1, 0)), surf,
                        attenuation, scattered), "glass scatters");
    check(vec_near(attenuation, Color(1, 1, 1)), "glass does not tint");
    check(near(unit_vector(scattered.direction()).length(), 1.0), "glass direction sane");

    // Camera: centre ray points at the look-at target.
    Camera cam(16.0 / 9.0, 42.0, Point3(0, 0, 0), Point3(0, 0, -1), Vec3(0, 1, 0));
    check(vec_near(unit_vector(cam.get_ray(0.5, 0.5).direction()),
                   Vec3(0, 0, -1), 1e-9), "camera centre ray forward");
    check(cam.get_ray(0.0, 0.5).direction().x() < 0 &&
          cam.get_ray(1.0, 0.5).direction().x() > 0, "camera left/right rays");
    check(cam.get_ray(0.5, 0.0).direction().y() > 0 &&
          cam.get_ray(0.5, 1.0).direction().y() < 0, "camera top/bottom rays");

    // Colour conversion: averaging, gamma, clamping.
    auto black = to_rgb_bytes(Color(0, 0, 0), 4);
    check(black[0] == 0 && black[1] == 0 && black[2] == 0, "black pixel");
    auto white = to_rgb_bytes(Color(4, 4, 4), 4);
    check(white[0] == 255 && white[1] == 255 && white[2] == 255, "white pixel clamps to 255");
    auto mid = to_rgb_bytes(Color(0.25, 0.25, 0.25), 1);  // sqrt(0.25)=0.5 -> 128
    check(mid[0] == 128, "gamma correction sqrt(0.25) -> 128");
    auto over = to_rgb_bytes(Color(100, -5, 0.5), 1);
    check(over[0] == 255 && over[1] == 0, "out-of-range channels clamp");

    // Scene builds and a centre ray hits something.
    HittableList world = build_scene();
    check(world.objects.size() == 10, "scene object count");
    check(world.hit(Ray(Point3(0, 0.55, 1.65), Vec3(0, -0.2, -1)),
                    Interval(0.001, 100), rec), "scene centre ray hits");
    Color sky = ray_color(Ray(Point3(0, 0, 0), Vec3(0, 1, 0)), 4, world);
    check(sky.x() > 0 && sky.x() <= 1.0 && sky.y() >= 0, "sky colour in range");
    check(vec_near(ray_color(Ray(Point3(0, 0, 0), Vec3(0, 0, -1)), 0, world),
                   Color(0, 0, 0)), "depth 0 returns black");

    // random_in_unit_sphere: inside the sphere, never (near-)zero, finite —
    // the NaN guard keeps unit_vector() away from a zero-length sample.
    {
        bool ok = true;
        for (int i = 0; i < 1000; ++i) {
            Vec3 p = random_in_unit_sphere();
            double lensq = p.length_squared();
            if (!(lensq > 1e-160 && lensq < 1.0)) ok = false;
            Vec3 u = random_unit_vector();
            if (!std::isfinite(u.x() + u.y() + u.z())) ok = false;
        }
        check(ok, "random_in_unit_sphere guarded + finite unit vectors");
    }

    // Thread resolution: explicit count honoured, capped at row count,
    // auto never returns 0.
    check(resolve_threads(1, 100) == 1, "threads=1 stays single");
    check(resolve_threads(4, 100) == 4, "threads=4 honoured");
    check(resolve_threads(64, 10) == 10, "threads capped at height");
    check(resolve_threads(0, 100) >= 1, "threads auto >= 1");
    check(resolve_threads(0, 1) == 1, "threads auto capped at 1 row");

    // PPM writer: P6 header + exact binary payload; P3 stays text.
    {
        Framebuffer frame = {{255, 0, 0}, {0, 128, 255}};
        std::ostringstream bin(std::ios::binary);
        write_ppm(bin, frame, 2, 1, true);
        std::string bytes = bin.str();
        check(bytes.rfind("P6\n2 1\n255\n", 0) == 0, "P6 header");
        check(bytes.size() == std::string("P6\n2 1\n255\n").size() + 6,
              "P6 payload is width*height*3 bytes");
        check(static_cast<unsigned char>(bytes[bytes.size() - 6]) == 255 &&
              static_cast<unsigned char>(bytes[bytes.size() - 1]) == 255 &&
              static_cast<unsigned char>(bytes[bytes.size() - 2]) == 128,
              "P6 payload bytes in order");
        std::ostringstream txt;
        write_ppm(txt, frame, 2, 1, false);
        check(txt.str() == "P3\n2 1\n255\n255 0 0\n0 128 255\n", "P3 text output");
    }

    // CLI parsing
    {
        char a0[] = "raytracer";
        char* argv[] = {a0};
        Options o = parse_args(1, argv);
        check(o.width == 640 && o.samples == 32 && o.output == "render.ppm",
              "CLI defaults");
        check(o.threads == 0 && !o.binary, "CLI threads/binary defaults");
    }
    {
        char a0[] = "raytracer"; char a1[] = "--threads"; char a2[] = "4";
        char a3[] = "--binary";
        char* argv[] = {a0, a1, a2, a3};
        Options o = parse_args(4, argv);
        check(o.threads == 4 && o.binary, "CLI --threads/--binary");
    }
    {
        char a0[] = "raytracer"; char a1[] = "--threads"; char a2[] = "-1";
        char* argv[] = {a0, a1, a2};
        bool threw = false;
        try { parse_args(3, argv); } catch (const std::runtime_error&) { threw = true; }
        check(threw, "CLI rejects threads -1");
    }
    {
        char a0[] = "raytracer"; char a1[] = "--width"; char a2[] = "320";
        char a3[] = "--samples"; char a4[] = "8";
        char a5[] = "--output"; char a6[] = "x.ppm";
        char a7[] = "--self-test";
        char* argv[] = {a0, a1, a2, a3, a4, a5, a6, a7};
        Options o = parse_args(8, argv);
        check(o.width == 320 && o.samples == 8 && o.output == "x.ppm" &&
              o.self_test, "CLI custom values");
    }
    {
        char a0[] = "raytracer"; char a1[] = "--width"; char a2[] = "0";
        char* argv[] = {a0, a1, a2};
        bool threw = false;
        try { parse_args(3, argv); } catch (const std::runtime_error&) { threw = true; }
        check(threw, "CLI rejects width 0");
    }
    {
        char a0[] = "raytracer"; char a1[] = "--bogus";
        char* argv[] = {a0, a1};
        bool threw = false;
        try { parse_args(2, argv); } catch (const std::runtime_error&) { threw = true; }
        check(threw, "CLI rejects unknown flag");
    }

    if (failures == 0) {
        std::cout << "Self-test passed: " << checks << "/" << checks
                  << " checks OK\n";
        return 0;
    }
    std::cerr << "Self-test FAILED: " << failures << " of " << checks
              << " checks failed\n";
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        Options opt = parse_args(argc, argv);
        if (opt.help) {
            print_help();
            return 0;
        }
        if (opt.self_test) return run_self_test();
        return render(opt);
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 2;
    }
}
