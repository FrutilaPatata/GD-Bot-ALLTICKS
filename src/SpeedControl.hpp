#pragma once
#include <cmath>
#include <stdexcept>

namespace gdbot {
class SpeedControl {
    double m_target = 10.0;
    bool m_enabled = true;
    bool m_hidden = false;
public:
    void configure(double target, bool enabled, bool hidden) {
        if (!std::isfinite(target) || target < 0.0) throw std::invalid_argument("invalid speedhack target");
        m_target = target;
        m_hidden = hidden;
        m_enabled = hidden || enabled;
    }
    bool enabled() const { return m_enabled; }
    bool locked() const { return m_hidden; }
    double targetSpeed() const { return m_target; }
    double effectiveSpeed() const { return m_enabled ? m_target : 1.0; }
    bool setEnabled(bool enabled) {
        if ((m_hidden && !enabled) || enabled == m_enabled) return false;
        m_enabled = enabled;
        return true;
    }
    bool toggle() { return setEnabled(!m_enabled); }
};
}
