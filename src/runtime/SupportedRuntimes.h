#pragma once
#include <F4SE/F4SE.h>
#include <array>

namespace BPR::Runtime {
    inline constexpr std::array<REL::Version,4> kSupportedRuntimes{
        F4SE::RUNTIME_1_10_163,F4SE::RUNTIME_1_10_984,
        F4SE::RUNTIME_1_11_221,F4SE::RUNTIME_1_11_240};
    [[nodiscard]] constexpr bool SupportsRuntime(REL::Version version) noexcept {
        for(const auto supported:kSupportedRuntimes)if(version==supported)return true;
        return false;
    }
    constexpr void DeclareSupportedRuntimes(F4SE::PluginVersionData& data) noexcept {
        data.CompatibleVersions({kSupportedRuntimes[0],kSupportedRuntimes[1],
            kSupportedRuntimes[2],kSupportedRuntimes[3]});
    }
    static_assert(SupportsRuntime(F4SE::RUNTIME_1_10_163));
    static_assert(SupportsRuntime(F4SE::RUNTIME_1_10_984));
    static_assert(SupportsRuntime(F4SE::RUNTIME_1_11_221));
    static_assert(SupportsRuntime(F4SE::RUNTIME_1_11_240));
    // Retired for this development line, including preload/load admission.
    static_assert(!SupportsRuntime(F4SE::RUNTIME_1_11_191));
}
