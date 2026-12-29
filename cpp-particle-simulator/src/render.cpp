#include "render.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace nebula {
namespace {

Rgb lerp(Rgb a, Rgb b, double t) {
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

std::uint8_t tonemap(double v) {
    // Soft shoulder so additive glow rolls off instead of clipping flat.
    const double mapped = 1.0 - std::exp(-std::max(0.0, v) * 1.6);
    const double gamma = std::pow(mapped, 1.0 / 1.35);
    return static_cast<std::uint8_t>(std::clamp(gamma, 0.0, 1.0) * 255.0 + 0.5);
}

std::string hexColor(Rgb c, double alpha) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), "rgb(%d,%d,%d)",
                  static_cast<int>(std::clamp(c.r, 0.0, 1.0) * 255),
                  static_cast<int>(std::clamp(c.g, 0.0, 1.0) * 255),
                  static_cast<int>(std::clamp(c.b, 0.0, 1.0) * 255));
    (void)alpha;
    return buf;
}

}  // namespace

Rgb nebulaColor(double hue, double brightness) {
    // Stops along the ramp. hue wraps, so fireworks families stay coherent.
    static const Rgb kStops[] = {
        {0.45, 0.15, 1.00},  // violet
        {1.00, 0.20, 0.85},  // magenta
        {0.15, 0.85, 1.00},  // cyan
        {0.85, 0.95, 1.00},  // near-white core
    };
    double h = hue - std::floor(hue);
    const double scaled = h * 3.0;
    const int idx = std::min(2, static_cast<int>(scaled));
    Rgb c = lerp(kStops[idx], kStops[idx + 1], scaled - idx);
    return {c.r * brightness, c.g * brightness, c.b * brightness};
}

Framebuffer::Framebuffer(int width, int height)
    : width_(width), height_(height),
      pixels_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {}

void Framebuffer::clearNebulaBackground() {
    // Vertical gradient: deep violet floor to dark blue-violet sky,
    // plus a soft central glow and deterministic pin-prick stars.
    for (int y = 0; y < height_; ++y) {
        const double v = height_ > 1 ? static_cast<double>(y) / (height_ - 1) : 0.0;
        for (int x = 0; x < width_; ++x) {
            const double u = width_ > 1 ? static_cast<double>(x) / (width_ - 1) : 0.0;
            Rgb c = lerp({0.030, 0.008, 0.075}, {0.008, 0.020, 0.070}, v);
            const double dx = u - 0.5, dy = v - 0.45;
            const double glow = std::exp(-(dx * dx + dy * dy) * 5.0) * 0.05;
            c.r += glow * 0.7;
            c.b += glow;
            // Hash-based stars: stable between frames, no RNG state.
            std::uint64_t h = static_cast<std::uint64_t>(x * 374761393 + y * 668265263);
            h = (h ^ (h >> 13)) * 1274126177ULL;
            if ((h >> 24) % 1400 == 0) {
                const double tw = 0.10 + 0.12 * static_cast<double>((h >> 8) & 0xff) / 255.0;
                c.r += tw; c.g += tw; c.b += tw * 1.2;
            }
            pixels_[static_cast<std::size_t>(y) * width_ + x] = c;
        }
    }
}

void Framebuffer::splat(double px, double py, double radius, Rgb color) {
    const int r = std::max(1, static_cast<int>(std::ceil(radius)));
    const int cx = static_cast<int>(std::round(px));
    const int cy = static_cast<int>(std::round(py));
    const double sigma = std::max(0.6, radius * 0.55);
    for (int y = cy - r; y <= cy + r; ++y) {
        if (y < 0 || y >= height_) continue;
        for (int x = cx - r; x <= cx + r; ++x) {
            if (x < 0 || x >= width_) continue;
            const double dx = x - px, dy = y - py;
            const double falloff = std::exp(-(dx * dx + dy * dy) / (2.0 * sigma * sigma));
            Rgb& p = pixels_[static_cast<std::size_t>(y) * width_ + x];
            p.r += color.r * falloff;
            p.g += color.g * falloff;
            p.b += color.b * falloff;
        }
    }
}

