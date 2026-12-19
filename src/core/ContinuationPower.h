#pragma once
#include <cmath>
#include <cstdint>
#include <optional>

namespace BPR::Core {
    struct ContinuationPower {
        float expected{};
        float launchArgument{};
        std::uint32_t nativeDivisor{1};
    };
    [[nodiscard]] inline std::optional<ContinuationPower> PrepareContinuationPower(
        float carriedPower,float retention,std::uint32_t projectileCount) noexcept {
        if(!std::isfinite(carriedPower)||carriedPower<=0 ||
           !std::isfinite(retention)||retention<=0||retention>1)return std::nullopt;
        // Native weapon launch divides power by the fired instance's projectile
        // count for both beam-style and missile-style shotgun pellets.
        // A continuation already represents ONE divided projectile.
        // Undo only this launch-time repeated division, not the gameplay loss.
        if(projectileCount>127)return std::nullopt;
        const auto divisor=projectileCount>1?projectileCount:1U;
        const float expected=carriedPower*retention;
        const float argument=expected*static_cast<float>(divisor);
        if(!std::isfinite(expected)||expected<=0||!std::isfinite(argument)||argument<=0)return std::nullopt;
        return ContinuationPower{expected,argument,divisor};
    }
}
