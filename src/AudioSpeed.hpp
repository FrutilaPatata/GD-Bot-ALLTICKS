#pragma once
#include <cmath>

namespace gdbot {
// ChannelGroup can also be a test double; FMOD reports success as zero.
template <class ChannelGroup>
class AudioSpeed {
    ChannelGroup* m_group = nullptr;
    float m_originalPitch = 1.f;
public:
    bool apply(ChannelGroup* group, float multiplier) {
        if (!group || !std::isfinite(multiplier) || multiplier <= 0.f) return false;
        if (m_group == group) return group->setPitch(m_originalPitch * multiplier) == 0;
        if (!restore()) return false;
        float pitch = 1.f;
        if (group->getPitch(&pitch) != 0 || !std::isfinite(pitch) || pitch <= 0.f) return false;
        if (group->setPitch(pitch * multiplier) != 0) return false;
        m_originalPitch = pitch;
        m_group = group;
        return true;
    }
    bool restore() {
        if (!m_group) return true;
        auto group = m_group;
        m_group = nullptr;
        return group->setPitch(m_originalPitch) == 0;
    }
};
}
