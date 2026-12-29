#pragma once

// Headless renderers: PPM (binary P6), SVG, and terminal ASCII.
// All draw the same simulation state; no window, no GPU, no dependencies.

#include <cstdint>
#include <string>
#include <vector>

#include "simulation.hpp"

namespace nebula {

struct Rgb {
    double r = 0.0, g = 0.0, b = 0.0;  // linear-ish, 0..1 before tonemap
};

// Nebula ramp: deep violet -> magenta -> cyan -> near-white.
Rgb nebulaColor(double hue, double brightness);

// Float framebuffer with additive splatting, tonemapped on output.
class Framebuffer {
public:
    Framebuffer(int width, int height);
    int width() const { return width_; }
    int height() const { return height_; }
    void clearNebulaBackground();
    void splat(double px, double py, double radius, Rgb color);
    // 8-bit RGB, row-major, top row first.
    std::vector<std::uint8_t> toRgb8() const;
    // Fraction of pixels clearly above the background (non-blank check).
    double litFraction() const;

private:
    int width_;
    int height_;
    std::vector<Rgb> pixels_;
};

Framebuffer renderFrame(const Simulation& sim, int width, int height);
bool writePpm(const std::string& path, const Framebuffer& fb, std::string& error);
bool writeSvg(const std::string& path, const Simulation& sim, int width, int height,
              std::string& error);
// Density-mapped ASCII. `color` adds ANSI violet/cyan escapes per cell.
std::string renderAscii(const Simulation& sim, int cols, int rows, bool color);

}  // namespace nebula