std::vector<std::uint8_t> Framebuffer::toRgb8() const {
    std::vector<std::uint8_t> out(pixels_.size() * 3);
    for (std::size_t i = 0; i < pixels_.size(); ++i) {
        out[i * 3 + 0] = tonemap(pixels_[i].r);
        out[i * 3 + 1] = tonemap(pixels_[i].g);
        out[i * 3 + 2] = tonemap(pixels_[i].b);
    }
    return out;
}

double Framebuffer::litFraction() const {
    if (pixels_.empty()) return 0.0;
    std::size_t lit = 0;
    for (const auto& p : pixels_) {
        if (p.r + p.g + p.b > 0.45) ++lit;  // clearly above background+stars
    }
    return static_cast<double>(lit) / static_cast<double>(pixels_.size());
}

Framebuffer renderFrame(const Simulation& sim, int width, int height) {
    Framebuffer fb(width, height);
    fb.clearNebulaBackground();
    const Config& cfg = sim.config();
    const double scale = std::min(width / cfg.width, height / cfg.height);
    auto toPx = [&](Vec2 pos, double& px, double& py) {
        px = pos.x / cfg.width * (width - 1);
        py = (1.0 - pos.y / cfg.height) * (height - 1);  // flip: world y is up
    };

    for (const auto& p : sim.particles()) {
        const double lifeFrac = p.maxLife > 0 ? std::clamp(p.life / p.maxLife, 0.0, 1.0) : 0.0;
        const double fade = std::min(1.0, lifeFrac * 3.0);  // fade only near death
        // Trail: older points dimmer and smaller.
        const std::size_t n = p.trail.size();
        for (std::size_t i = 0; i < n; ++i) {
            const double t = n > 1 ? static_cast<double>(i) / (n - 1) : 1.0;
            double px, py;
            toPx(p.trail[i], px, py);
            fb.splat(px, py, std::max(0.7, p.size * scale * 0.10 * (0.4 + 0.6 * t)),
                     nebulaColor(p.hue, 0.16 * t * t * fade));
        }
        double px, py;
        toPx(p.pos, px, py);
        fb.splat(px, py, std::max(1.0, p.size * scale * 0.16),
                 nebulaColor(p.hue, 0.85 * fade));
        // Hot white core.
        fb.splat(px, py, std::max(0.6, p.size * scale * 0.05),
                 {0.55 * fade, 0.55 * fade, 0.60 * fade});
    }
    return fb;
}

bool writePpm(const std::string& path, const Framebuffer& fb, std::string& error) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        error = "cannot open '" + path + "' for writing";
        return false;
    }
    out << "P6\n" << fb.width() << ' ' << fb.height() << "\n255\n";
    const auto rgb = fb.toRgb8();
    out.write(reinterpret_cast<const char*>(rgb.data()),
              static_cast<std::streamsize>(rgb.size()));
    if (!out) {
        error = "failed while writing '" + path + "'";
        return false;
    }
    return true;
}

