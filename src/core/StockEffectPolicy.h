#pragma once

namespace BPR::Core {
    // Visual suppression only. The energy-beam argument must come from the
    // resolved ammunition profile, not Projectile::IsBeamProjectile(): vanilla
    // ballistic bullets also use that engine class. Explosive visuals remain
    // outside BPR's suppression policy regardless of ammunition classification.
    [[nodiscard]] constexpr bool ShouldHideStockEffect(
        bool requested,
        bool energyBeam,
        bool explosive) noexcept
    {
        return requested && !energyBeam && !explosive;
    }
}
