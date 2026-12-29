// Nebula Particle Simulator — CLI entry point and --self-test suite.
// Pure C++17, zero dependencies. See README.md for usage.

#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

#include "render.hpp"
#include "simulation.hpp"

namespace {

using nebula::Config;
using nebula::Particle;
using nebula::Preset;
using nebula::Simulation;

constexpr const char* kVersion = "1.0.0";

struct Options {
    Preset preset = Preset::Fountain;
    std::uint64_t seed = 42;
    std::size_t particles = 2200;
    int steps = 240;            // warm-up steps before the first frame
    double dt = 1.0 / 60.0;
    int width = 960;
    int height = 540;
    int frames = 1;
    int stepsPerFrame = 2;
    std::string out;            // single PPM path
    std::string outDir;         // frame-sequence directory
    std::string svg;            // SVG path
    bool ascii = false;
    bool color = false;
    int asciiWidth = 100;
    int asciiHeight = 36;
    int animate = 0;            // ASCII animation frame count
    bool selfTest = false;
    // Optional physics overrides (-1 sentinel via flags below).
    bool hasGravity = false, hasDrag = false, hasRestitution = false;
    bool hasTrail = false;
    double gravity = 0.0, drag = 0.0, restitution = 0.0;
    std::size_t trail = 0;
};

void printHelp() {
    std::cout
        << "Nebula Particle Simulator " << kVersion
        << " — pure C++17, zero dependencies\n\n"
        << "Usage: particle-sim [options]\n\n"
        << "Presets & physics:\n"
        << "  --preset NAME       fountain | fireworks | galaxy   (default fountain)\n"
        << "  --seed N            RNG seed; same seed = same run  (default 42)\n"
        << "  --particles N       particle budget / cap           (default 2200)\n"
        << "  --steps N           warm-up steps before frame 1    (default 240)\n"
        << "  --dt SECONDS        timestep                        (default 1/60)\n"
        << "  --gravity G         override gravity (y accel, e.g. -22)\n"
        << "  --drag D            override drag coefficient\n"
        << "  --restitution R     override bounce restitution 0..1\n"
        << "  --trail N           trail points kept per particle\n\n"
        << "Output (default: ASCII preview):\n"
        << "  --out FILE.ppm      render one PPM image\n"
        << "  --frames N --out-dir DIR\n"
        << "                      render N PPM frames (frame_0000.ppm, ...)\n"
        << "  --steps-per-frame N sim steps between frames        (default 2)\n"
        << "  --width N --height N  image size                    (default 960x540)\n"
        << "  --svg FILE.svg      render one SVG image\n"
        << "  --ascii             terminal ASCII frame\n"
        << "  --ascii-width N --ascii-height N                    (default 100x36)\n"
        << "  --color             ANSI violet/magenta/cyan ASCII\n"
        << "  --animate N         play N ASCII frames in the terminal\n\n"
        << "  --self-test         run physics/render assertions, exit 0 on pass\n"
        << "  --help, --version\n\n"
        << "Examples:\n"
        << "  ./particle-sim --preset fireworks --out out/fireworks.ppm\n"
        << "  ./particle-sim --preset galaxy --seed 7 --ascii --color\n"
        << "  ./particle-sim --frames 120 --out-dir out/frames\n";
}

bool parseU64(const std::string& s, std::uint64_t& out) {
    if (s.empty() || s[0] == '-' || s[0] == '+') return false;
    try {
        std::size_t used = 0;
        out = std::stoull(s, &used);
        return used == s.size();
    } catch (...) {
        return false;
    }
}

bool parseInt(const std::string& s, long long lo, long long hi, long long& out) {
    try {
        std::size_t used = 0;
        out = std::stoll(s, &used);
        return used == s.size() && out >= lo && out <= hi;
    } catch (...) {
        return false;
    }
}

bool parseDouble(const std::string& s, double lo, double hi, double& out) {
    try {
        std::size_t used = 0;
        out = std::stod(s, &used);
        return used == s.size() && std::isfinite(out) && out >= lo && out <= hi;
    } catch (...) {
        return false;
    }
}

// Returns 0 ok, 2 on error (message printed), 1 if help/version printed.
int parseArgs(int argc, char** argv, Options& o) {
    auto fail = [](const std::string& msg) {
        std::cerr << "error: " << msg << "\nTry --help.\n";
        return 2;
    };
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        std::string value;
        bool hasInline = false;
        const auto eq = arg.find('=');
        if (eq != std::string::npos && arg.rfind("--", 0) == 0) {
            value = arg.substr(eq + 1);
            arg = arg.substr(0, eq);
            hasInline = true;
        }
        auto needValue = [&](std::string& v) -> bool {
            if (hasInline) { v = value; return true; }
            if (i + 1 >= argc) return false;
            v = argv[++i];
            return true;
        };
        std::string v;
        long long iv = 0;
        double dv = 0.0;

        if (arg == "--help" || arg == "-h" || arg == "--version" ||
            arg == "--self-test" || arg == "--ascii" || arg == "--color") {
            if (hasInline) return fail(arg + " does not take a value");
            if (arg == "--help" || arg == "-h") { printHelp(); return 1; }
            if (arg == "--version") { std::cout << kVersion << "\n"; return 1; }
            if (arg == "--self-test") o.selfTest = true;
            if (arg == "--ascii") o.ascii = true;
            if (arg == "--color") o.color = true;
            continue;
        }

        if (arg == "--preset") {
            if (!needValue(v)) return fail("--preset needs a value");
            if (!nebula::parsePreset(v, o.preset))
                return fail("unknown preset '" + v + "' (fountain|fireworks|galaxy)");
        } else if (arg == "--seed") {
            if (!needValue(v) || !parseU64(v, o.seed))
                return fail("--seed needs a non-negative integer");
        } else if (arg == "--particles") {
            if (!needValue(v) || !parseInt(v, 1, 100000, iv))
                return fail("--particles needs an integer in 1..100000");
            o.particles = static_cast<std::size_t>(iv);
        } else if (arg == "--steps") {
            if (!needValue(v) || !parseInt(v, 0, 100000, iv))
                return fail("--steps needs an integer in 0..100000");
            o.steps = static_cast<int>(iv);
        } else if (arg == "--dt") {
            if (!needValue(v) || !parseDouble(v, 0.0001, 0.1, dv))
                return fail("--dt needs a number in 0.0001..0.1");
            o.dt = dv;
        } else if (arg == "--gravity") {
            if (!needValue(v) || !parseDouble(v, -200.0, 200.0, dv))
                return fail("--gravity needs a number in -200..200");
            o.gravity = dv; o.hasGravity = true;
        } else if (arg == "--drag") {
            if (!needValue(v) || !parseDouble(v, 0.0, 10.0, dv))
                return fail("--drag needs a number in 0..10");
            o.drag = dv; o.hasDrag = true;
        } else if (arg == "--restitution") {
            if (!needValue(v) || !parseDouble(v, 0.0, 1.0, dv))
                return fail("--restitution needs a number in 0..1");
            o.restitution = dv; o.hasRestitution = true;
        } else if (arg == "--trail") {
            if (!needValue(v) || !parseInt(v, 0, 200, iv))
                return fail("--trail needs an integer in 0..200");
            o.trail = static_cast<std::size_t>(iv); o.hasTrail = true;
        } else if (arg == "--width") {
            if (!needValue(v) || !parseInt(v, 16, 7680, iv))
                return fail("--width needs an integer in 16..7680");
            o.width = static_cast<int>(iv);
        } else if (arg == "--height") {
            if (!needValue(v) || !parseInt(v, 16, 4320, iv))
                return fail("--height needs an integer in 16..4320");
            o.height = static_cast<int>(iv);
        } else if (arg == "--frames") {
            if (!needValue(v) || !parseInt(v, 1, 10000, iv))
                return fail("--frames needs an integer in 1..10000");
            o.frames = static_cast<int>(iv);
        } else if (arg == "--steps-per-frame") {
            if (!needValue(v) || !parseInt(v, 1, 1000, iv))
                return fail("--steps-per-frame needs an integer in 1..1000");
            o.stepsPerFrame = static_cast<int>(iv);
        } else if (arg == "--out") {
            if (!needValue(v) || v.empty()) return fail("--out needs a file path");
            o.out = v;
        } else if (arg == "--out-dir") {
            if (!needValue(v) || v.empty()) return fail("--out-dir needs a directory");
            o.outDir = v;
        } else if (arg == "--svg") {
            if (!needValue(v) || v.empty()) return fail("--svg needs a file path");
            o.svg = v;
        } else if (arg == "--ascii-width") {
            if (!needValue(v) || !parseInt(v, 10, 400, iv))
                return fail("--ascii-width needs an integer in 10..400");
            o.asciiWidth = static_cast<int>(iv);
        } else if (arg == "--ascii-height") {
            if (!needValue(v) || !parseInt(v, 5, 200, iv))
                return fail("--ascii-height needs an integer in 5..200");
            o.asciiHeight = static_cast<int>(iv);
        } else if (arg == "--animate") {
            if (!needValue(v) || !parseInt(v, 1, 100000, iv))
                return fail("--animate needs an integer in 1..100000");
            o.animate = static_cast<int>(iv);
        } else {
            return fail("unknown option '" + arg + "'");
        }
    }
    if (o.frames > 1 && o.outDir.empty())
        return fail("--frames > 1 needs --out-dir DIR");
    return 0;
}

