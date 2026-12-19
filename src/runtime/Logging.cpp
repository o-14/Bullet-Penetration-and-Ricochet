#include "runtime/Logging.h"
#include "core/LogRateLimit.h"
#include "pch.h"
#include <atomic>
#include <chrono>

namespace BPR::Logging {
namespace {
    std::atomic_bool enabled{};
    Core::LogRateLimit rate;
}
bool Enabled() noexcept {return enabled.load(std::memory_order_relaxed);}
void ConfigurationApplied(const Config::RuntimeSettings& s,std::size_t depths,
    std::size_t profiles,std::size_t materials) noexcept {
    try {
        const bool previous=enabled.exchange(s.detailedLogging,std::memory_order_relaxed);
        if(previous!=s.detailedLogging){
            rate.Reset();
            REX::INFO("BPR gameplay logging {}",s.detailedLogging?"enabled (maximum 8 impact lines/second)":"disabled");
        }
        if(!s.detailedLogging)return;
        REX::INFO("BPR configuration: ammoDepths={} ammoProfiles={} cachedMaterials={}",depths,profiles,materials);
        REX::INFO("BPR settings: falloff={:.2f} penetrationVariation={:.2f} repeatActor={} receiver={}/{:.2f}[{:.2f},{:.2f}]",
            s.damageFalloffExponent,s.penetrationVariationDegrees,s.preventRepeatActor,
            s.receiver.enabled,s.receiver.exponent,s.receiver.minimum,s.receiver.maximum);
        REX::INFO("BPR ricochet: enabled={} props={} materialAngles={} materialLoss={} chance={:.1f} angle={:.1f} variation={:.2f}",
            s.rebound.enabled,s.impactPolicy.allowPropRicochets,s.rebound.useMaterialAngles,s.rebound.useMaterialLoss,
            s.rebound.chancePercent,s.rebound.headOnExclusionDegrees,s.rebound.variationDegrees);
        REX::INFO("BPR controls: player=P{} R{} limits={}/{} npc=P{} R{} limits={}/{}",
            s.impactPolicy.player.enablePenetration,s.impactPolicy.player.enableRicochet,
            s.impactPolicy.player.maxPenetrations,s.impactPolicy.player.maxRicochets,
            s.impactPolicy.npc.enablePenetration,s.impactPolicy.npc.enableRicochet,
            s.impactPolicy.npc.maxPenetrations,s.impactPolicy.npc.maxRicochets);
        REX::INFO("BPR visuals: hideOriginal={} nativeLasersExcluded=true",
            s.suppressProjectileTrails);
    }catch(...){}
}
void MCMChanged() noexcept {
    if(!Enabled())return;
    try {REX::INFO("BPR applied MCM settings after the Pause menu closed");}catch(...){}
}
void Record(const Impact& e) noexcept {
    // This branch precedes timing, formatting, allocation and file logging.
    // It never enables the companion's ray/visual/launch probes.
    if(!Enabled())return;
    try {
        const auto second=std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        const auto admission=rate.Take(static_cast<std::uint32_t>(second));
        if(!admission.allowed)return;
        if(admission.skippedPreviousWindow)
            REX::INFO("BPR logging: skipped {} impact lines to limit overhead; optional BPRDiagnostics provides full capture",admission.skippedPreviousWindow);
        const auto material=e.material.empty()?std::string_view("unknown"):e.material;
        const auto family=e.family.empty()?std::string_view("fallback"):e.family;
        if(e.outcome==Outcome::Penetration)
            REX::INFO("BPR penetration chain={} shooter={} ammo={:08X} projectile={:08X} material={}->{} thickness={:.3f}/{:.3f} remaining={:.1f}% count={}/{}",
                e.chain,e.shooter,e.ammo,e.projectile,material,family,e.thickness,e.maximumDepth,e.remaining*100,e.count,e.limit);
        else if(e.outcome==Outcome::Ricochet)
            REX::INFO("BPR ricochet chain={} shooter={} ammo={:08X} projectile={:08X} material={}->{} angle={:.2f}/{:.2f} remaining={:.1f}% count={}/{}",
                e.chain,e.shooter,e.ammo,e.projectile,material,family,e.angle,e.angleLimit,e.remaining*100,e.count,e.limit);
        else
            REX::INFO("BPR stopped chain={} shooter={} ammo={:08X} projectile={:08X} material={}->{} no continuation accepted",
                e.chain,e.shooter,e.ammo,e.projectile,material,family);
    }catch(...){}
}
}
