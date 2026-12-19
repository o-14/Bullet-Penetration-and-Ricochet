#include "engine/StockEffects.h"
#include "engine/EffectVisibility.h"
#include "core/StockEffectPolicy.h"
#include "runtime/Diagnostics.h"
#include "runtime/RuntimeConfig.h"
#include "runtime/ContinuationState.h"
#include "pch.h"
#include <RE/B/BSMagicShaderParticles.h>
#include <array>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

namespace BPR::Engine {
namespace {
    // Visibility-only ownership. No models/effects are created or transformed.
    struct Track {
        std::uint32_t handle{};
        RE::ProjectileHandle reference;
        RE::NiPointer<RE::NiAVObject> root,particleRoot,lightRoot;
        EffectVisibility visibility;
        std::size_t lastHiddenCount{};
        std::uint64_t lastTreeKey{~std::uint64_t{0}},generation{};
    };
    std::mutex mutex;
    std::array<Track,512> tracked;
    std::uint64_t generation{};
    bool installed{};
    std::atomic_bool tickPending{};
    std::jthread ticker;

    Track* Existing(std::uint32_t handle) {
        for(auto& t:tracked)if(t.handle==handle)return &t;
        return nullptr;
    }
    Track& Find(std::uint32_t handle) {
        if(auto* found=Existing(handle))return *found;
        auto* oldest=&tracked.front();
        for(auto& t:tracked)if(t.generation<oldest->generation)oldest=&t;
        *oldest={};oldest->handle=handle;oldest->generation=++generation;
        return *oldest;
    }
    bool Explosive(const RE::Projectile& p,const RE::BGSProjectile& base){return p.explosion||base.data.explosionType;}
    bool ShouldHide(const Runtime::ConfigurationSnapshot& config,RE::Projectile& p,RE::BGSProjectile& base) {
        return Core::ShouldHideStockEffect(Runtime::GlobalSettings(config).suppressProjectileTrails,
            Runtime::AmmoProfile(config,p.ammoSource,&base).energyBeam,Explosive(p,base));
    }
    auto Roots(const Track& t){return std::array<RE::NiAVObject*,3>{t.root.get(),t.particleRoot.get(),t.lightRoot.get()};}
    void SetRoots(Track& t,RE::Projectile& p,RE::NiAVObject* root){
        auto* particles=p.particles?p.particles->particlesRoot.get():nullptr;
        RE::NiAVObject* light=p.light.get();
        // Muzzle flashes and their lights are not projectile trails.
        if(particles==p.muzzleFlashArt.get())particles=nullptr;
        if(light&&(light==p.muzzleFlashArt.get()||light->parent==p.muzzleFlashArt.get()))light=nullptr;
        if(root==t.root.get()&&particles==t.particleRoot.get()&&light==t.lightRoot.get())return;
        // Restore before native clone-pool reuse or root replacement.
        t.visibility.Restore();t.lastHiddenCount=0;
        t.root=root;t.particleRoot=particles;t.lightRoot=light;t.lastTreeKey=~std::uint64_t{0};
        if(Diagnostics::Active()){
            Diagnostics::Event e{.kind=Diagnostics::Kind::Visual,.handle=t.handle};
            const auto roots=Roots(t);
            for(std::size_t i=0;i<roots.size();++i){
                e.integers[i]=roots[i]!=nullptr;
                const auto token=reinterpret_cast<std::uintptr_t>(roots[i]);
                e.integers[4+i]=static_cast<std::uint32_t>((token>>4)^(token>>36));
            }
            Diagnostics::Label(e,"stock-render-roots");Diagnostics::Publish(e);
        }
    }
    void ApplyVisibility(Track& t,bool hide){
        if(hide&&(t.root||t.particleRoot||t.lightRoot)){
            const auto result=t.visibility.Hide(Roots(t));
            if(Diagnostics::Active()&&result.saved!=t.lastHiddenCount){
                Diagnostics::Event e{.kind=Diagnostics::Kind::Visual,.handle=t.handle};
                e.integers[0]=static_cast<std::uint32_t>(result.visited);
                e.integers[1]=static_cast<std::uint32_t>(result.hidden);
                e.integers[2]=static_cast<std::uint32_t>(result.saved);e.integers[3]=result.limited;
                Diagnostics::Label(e,"effect-subtree-hidden");Diagnostics::Publish(e);
            }
            t.lastHiddenCount=result.saved;
        }else if(!hide&&t.visibility.Active()){
            t.visibility.Restore();t.lastHiddenCount=0;
            if(Diagnostics::Active()){
                Diagnostics::Event e{.kind=Diagnostics::Kind::Visual,.handle=t.handle};
                Diagnostics::Label(e,"effect-subtree-restored");Diagnostics::Publish(e);
            }
        }
    }
    void Tick(){
        try{
            const auto config=Runtime::AcquireConfiguration();if(!config)return;
            std::scoped_lock lock(mutex);
            for(auto& t:tracked){
                if(!t.handle)continue;
                auto p=t.reference.get();
                if(!p){t={};continue;}
                auto* base=p->GetObjectReference()?p->GetObjectReference()->As<RE::BGSProjectile>():nullptr;
                if(!base){t={};continue;}
                const bool hide=ShouldHide(*config,*p,*base);
                SetRoots(t,*p,p->Get3D());ApplyVisibility(t,hide);
                if(!hide&&!Diagnostics::Active())t={};
            }
        }catch(const std::exception& e){REX::ERROR("BPR stock-effect maintenance failed safely: {}",e.what());}
    }
}
void InstallStockEffects(){
    if(installed)return;
    const auto* tasks=F4SE::GetTaskInterface();
    if(!tasks){REX::ERROR("BPR stock-effect scheduler unavailable");return;}
    // Retained visibility maintenance restores pooled/dead nodes and responds
    // to MCM changes. This thread only schedules bounded main-thread work.
    ticker=std::jthread([tasks](std::stop_token stop){
        while(!stop.stop_requested()){
            if(!tickPending.exchange(true))tasks->AddTask([]{Tick();tickPending.store(false);});
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    });
    installed=true;
}
void ResetStockEffects() noexcept {std::scoped_lock lock(mutex);for(auto& t:tracked)t={};}
void ObserveStockEffect(RE::Projectile& p,RE::NiAVObject* root) noexcept {
    try{
        const auto config=Runtime::AcquireConfiguration();if(!config)return;
        auto* base=p.GetObjectReference()?p.GetObjectReference()->As<RE::BGSProjectile>():nullptr;
        if(!base)return;
        const bool energy=Runtime::AmmoProfile(*config,p.ammoSource,base).energyBeam;
        const bool explosive=Explosive(p,*base);
        const bool requested=Runtime::GlobalSettings(*config).suppressProjectileTrails;
        const bool hide=Core::ShouldHideStockEffect(requested,energy,explosive);
        const auto handle=Runtime::ProjectileHandleValue(p);if(!handle)return;
        std::scoped_lock lock(mutex);
        if(!hide&&!Diagnostics::Active()&&!Existing(handle))return;
        auto& t=Find(handle);
        t.reference=RE::BSPointerHandleManagerInterface<RE::Projectile>::GetHandle(&p);
        SetRoots(t,p,root?root:p.Get3D());
        ApplyVisibility(t,hide); // Explicitly restore previously hidden lasers.
        if(Diagnostics::Active()){
            const auto seen=EffectVisibility::Inspect(Roots(t));
            const bool queued=p.IsBeamProjectile()&&static_cast<RE::BeamProjectile&>(p).queueUncull;
            const std::uint64_t key=seen.visited|(seen.hidden<<8)|(seen.geometry<<16)|(seen.hiddenGeometry<<24)|
                (std::uint64_t(queued)<<32)|(std::uint64_t(hide)<<33)|
                (std::uint64_t(t.particleRoot!=nullptr)<<34)|(std::uint64_t(t.lightRoot!=nullptr)<<35)|
                (std::uint64_t(energy)<<36)|(std::uint64_t(explosive)<<37);
            if(key!=t.lastTreeKey){
                Diagnostics::Event e{.kind=Diagnostics::Kind::Visual,.handle=handle};
                e.integers[0]=t.root!=nullptr;e.integers[1]=t.root&&t.root->GetAppCulled();
                e.integers[2]=static_cast<std::uint32_t>(seen.visited);e.integers[3]=static_cast<std::uint32_t>(seen.hidden);
                e.integers[4]=static_cast<std::uint32_t>(seen.geometry);e.integers[5]=static_cast<std::uint32_t>(seen.hiddenGeometry);
                e.integers[6]=hide;e.integers[7]=queued;e.integers[8]=t.particleRoot!=nullptr;
                e.integers[9]=t.lightRoot!=nullptr;e.integers[10]=seen.limited;
                e.integers[11]=energy;e.integers[12]=explosive;e.integers[13]=requested;
                e.numbers[0]=p.age;e.numbers[1]=p.alpha;
                Diagnostics::Label(e,"effect-frame-state");Diagnostics::Publish(e);t.lastTreeKey=key;
            }
        }else if(!hide)t={};
    }catch(...){}
}
}
