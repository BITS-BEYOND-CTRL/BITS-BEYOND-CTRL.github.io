#pragma once

#include <limits>

class Interval {
public:
    double min, max;

    Interval() : min(+std::numeric_limits<double>::infinity()),
                 max(-std::numeric_limits<double>::infinity()) {}
    Interval(double min_, double max_) : min(min_), max(max_) {}

    double size() const { return max - min; }
    bool contains(double x) const { return min <= x && x <= max; }
    bool surrounds(double x) const { return min < x && x < max; }
    double clamp(double x) const {
        if (x < min) return min;
        if (x > max) return max;
        return x;
    }

    static const Interval empty;
    static const Interval universe;
};

inline const Interval Interval::empty =
    Interval(+std::numeric_limits<double>::infinity(),
             -std::numeric_limits<double>::infinity());
inline const Interval Interval::universe =
    Interval(-std::numeric_limits<double>::infinity(),
             +std::numeric_limits<double>::infinity());
