#include "simulation.hpp"

#include <algorithm>
#include <cmath>

namespace nebula {
namespace {
constexpr double kPi = 3.14159265358979323846;

std::uint64_t splitmix64(std::uint64_t& state) {
    std::uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

std::uint64_t rotl(std::uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
}  // namespace

Rng::Rng(std::uint64_t seed) {
    std::uint64_t state = seed;
    for (auto& s : s_) s = splitmix64(state);
}

std::uint64_t Rng::nextU64() {
    const std::uint64_t result = rotl(s_[1] * 5, 7) * 9;
    const std::uint64_t t = s_[1] << 17;
    s_[2] ^= s_[0];
    s_[3] ^= s_[1];
    s_[1] ^= s_[2];
    s_[0] ^= s_[3];
    s_[2] ^= t;
    s_[3] = rotl(s_[3], 45);
    return result;
}

double Rng::uniform() {
    // Top 53 bits -> [0, 1) with full double mantissa precision.
    return static_cast<double>(nextU64() >> 11) * (1.0 / 9007199254740992.0);
}

double Rng::range(double lo, double hi) { return lo + (hi - lo) * uniform(); }

double Rng::gaussian() {
    if (hasSpare_) {
        hasSpare_ = false;
        return spare_;
    }
    double u = 0.0;
    do {
        u = uniform();
    } while (u <= 1e-12);
    const double v = uniform();
    const double r = std::sqrt(-2.0 * std::log(u));
    spare_ = r * std::sin(2.0 * kPi * v);
    hasSpare_ = true;
    return r * std::cos(2.0 * kPi * v);
}

double Vec2::length() const { return std::sqrt(x * x + y * y); }

bool parsePreset(const std::string& name, Preset& out) {
    if (name == "fountain") { out = Preset::Fountain; return true; }
    if (name == "fireworks") { out = Preset::Fireworks; return true; }
    if (name == "galaxy") { out = Preset::Galaxy; return true; }
    return false;
}

const char* presetName(Preset p) {
    switch (p) {
        case Preset::Fountain: return "fountain";
        case Preset::Fireworks: return "fireworks";
        case Preset::Galaxy: return "galaxy";
    }
    return "unknown";
}

Simulation::Simulation(Config config, std::uint64_t seed)
    : config_(config), rng_(seed) {
    particles_.reserve(std::min<std::size_t>(config_.maxParticles, 8192));
}

Particle Simulation::makeParticle(Vec2 pos, Vec2 vel, double life, double size,
                                  double hue) {
    Particle p;
    p.pos = pos;
    p.vel = vel;
    p.life = life;
    p.maxLife = life;
    p.size = size;
    p.hue = hue;
    return p;
}

void Simulation::addParticle(const Particle& p) {
    if (particles_.size() >= config_.maxParticles) return;
    particles_.push_back(p);
    ++totalSpawned_;
}

Simulation Simulation::makePreset(Preset preset, std::uint64_t seed,
                                  std::size_t particleBudget) {
    Config cfg;
    cfg.maxParticles = std::max<std::size_t>(particleBudget, 1);

    switch (preset) {
        case Preset::Fountain: {
            cfg.gravity = -22.0;
            cfg.drag = 0.02;
            cfg.restitution = 0.55;
            cfg.trailLength = 14;
            Simulation sim(cfg, seed);
            Emitter e;
            e.pos = {cfg.width * 0.5, 1.0};
            // ~2.7 s average life: rate chosen so steady state ~= budget.
            e.rate = static_cast<double>(particleBudget) / 2.7;
            e.direction = kPi / 2.0;
            e.spread = 0.13;
            e.speedMin = 34.0;
            e.speedMax = 47.0;
            e.lifeMin = 2.0;
            e.lifeMax = 3.4;
            sim.addEmitter(e);
            return sim;
        }
        case Preset::Fireworks: {
            cfg.gravity = -11.0;
            cfg.drag = 0.35;
            cfg.restitution = 0.35;
            cfg.trailLength = 18;
            cfg.burstInterval = 0.85;
            // ~1.9 s average life, burst every 0.85 s.
            cfg.burstCount = static_cast<int>(
                std::max(10.0, static_cast<double>(particleBudget) * 0.85 / 1.9));
            Simulation sim(cfg, seed);
            return sim;
        }
        case Preset::Galaxy: {
            cfg.gravity = 0.0;
            cfg.drag = 0.0;
            cfg.restitution = 0.9;
            cfg.trailLength = 22;
            cfg.attractorStrength = 2600.0;
            cfg.attractorPos = {cfg.width * 0.5, cfg.height * 0.5};
            cfg.attractorSoftening = 6.0;
            Simulation sim(cfg, seed);
            sim.spawnGalaxyDisk(particleBudget);
            return sim;
        }
    }
    return Simulation(cfg, seed);
}

void Simulation::spawnGalaxyDisk(std::size_t count) {
    const Vec2 c = config_.attractorPos;
    for (std::size_t i = 0; i < count; ++i) {
        // Radius biased toward the core; two spiral arms via angle offset.
        const double r = 1.5 + 22.0 * std::pow(rng_.uniform(), 1.1);
        const double arm = (rng_.uniform() < 0.5) ? 0.0 : kPi;
        const double angle = arm + r * 0.07 + rng_.gaussian() * 0.38;
        Vec2 pos{c.x + r * std::cos(angle) * 1.22,
                 c.y + r * std::sin(angle) * 0.82};  // squashed disk
        // Circular-orbit speed for the softened attractor:
        // a = G*r/(r^2+s^2)^(3/2), v = sqrt(a*r). The mild squash makes
        // orbits slightly elliptical, which looks alive without escaping.
        const double s = config_.attractorSoftening;
        const double v = std::sqrt(config_.attractorStrength) * r /
                         std::pow(r * r + s * s, 0.75);
        Vec2 tangent{-std::sin(angle) * 0.82, std::cos(angle) * 1.22};
        Vec2 vel = tangent * (v * rng_.range(0.84, 1.10));
        const double life = rng_.range(20.0, 40.0);  // effectively immortal
        const double hue = std::clamp(1.0 - r / 28.0, 0.0, 1.0);  // cyan core
        addParticle(makeParticle(pos, vel, life, rng_.range(0.7, 1.6), hue));
    }
}

void Simulation::spawnFromEmitter(Emitter& e, double dt) {
    e.accumulator += e.rate * dt;
    while (e.accumulator >= 1.0) {
        e.accumulator -= 1.0;
        if (particles_.size() >= config_.maxParticles) {
            e.accumulator = 0.0;  // don't bank a huge debt while capped
            break;
        }
        const double angle = e.direction + rng_.gaussian() * e.spread;
        const double speed = rng_.range(e.speedMin, e.speedMax);
        Vec2 vel{std::cos(angle) * speed, std::sin(angle) * speed};
        Vec2 pos{e.pos.x + rng_.gaussian() * 0.4, e.pos.y};
        addParticle(makeParticle(pos, vel, rng_.range(e.lifeMin, e.lifeMax),
                                 rng_.range(e.sizeMin, e.sizeMax),
                                 rng_.range(e.hueMin, e.hueMax)));
    }
}

void Simulation::spawnBurst() {
    // Launch point in the upper half, one hue family per burst.
    Vec2 centre{rng_.range(config_.width * 0.15, config_.width * 0.85),
                rng_.range(config_.height * 0.55, config_.height * 0.92)};
    const double baseHue = rng_.uniform();
    const double ringSpeed = rng_.range(11.0, 17.0);
    for (int i = 0; i < config_.burstCount; ++i) {
        if (particles_.size() >= config_.maxParticles) break;
        const double angle = rng_.range(0.0, 2.0 * kPi);
        // Mix of a crisp ring and a filled sphere.
        const double speed = (i % 3 == 0) ? ringSpeed * rng_.range(0.95, 1.05)
                                          : ringSpeed * std::sqrt(rng_.uniform());
        Vec2 vel{std::cos(angle) * speed, std::sin(angle) * speed};
        const double hue = std::fmod(baseHue + rng_.gaussian() * 0.05 + 1.0, 1.0);
        addParticle(makeParticle(centre, vel, rng_.range(1.2, 2.6),
                                 rng_.range(0.8, 1.7), hue));
    }
}

void Simulation::step(double dt) {
    if (dt <= 0.0) return;
    time_ += dt;

    for (auto& e : emitters_) spawnFromEmitter(e, dt);

    if (config_.burstInterval > 0.0 && config_.burstCount > 0) {
        burstTimer_ -= dt;
        if (burstTimer_ <= 0.0) {
            spawnBurst();
            burstTimer_ += config_.burstInterval;
            if (burstTimer_ <= 0.0) burstTimer_ = config_.burstInterval;
        }
    }

    const double dragFactor = std::exp(-config_.drag * dt);
    const double w = config_.width;
    const double h = config_.height;

    for (auto& p : particles_) {
        // Forces.
        Vec2 accel{0.0, config_.gravity};
        if (config_.attractorStrength > 0.0) {
            Vec2 d = config_.attractorPos - p.pos;
            const double r2 = d.x * d.x + d.y * d.y;
            const double s = config_.attractorSoftening;
            const double denom = std::pow(r2 + s * s, 1.5);
            accel += d * (config_.attractorStrength / denom);
        }

        // Semi-implicit Euler: velocity first, then position.
        p.vel += accel * dt;
        p.vel = p.vel * dragFactor;
        p.pos += p.vel * dt;

        // Bounds collision: clamp inside, reflect with restitution.
        if (p.pos.x < 0.0) {
            p.pos.x = 0.0;
            p.vel.x = -p.vel.x * config_.restitution;
        } else if (p.pos.x > w) {
            p.pos.x = w;
            p.vel.x = -p.vel.x * config_.restitution;
        }
        if (p.pos.y < 0.0) {
            p.pos.y = 0.0;
            p.vel.y = -p.vel.y * config_.restitution;
            p.vel.x *= config_.floorFriction;
            // Kill micro-bounces so particles settle instead of jittering.
            if (std::abs(p.vel.y) < 0.6) p.vel.y = 0.0;
        } else if (p.pos.y > h) {
            p.pos.y = h;
            p.vel.y = -p.vel.y * config_.restitution;
        }

        // Trail history (oldest first, capped).
        if (config_.trailLength > 0) {
            p.trail.push_back(p.pos);
            if (p.trail.size() > config_.trailLength) {
                p.trail.erase(p.trail.begin(),
                              p.trail.begin() +
                                  static_cast<std::ptrdiff_t>(p.trail.size() -
                                                              config_.trailLength));
            }
        }

        p.life -= dt;
    }

    // Remove the dead (swap-with-last keeps this O(n)).
    for (std::size_t i = 0; i < particles_.size();) {
        if (particles_[i].life <= 0.0) {
            particles_[i] = std::move(particles_.back());
            particles_.pop_back();
        } else {
            ++i;
        }
    }
}

double Simulation::totalEnergy() const {
    // PE = -gravity * y: with the usual gravity < 0 this is +|g|*y, and it
    // keeps the correct sign when gravity points up (gravity > 0).
    double total = 0.0;
    for (const auto& p : particles_) {
        total += 0.5 * (p.vel.x * p.vel.x + p.vel.y * p.vel.y) -
                 config_.gravity * p.pos.y;
    }
    return total;
}

bool Simulation::allFinite() const {
    for (const auto& p : particles_) {
        if (!std::isfinite(p.pos.x) || !std::isfinite(p.pos.y) ||
            !std::isfinite(p.vel.x) || !std::isfinite(p.vel.y)) {
            return false;
        }
    }
    return true;
}

bool Simulation::allInsideBounds() const {
    for (const auto& p : particles_) {
        if (p.pos.x < 0.0 || p.pos.x > config_.width || p.pos.y < 0.0 ||
            p.pos.y > config_.height) {
            return false;
        }
    }
    return true;
}

std::uint64_t Simulation::checksum() const {
    std::uint64_t hash = 1469598103934665603ULL;  // FNV-1a offset basis
    auto mix = [&hash](std::int64_t v) {
        std::uint64_t u = static_cast<std::uint64_t>(v);
        for (int i = 0; i < 8; ++i) {
            hash ^= (u >> (i * 8)) & 0xffULL;
            hash *= 1099511628211ULL;  // FNV prime
        }
    };
    mix(static_cast<std::int64_t>(particles_.size()));
    for (const auto& p : particles_) {
        mix(static_cast<std::int64_t>(std::llround(p.pos.x * 1000.0)));
        mix(static_cast<std::int64_t>(std::llround(p.pos.y * 1000.0)));
        mix(static_cast<std::int64_t>(std::llround(p.vel.x * 1000.0)));
        mix(static_cast<std::int64_t>(std::llround(p.vel.y * 1000.0)));
    }
    return hash;
}

}  // namespace nebula