bool ensureParentDir(const std::string& path, std::string& error) {
    std::error_code ec;
    const auto parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, ec);
    if (ec) {
        error = "cannot create directory '" + parent.string() + "'";
        return false;
    }
    return true;
}

void printStats(const Options& o, const Simulation& sim, bool toStderr) {
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "preset=%s seed=%llu alive=%zu spawned=%zu t=%.2fs checksum=%016llx\n",
                  nebula::presetName(o.preset),
                  static_cast<unsigned long long>(o.seed),
                  sim.particles().size(), sim.totalSpawned(), sim.time(),
                  static_cast<unsigned long long>(sim.checksum()));
    (toStderr ? std::cerr : std::cout) << buf;
}

// ------------------------------- self-test -------------------------------

int g_failures = 0;
int g_checks = 0;

void check(bool ok, const std::string& name) {
    ++g_checks;
    std::cout << (ok ? "  ok   " : "  FAIL ") << name << "\n";
    if (!ok) ++g_failures;
}

bool near(double a, double b, double tol) { return std::abs(a - b) <= tol; }

int runSelfTest() {
    std::cout << "Nebula Particle Simulator self-test\n";

    // RNG determinism + range.
    {
        nebula::Rng a(42), b(42), c(43);
        bool same = true, inRange = true, differs = false;
        for (int i = 0; i < 10000; ++i) {
            const double x = a.uniform(), y = b.uniform(), z = c.uniform();
            if (x != y) same = false;
            if (x < 0.0 || x >= 1.0) inRange = false;
            if (x != z) differs = true;
        }
        check(same, "rng: same seed -> identical stream");
        check(inRange, "rng: uniform() stays in [0,1)");
        check(differs, "rng: different seed -> different stream");
    }

    // Free-fall energy conservation (no drag, no bounce reached).
    {
        Config cfg;
        cfg.gravity = -22.0; cfg.drag = 0.0; cfg.restitution = 1.0;
        cfg.trailLength = 0;
        Simulation sim(cfg, 1);
        Particle p; p.pos = {50, 55}; p.vel = {3, 0}; p.life = 100; p.maxLife = 100;
        sim.addParticle(p);
        const double e0 = sim.totalEnergy();
        for (int i = 0; i < 1000; ++i) sim.step(0.001);
        const double e1 = sim.totalEnergy();
        check(near(e1, e0, e0 * 0.01), "energy: free fall conserves KE+PE within 1%");
        check(sim.particles().size() == 1, "energy: particle survives free fall");
    }

    // Elastic bounce: restitution 1 keeps energy (within clamp loss),
    // restitution 0.5 halves rebound speed, floor friction slows x.
    {
        Config cfg;
        cfg.gravity = 0.0; cfg.drag = 0.0; cfg.restitution = 0.5;
        cfg.floorFriction = 0.8; cfg.trailLength = 0;
        Simulation sim(cfg, 1);
        Particle p; p.pos = {50, 0.05}; p.vel = {10, -10}; p.life = 100; p.maxLife = 100;
        sim.addParticle(p);
        sim.step(0.01);
        const Particle& q = sim.particles()[0];
        check(q.pos.y >= 0.0, "collision: floor clamps position inside bounds");
        check(near(q.vel.y, 5.0, 1e-9), "collision: rebound vy = restitution * impact vy");
        check(near(q.vel.x, 8.0, 1e-9), "collision: floor friction scales vx");
    }
    {
        Config cfg;
        cfg.gravity = -22.0; cfg.drag = 0.0; cfg.restitution = 1.0;
        cfg.floorFriction = 1.0; cfg.trailLength = 0;
        Simulation sim(cfg, 1);
        Particle p; p.pos = {50, 20}; p.vel = {0, 0}; p.life = 100; p.maxLife = 100;
        sim.addParticle(p);
        const double e0 = sim.totalEnergy();
        for (int i = 0; i < 8000; ++i) sim.step(0.0005);  // 4 s, several bounces
        const double e1 = sim.totalEnergy();
        check(e1 <= e0 * 1.001 && e1 >= e0 * 0.92,
              "energy: elastic bounces neither gain nor bleed much energy");
        check(sim.allInsideBounds(), "bounds: bouncing particle never escapes");
    }

    // Emitter rate, cap, death.
    {
        Config cfg;
        cfg.gravity = 0.0; cfg.maxParticles = 100000; cfg.trailLength = 4;
        Simulation sim(cfg, 7);
        nebula::Emitter e;
        e.pos = {50, 30}; e.rate = 100.0; e.lifeMin = e.lifeMax = 10.0;
        sim.addEmitter(e);
        for (int i = 0; i < 200; ++i) sim.step(0.01);  // 2 s -> 200 particles
        check(sim.particles().size() == 200, "emitter: rate * time = spawned count");
        check(!sim.particles().empty() &&
                  sim.particles()[0].trail.size() <= cfg.trailLength,
              "trails: history capped at trailLength");
    }
    {
        Config cfg;
        cfg.maxParticles = 50; cfg.trailLength = 0;
        Simulation sim(cfg, 7);
        nebula::Emitter e;
        e.pos = {50, 30}; e.rate = 10000.0; e.lifeMin = e.lifeMax = 10.0;
        sim.addEmitter(e);
        for (int i = 0; i < 100; ++i) sim.step(0.01);
        check(sim.particles().size() <= 50, "count: maxParticles cap is enforced");
    }
    {
        Config cfg; cfg.trailLength = 0;
        Simulation sim(cfg, 7);
        Particle p; p.pos = {50, 30}; p.life = 0.05; p.maxLife = 0.05;
        sim.addParticle(p);
        for (int i = 0; i < 20; ++i) sim.step(0.01);
        check(sim.particles().empty(), "count: dead particles are removed");
    }

    // Every preset: finite, in bounds, populated, deterministic.
    for (Preset preset : {Preset::Fountain, Preset::Fireworks, Preset::Galaxy}) {
        const std::string name = nebula::presetName(preset);
        Simulation a = Simulation::makePreset(preset, 42, 1500);
        Simulation b = Simulation::makePreset(preset, 42, 1500);
        Simulation c = Simulation::makePreset(preset, 99, 1500);
        bool boundsOk = true, finiteOk = true;
        for (int i = 0; i < 600; ++i) {  // 10 simulated seconds
            a.step(1.0 / 60.0); b.step(1.0 / 60.0); c.step(1.0 / 60.0);
            boundsOk = boundsOk && a.allInsideBounds();
            finiteOk = finiteOk && a.allFinite();
        }
        check(boundsOk, name + ": all particles stay in bounds for 10s");
        check(finiteOk, name + ": no NaN/inf positions or velocities");
        check(!a.particles().empty(), name + ": still populated after 10s");
        check(a.particles().size() <= 1500, name + ": respects particle budget");
        check(a.checksum() == b.checksum(),
              name + ": same seed -> identical checksum (determinism)");
        check(a.checksum() != c.checksum(),
              name + ": different seed -> different checksum");
    }

    // Galaxy really orbits: mean radius stays well away from collapse.
    {
        Simulation sim = Simulation::makePreset(Preset::Galaxy, 42, 800);
        check(sim.particles().size() == 800, "galaxy: disk seeded at full budget");
        for (int i = 0; i < 600; ++i) sim.step(1.0 / 60.0);
        double meanR = 0.0;
        for (const auto& p : sim.particles()) {
            const double dx = p.pos.x - 50.0, dy = p.pos.y - 30.0;
            meanR += std::sqrt(dx * dx + dy * dy);
        }
        meanR /= static_cast<double>(sim.particles().size());
        check(meanR > 4.0 && meanR < 45.0,
              "galaxy: mean orbital radius stays sane (no collapse/escape)");
    }

    // Positive (upward) gravity: PE sign must flip with gravity.
    {
        Config cfg;
        cfg.gravity = 22.0; cfg.drag = 0.0; cfg.restitution = 1.0;
        cfg.trailLength = 0;
        Simulation sim(cfg, 1);
        Particle p; p.pos = {50, 5}; p.vel = {3, 0}; p.life = 100; p.maxLife = 100;
        sim.addParticle(p);
        const double e0 = sim.totalEnergy();
        for (int i = 0; i < 1000; ++i) sim.step(0.001);  // rises, gains KE
        const double e1 = sim.totalEnergy();
        check(near(e1, e0, std::abs(e0) * 0.01),
              "energy: upward gravity conserves KE+PE within 1%");
    }

    // CLI: value-less flags reject --flag=value, plain form still works.
    {
        Options o;
        char prog[] = "particle-sim";
        char bad[] = "--color=false";
        char* badArgv[] = {prog, bad};
        check(parseArgs(2, badArgv, o) == 2,
              "cli: --color=false is rejected (flag takes no value)");
        char good[] = "--color";
        char* goodArgv[] = {prog, good};
        check(parseArgs(2, goodArgv, o) == 0 && o.color,
              "cli: plain --color still enables colour");
    }

    // Rendering: non-blank, right size, ASCII has ink.
    {
        Simulation sim = Simulation::makePreset(Preset::Fountain, 42, 2200);
        for (int i = 0; i < 240; ++i) sim.step(1.0 / 60.0);
        nebula::Framebuffer fb = nebula::renderFrame(sim, 320, 180);
        const auto rgb = fb.toRgb8();
        check(rgb.size() == 320u * 180u * 3u, "render: RGB buffer size = w*h*3");
        const double lit = fb.litFraction();
        check(lit > 0.001 && lit < 0.9,
              "render: frame is non-blank but not blown out");
        int distinct = 0;
        bool seen[256] = {};
        for (auto v : rgb) if (!seen[v]) { seen[v] = true; ++distinct; }
        check(distinct > 32, "render: frame has real colour gradation");
        const std::string ascii = nebula::renderAscii(sim, 80, 24, false);
        int lines = 0;
        bool ink = false;
        for (char ch : ascii) {
            if (ch == '\n') ++lines;
            if (ch == '*' || ch == '#' || ch == '%' || ch == '@') ink = true;
        }
        check(lines == 24, "ascii: exact row count");
        check(ink, "ascii: dense cells reach the top of the ramp");
        const nebula::Rgb violet = nebula::nebulaColor(0.0, 1.0);
        const nebula::Rgb cyan = nebula::nebulaColor(0.66, 1.0);
        check(violet.b > violet.g && cyan.g > cyan.r,
              "palette: ramp runs violet -> cyan");
    }

    std::cout << (g_failures == 0 ? "SELF-TEST PASSED" : "SELF-TEST FAILED")
              << " (" << (g_checks - g_failures) << "/" << g_checks << " checks)\n";
    return g_failures == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    Options o;
    const int parsed = parseArgs(argc, argv, o);
    if (parsed != 0) return parsed == 1 ? 0 : parsed;
    if (o.selfTest) return runSelfTest();

    Simulation sim = Simulation::makePreset(o.preset, o.seed, o.particles);
    if (o.hasGravity) sim.config().gravity = o.gravity;
    if (o.hasDrag) sim.config().drag = o.drag;
    if (o.hasRestitution) sim.config().restitution = o.restitution;
    if (o.hasTrail) sim.config().trailLength = o.trail;

    for (int i = 0; i < o.steps; ++i) sim.step(o.dt);

    const bool wantAscii = o.ascii ||
                           (o.out.empty() && o.svg.empty() && o.outDir.empty() &&
                            o.animate == 0);
    std::string error;

    // Every requested output runs: single PPM/SVG first (at the warm-up
    // state), then the frame sequence, then ASCII animation — combining
    // --animate/--out-dir with --out/--svg no longer skips anything.
    if (!o.out.empty()) {
        if (!ensureParentDir(o.out, error)) {
            std::cerr << "error: " << error << "\n";
            return 1;
        }
        nebula::Framebuffer fb = nebula::renderFrame(sim, o.width, o.height);
        if (!nebula::writePpm(o.out, fb, error)) {
            std::cerr << "error: " << error << "\n";
            return 1;
        }
        char buf[128];
        std::snprintf(buf, sizeof(buf), "wrote %s (%dx%d, %.2f%% lit)\n", o.out.c_str(),
                      o.width, o.height, fb.litFraction() * 100.0);
        std::cout << buf;
    }
    if (!o.svg.empty()) {
        if (!ensureParentDir(o.svg, error)) {
            std::cerr << "error: " << error << "\n";
            return 1;
        }
        if (!nebula::writeSvg(o.svg, sim, o.width, o.height, error)) {
            std::cerr << "error: " << error << "\n";
            return 1;
        }
        std::cout << "wrote " << o.svg << " (" << o.width << 'x' << o.height << ")\n";
    }

    if (o.animate > 0) {
        for (int f = 0; f < o.animate; ++f) {
            std::cout << "\033[H\033[2J"
                      << nebula::renderAscii(sim, o.asciiWidth, o.asciiHeight, o.color)
                      << std::flush;
            for (int s = 0; s < o.stepsPerFrame; ++s) sim.step(o.dt);
            std::this_thread::sleep_for(std::chrono::milliseconds(33));
        }
    }

    if (!o.outDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(o.outDir, ec);
        if (ec) {
            std::cerr << "error: cannot create directory '" << o.outDir << "'\n";
            return 1;
        }
        for (int f = 0; f < o.frames; ++f) {
            char name[64];
            std::snprintf(name, sizeof(name), "frame_%04d.ppm", f);
            const std::string path =
                (std::filesystem::path(o.outDir) / name).string();
            nebula::Framebuffer fb = nebula::renderFrame(sim, o.width, o.height);
            if (!nebula::writePpm(path, fb, error)) {
                std::cerr << "error: " << error << "\n";
                return 1;
            }
            if (f + 1 < o.frames)
                for (int s = 0; s < o.stepsPerFrame; ++s) sim.step(o.dt);
        }
        std::cout << "wrote " << o.frames << " frames to " << o.outDir << "/\n";
    }

    if (wantAscii) {
        std::cout << nebula::renderAscii(sim, o.asciiWidth, o.asciiHeight, o.color);
    }
    // Stats go to stderr when ASCII/animation owns stdout, else stdout.
    printStats(o, sim, wantAscii || o.animate > 0);
    return 0;
}
