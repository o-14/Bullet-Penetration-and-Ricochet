#pragma once
#include "config/Settings.h"
#include <cstdint>
#include <string_view>

namespace BPR::Logging {
    [[nodiscard]] bool Enabled() noexcept;
    void ConfigurationApplied(const Config::RuntimeSettings&,std::size_t ammoDepths,
        std::size_t ammoProfiles,std::size_t materials) noexcept;
    void MCMChanged() noexcept;
    enum class Outcome {Penetration,Ricochet,Stopped};
    struct Impact {
        Outcome outcome{};
        std::uint64_t chain{};
        std::uint32_t ammo{},projectile{},shooter{},count{},limit{};
        std::string_view material,family;
        float thickness{},maximumDepth{},remaining{},angle{},angleLimit{};
    };
    void Record(const Impact&) noexcept;
}