bool writeSvg(const std::string& path, const Simulation& sim, int width, int height,
              std::string& error) {
    std::ofstream out(path);
    if (!out) {
        error = "cannot open '" + path + "' for writing";
        return false;
    }
    const Config& cfg = sim.config();
    out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << width
        << "\" height=\"" << height << "\" viewBox=\"0 0 " << width << ' ' << height
        << "\">\n";
    out << "<defs><linearGradient id=\"bg\" x1=\"0\" y1=\"1\" x2=\"0\" y2=\"0\">"
           "<stop offset=\"0\" stop-color=\"#15042e\"/>"
           "<stop offset=\"1\" stop-color=\"#04102e\"/></linearGradient>"
           "<radialGradient id=\"glow\"><stop offset=\"0\" stop-color=\"#7b2ff7\" "
           "stop-opacity=\"0.35\"/><stop offset=\"1\" stop-color=\"#7b2ff7\" "
           "stop-opacity=\"0\"/></radialGradient></defs>\n";
    out << "<rect width=\"" << width << "\" height=\"" << height
        << "\" fill=\"url(#bg)\"/>\n";
    out << "<ellipse cx=\"" << width / 2 << "\" cy=\"" << height * 0.55 << "\" rx=\""
        << width * 0.45 << "\" ry=\"" << height * 0.45 << "\" fill=\"url(#glow)\"/>\n";

    auto sx = [&](double wx) { return wx / cfg.width * width; };
    auto sy = [&](double wy) { return (1.0 - wy / cfg.height) * height; };
    char buf[512];
    for (const auto& p : sim.particles()) {
        const double lifeFrac =
            p.maxLife > 0 ? std::clamp(p.life / p.maxLife, 0.0, 1.0) : 0.0;
        const double fade = std::min(1.0, lifeFrac * 3.0);
        if (p.trail.size() > 1) {
            out << "<polyline fill=\"none\" stroke=\""
                << hexColor(nebulaColor(p.hue, 1.0), fade)
                << "\" stroke-opacity=\"" << 0.35 * fade << "\" stroke-width=\""
                << std::max(0.6, p.size) << "\" points=\"";
            for (const auto& t : p.trail) {
                std::snprintf(buf, sizeof(buf), "%.1f,%.1f ", sx(t.x), sy(t.y));
                out << buf;
            }
            out << "\"/>\n";
        }
        std::snprintf(buf, sizeof(buf),
                      "<circle cx=\"%.1f\" cy=\"%.1f\" r=\"%.2f\" fill=\"%s\" "
                      "fill-opacity=\"%.2f\"/>\n",
                      sx(p.pos.x), sy(p.pos.y), std::max(0.8, p.size * 1.7),
                      hexColor(nebulaColor(p.hue, 1.0), fade).c_str(), 0.9 * fade);
        out << buf;
    }
    out << "</svg>\n";
    if (!out) {
        error = "failed while writing '" + path + "'";
        return false;
    }
    return true;
}

std::string renderAscii(const Simulation& sim, int cols, int rows, bool color) {
    std::vector<double> density(static_cast<std::size_t>(cols) * rows, 0.0);
    std::vector<double> hueSum(density.size(), 0.0);
    const Config& cfg = sim.config();
    auto add = [&](Vec2 pos, double weight, double hue) {
        const int cx = std::clamp(
            static_cast<int>(pos.x / cfg.width * cols), 0, cols - 1);
        const int cy = std::clamp(
            static_cast<int>((1.0 - pos.y / cfg.height) * rows), 0, rows - 1);
        const std::size_t idx = static_cast<std::size_t>(cy) * cols + cx;
        density[idx] += weight;
        hueSum[idx] += hue * weight;
    };
    for (const auto& p : sim.particles()) {
        for (std::size_t i = 0; i < p.trail.size(); ++i) {
            add(p.trail[i], 0.05, p.hue);
        }
        add(p.pos, 1.0, p.hue);
    }

    static const char kRamp[] = " .:-=+*#%@";
    constexpr int kLevels = 10;
    std::ostringstream out;
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            const std::size_t idx = static_cast<std::size_t>(y) * cols + x;
            const double d = density[idx];
            const int level = std::clamp(
                static_cast<int>(std::sqrt(d) * 2.0), 0, kLevels - 1);
            const char ch = kRamp[level];
            if (color && level > 0) {
                const double hue = d > 0 ? hueSum[idx] / d : 0.0;
                // violet (35) for low hue, magenta (95), cyan (36) for high.
                const char* code = hue < 0.33 ? "\033[35m" : (hue < 0.66 ? "\033[95m" : "\033[36m");
                out << code << ch << "\033[0m";
            } else {
                out << ch;
            }
        }
        out << '\n';
    }
    return out.str();
}

}  // namespace nebula
