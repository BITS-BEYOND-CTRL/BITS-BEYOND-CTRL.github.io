#pragma once

// Nebula particle simulation core — pure C++17, zero dependencies.
//
// World space: x in [0, width], y in [0, height], y pointing UP.
// Gravity is a signed y acceleration (negative pulls down).
// The renderer flips y when drawing, so physics stays textbook-shaped.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nebula {

// Deterministic RNG (splitmix64 seeding + xoshiro256** core).
// std::uniform_real_distribution is not required to be identical across
// standard libraries, so we roll our own: same seed => same run, everywhere.
class Rng {
public:
    explicit Rng(std::uint64_t seed = 42);
    std::uint64_t nextU64();
    double uniform();                    // [0, 1)
    double range(double lo, double hi);  // [lo, hi)
    double gaussian();                   // approx N(0,1), Box-Muller

private:
    std::uint64_t s_[4];
    bool hasSpare_ = false;
    double spare_ = 0.0;
};

struct Vec2 {
    double x = 0.0;
    double y = 0.0;
    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(double k) const { return {x * k, y * k}; }
    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    double length() const;
};

struct Particle {
    Vec2 pos;
    Vec2 vel;
    double life = 0.0;      // seconds remaining
    double maxLife = 1.0;   // seconds at birth (for fade-out)
    double size = 1.0;      // render radius scale
    double hue = 0.0;       // 0..1 along the violet -> magenta -> cyan ramp
    // Recent positions, oldest first. Capped by Config::trailLength.
    std::vector<Vec2> trail;
};

struct Emitter {
    Vec2 pos;
    double rate = 100.0;        // particles per second
    double direction = 1.5707963267948966;  // radians, pi/2 = straight up
    double spread = 0.3;        // radians, +/- around direction
    double speedMin = 18.0;
    double speedMax = 30.0;
    double lifeMin = 1.5;
    double lifeMax = 3.0;
    double sizeMin = 0.8;
    double sizeMax = 1.8;
    double hueMin = 0.0;
    double hueMax = 1.0;
    double accumulator = 0.0;   // fractional spawn debt
};

struct Config {
    double width = 100.0;
    double height = 60.0;
    double gravity = -22.0;     // y acceleration
    double drag = 0.0;          // exponential velocity damping, 1/s
    double restitution = 0.55;  // bounce energy kept, 0..1
    double floorFriction = 0.85;// horizontal velocity kept on floor bounce
    std::size_t maxParticles = 20000;
    std::size_t trailLength = 16;
    // Optional central attractor (galaxy preset). 0 disables it.
    double attractorStrength = 0.0;
    Vec2 attractorPos{50.0, 30.0};
    double attractorSoftening = 4.0;  // avoids the 1/r^2 singularity
    // Optional periodic radial bursts (fireworks preset). 0 disables.
    double burstInterval = 0.0;       // seconds between bursts
    int burstCount = 0;               // particles per burst
};

enum class Preset { Fountain, Fireworks, Galaxy };

bool parsePreset(const std::string& name, Preset& out);
const char* presetName(Preset p);

class Simulation {
public:
    Simulation(Config config, std::uint64_t seed);

    // Build one of the named presets. `particleBudget` scales emitter
    // rates / burst sizes so --particles actually controls density.
    static Simulation makePreset(Preset preset, std::uint64_t seed,
                                 std::size_t particleBudget);

    void addEmitter(const Emitter& e) { emitters_.push_back(e); }
    void addParticle(const Particle& p);
    void step(double dt);

    const std::vector<Particle>& particles() const { return particles_; }
    const Config& config() const { return config_; }
    Config& config() { return config_; }
    double time() const { return time_; }
    std::size_t totalSpawned() const { return totalSpawned_; }

    // Sum of 0.5*v^2 + |g|*y over all particles (unit mass).
    double totalEnergy() const;
    bool allFinite() const;
    bool allInsideBounds() const;
    // FNV-1a hash of quantised positions/velocities: determinism check.
    std::uint64_t checksum() const;

private:
    void spawnFromEmitter(Emitter& e, double dt);
    void spawnBurst();
    void spawnGalaxyDisk(std::size_t count);
    Particle makeParticle(Vec2 pos, Vec2 vel, double life, double size, double hue);

    Config config_;
    Rng rng_;
    std::vector<Particle> particles_;
    std::vector<Emitter> emitters_;
    double time_ = 0.0;
    double burstTimer_ = 0.0;
    std::size_t totalSpawned_ = 0;
};

}  // namespace nebula
