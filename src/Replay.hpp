#pragma once
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <vector>
#include <variant>
#include <slc/formats/v3.hpp>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <limits>

namespace slc3 = slc::v3;

namespace gdbot {
inline std::string replayFileName(std::string_view levelName, uint64_t index) {
    std::string name(levelName);
    // Windows forbids these characters in filenames. Keep Unicode bytes intact.
    for (char& character : name) {
        if (static_cast<unsigned char>(character) < 32 ||
            std::string_view("<>:\"/\\|?*").find(character) != std::string_view::npos)
            character = '_';
    }
    while (!name.empty() && (name.back() == ' ' || name.back() == '.')) name.pop_back();
    if (name.empty()) name = "Unnamed Level";
    return name + " #" + std::to_string(index) + ".slc";
}

inline slc3::Replay<> makeReplay(std::span<uint8_t const> inputs) {
    slc3::Replay<> replay{};
    replay.m_meta = {};
    replay.m_meta.m_tps = 240.0;
    slc3::ActionAtom actions{};
    uint8_t previous = 0;
    for (size_t tick = 0; tick < inputs.size(); ++tick) {
        for (unsigned player = 0; player < 2; ++player) {
            auto bit = 1u << player;
            if ((inputs[tick] & bit) != (previous & bit)) {
                // Actual API order is holding, player2 (README examples differ).
                auto result = actions.addAction(tick, slc3::Action::ActionType::Jump,
                                                (inputs[tick] & bit) != 0, player == 1);
                if (!result) throw std::runtime_error(result.error().m_message);
            }
        }
        previous = inputs[tick];
    }
    for (unsigned player = 0; player < 2; ++player) {
        if (previous & (1u << player)) {
            auto result = actions.addAction(inputs.size(), slc3::Action::ActionType::Jump,
                                            false, player == 1);
            if (!result) throw std::runtime_error(result.error().m_message);
        }
    }
    replay.m_atoms.add(std::move(actions));
    return replay;
}

inline void saveReplay(std::filesystem::path const& path, std::span<uint8_t const> inputs) {
    std::filesystem::create_directories(path.parent_path());
    if (std::filesystem::exists(path)) throw std::runtime_error("replay already exists");
    auto replay = makeReplay(inputs);
    auto temporary = path;
    temporary += ".tmp";
    try {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out.exceptions(std::ios::failbit | std::ios::badbit);
        auto result = replay.write(out);
        if (!result) throw std::runtime_error(result.error().m_message);
        out.close();
        std::filesystem::rename(temporary, path);
    } catch (...) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw;
    }
}

inline std::filesystem::path saveNextReplay(std::filesystem::path const& directory,
    std::string_view levelName, uint64_t& nextNumber, std::span<uint8_t const> inputs) {
    auto number = nextNumber;
    while (number < std::numeric_limits<uint64_t>::max()) {
        auto name = replayFileName(levelName, number);
        auto path = directory / std::filesystem::path(std::u8string(name.begin(), name.end()));
        if (!std::filesystem::exists(path)) {
            saveReplay(path, inputs);
            nextNumber = number + 1;
            return path;
        }
        ++number;
    }
    throw std::runtime_error("replay numbering exhausted");
}
}
