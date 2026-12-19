#pragma once
namespace RE {class Projectile;class NiAVObject;}
namespace BPR::Engine {
    void InstallStockEffects();
    void ResetStockEffects() noexcept;
    void ObserveStockEffect(RE::Projectile&,RE::NiAVObject* root=nullptr) noexcept;
}
