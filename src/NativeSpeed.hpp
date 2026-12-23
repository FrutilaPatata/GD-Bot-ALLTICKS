#pragma once
#include <array>
#include <cmath>
#include <sstream>
#include <string>

namespace gdbot {
// GD's portal names are labels; they are not literal multipliers of 240 TPS.
inline std::string nativeSpeedName(double raw) {
    if (!std::isfinite(raw) || raw <= 0.0) return "-";
    constexpr std::array<double, 5> values{0.7, 0.9, 1.1, 1.3, 1.6};
    constexpr std::array<char const*, 5> names{"0.5x", "1x", "2x", "3x", "4x"};
    for (size_t i = 0; i < values.size(); ++i)
        if (std::abs(raw - values[i]) < 0.001) return names[i];
    std::ostringstream out;
    out << "custom(" << raw << ')';
    return out.str();
}
}
