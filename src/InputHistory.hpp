#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include "NativeSpeed.hpp"
#include <sstream>
#include <string>

namespace gdbot {
enum class InputMode : uint8_t { Unknown, Cube, Ship, Ball, UFO, Wave, Robot, Spider, Swing };
inline char const* inputModeName(InputMode mode) {
    switch (mode) {
        case InputMode::Cube: return "Cube";
        case InputMode::Ship: return "Ship";
        case InputMode::Ball: return "Ball";
        case InputMode::UFO: return "UFO";
        case InputMode::Wave: return "Wave";
        case InputMode::Robot: return "Robot";
        case InputMode::Spider: return "Spider";
        case InputMode::Swing: return "Swing";
        default: return "-";
    }
}
class InputHistory {
public:
    static constexpr size_t maxRows = 30;
    static constexpr size_t maxTicks = 30;
    struct Row {
        uint64_t run;
        uint64_t attempt;
        bool verifying;
        size_t tick;
        InputMode player1 = InputMode::Unknown;
        InputMode player2 = InputMode::Unknown;
        std::array<uint8_t, maxTicks> masks{};
        size_t count = 0;
        size_t write = 0;
        double speed1 = std::numeric_limits<double>::quiet_NaN();
        double speed2 = std::numeric_limits<double>::quiet_NaN();
        std::string bits(unsigned player) const {
            std::string out;
            out.reserve(count);
            auto first = (write + maxTicks - count) % maxTicks;
            for (size_t i = 0; i < count; ++i)
                out += (masks[(first + i) % maxTicks] & (1u << player)) ? '1' : '0';
            return out;
        }
    };
private:
    std::deque<Row> m_rows;
    uint64_t m_nextRun = 1;
public:
    auto const& rows() const { return m_rows; }
    void record(uint64_t attempt, bool verifying, size_t tick, uint8_t mask,
                InputMode player1, InputMode player2 = InputMode::Unknown,
                double speed1 = std::numeric_limits<double>::quiet_NaN(),
                double speed2 = std::numeric_limits<double>::quiet_NaN()) {
        if (m_rows.empty() || m_rows.back().attempt != attempt ||
            m_rows.back().verifying != verifying || tick <= m_rows.back().tick) {
            if (m_rows.size() == maxRows) m_rows.pop_front();
            m_rows.push_back({m_nextRun++, attempt, verifying, tick});
        }
        auto& row = m_rows.back();
        row.tick = tick;
        row.player1 = player1;
        row.player2 = player2;
        row.speed1 = speed1;
        row.speed2 = speed2;
        row.masks[row.write] = mask & 3;
        row.write = (row.write + 1) % maxTicks;
        row.count = std::min(row.count + 1, maxTicks);
    }
    std::string describe(size_t visibleRows, bool twoPlayers) const {
        if (m_rows.empty()) return "Waiting for inputs...";
        auto count = std::min(visibleRows, m_rows.size());
        std::ostringstream out;
        for (size_t i = m_rows.size() - count; i < m_rows.size(); ++i) {
            auto const& row = m_rows[i];
            if (i != m_rows.size() - count) out << '\n';
            out << '#' << row.run << " A" << row.attempt << (row.verifying ? " V" : " S")
                << " t" << row.tick << " P1/" << inputModeName(row.player1);
            if (std::isfinite(row.speed1) && row.speed1 > 0) out << '@' << nativeSpeedName(row.speed1);
            out << ':' << row.bits(0);
            if (twoPlayers) {
                out << " P2/" << inputModeName(row.player2);
                if (std::isfinite(row.speed2) && row.speed2 > 0) out << '@' << nativeSpeedName(row.speed2);
                out << ':' << row.bits(1);
            }
        }
        return out.str();
    }
};
}
