#include "engine/ProjectileVisuals.h"
#include "engine/StockEffects.h"
#include "engine/VisualDiagnostics.h"
#include "runtime/Diagnostics.h"
#include "runtime/ContinuationState.h"
#include "pch.h"
#include <atomic>

namespace BPR::Engine {
namespace {
    std::atomic_bool installed{};
    template<class T>struct PostLoad {
        using Function=void(*)(T*,RE::NiAVObject*);
        inline static std::uintptr_t original{};
        static void Dispatch(T* p,RE::NiAVObject* root) noexcept {
            if(p)VisualDiagnosticSnapshot(*p,"pre-load",root);
            if(original)reinterpret_cast<Function>(original)(p,root);
            if(!p)return;
            VisualDiagnosticSnapshot(*p,"post-load",root);
            ObserveStockEffect(*p,root);
            if(Diagnostics::Active()){
                auto* actual=root?root:p->Get3D();
                Diagnostics::Event event{.kind=Diagnostics::Kind::Visual,.handle=Runtime::ProjectileHandleValue(*p)};
                event.integers[0]=actual!=nullptr;
                event.integers[1]=actual&&actual->GetAppCulled();
                event.integers[4]=p->IsBeamProjectile()&&static_cast<RE::BeamProjectile*>(static_cast<RE::Projectile*>(p))->launchData.tracer;
                if(actual){
                    event.integers[2]=actual->GetObjectByName(RE::BSFixedString("BeamEnd"))!=nullptr;
                    event.integers[3]=actual->GetObjectByName(RE::BSFixedString("Lightning02SmokeBullets"))!=nullptr;
                }
                Diagnostics::Label(event,"post-load-root");Diagnostics::Publish(event);
            }
        }
        static void Install(REL::ID id){REL::Relocation<std::uintptr_t> table{id};original=table.write_vfunc(0xCE,Dispatch);
            Diagnostics::Trace("visual-native-function vtable={} slot=CE address={:X}",id.id(),original);}
    };
    template<class T>struct Update {
        using Function=void(*)(T*,float);
        inline static std::uintptr_t original{};
        static void Dispatch(T* p,float dt) noexcept {
            RE::NiPointer<RE::Projectile> keepAlive(p);
            if(p)VisualDiagnosticSnapshot(*p,"pre-update");
            if(p)ObserveStockEffect(*p);
            if(original)reinterpret_cast<Function>(original)(p,dt);
            if(p)VisualDiagnosticSnapshot(*p,"post-update");
            if(p)ObserveStockEffect(*p);
        }
        static void Install(REL::ID id){REL::Relocation<std::uintptr_t> table{id};original=table.write_vfunc(0xCF,Dispatch);
            Diagnostics::Trace("visual-native-function vtable={} slot=CF address={:X}",id.id(),original);}
    };
    template<class T>struct Update3D {
        using Function=void(*)(T*,RE::CELLJobs::AnimatedRefJobData*);
        inline static std::uintptr_t original{};
        static void Dispatch(T* p,RE::CELLJobs::AnimatedRefJobData* data) noexcept {
            RE::NiPointer<RE::Projectile> keepAlive(p);
            if(p)VisualDiagnosticSnapshot(*p,"pre-3d");
            if(original)reinterpret_cast<Function>(original)(p,data);
            if(p)VisualDiagnosticSnapshot(*p,"post-3d");
            // Native animated-ref work can un-cull after UpdateImpl. Leave all
            // native work intact, then reapply only per-instance visual flags.
            if(p)ObserveStockEffect(*p);
        }
        static void Install(REL::ID id){REL::Relocation<std::uintptr_t> table{id};original=table.write_vfunc(0xD1,Dispatch);
            Diagnostics::Trace("visual-native-function vtable={} slot=D1 address={:X}",id.id(),original);}
    };
    template<class T,unsigned Slot>struct Lifecycle {
        using Function=void(*)(T*);
        inline static std::uintptr_t original{};
        static void Dispatch(T* p) noexcept {
            if(p)VisualDiagnosticEnd(*p,Slot==0xCC?"kill":"disable-cleanup");
            if(original)reinterpret_cast<Function>(original)(p);
        }
        static void Install(REL::ID id){REL::Relocation<std::uintptr_t> table{id};original=table.write_vfunc(Slot,Dispatch);}
    };
}
bool InstallProjectileVisualHooks() noexcept {
    if(installed.exchange(true))return true;
    try {
        PostLoad<RE::Projectile>::Install(RE::Projectile::VTABLE[0]);
        PostLoad<RE::MissileProjectile>::Install(RE::MissileProjectile::VTABLE[0]);
        PostLoad<RE::BeamProjectile>::Install(RE::BeamProjectile::VTABLE[0]);
        PostLoad<RE::ArrowProjectile>::Install(RE::ArrowProjectile::VTABLE[0]);
        Update<RE::Projectile>::Install(RE::Projectile::VTABLE[0]);
        Update<RE::MissileProjectile>::Install(RE::MissileProjectile::VTABLE[0]);
        Update<RE::BeamProjectile>::Install(RE::BeamProjectile::VTABLE[0]);
        Update<RE::ArrowProjectile>::Install(RE::ArrowProjectile::VTABLE[0]);
        Update3D<RE::Projectile>::Install(RE::Projectile::VTABLE[0]);
        Update3D<RE::MissileProjectile>::Install(RE::MissileProjectile::VTABLE[0]);
        Update3D<RE::BeamProjectile>::Install(RE::BeamProjectile::VTABLE[0]);
        Update3D<RE::ArrowProjectile>::Install(RE::ArrowProjectile::VTABLE[0]);
        if(Diagnostics::Active()) {
        Lifecycle<RE::Projectile,0xCC>::Install(RE::Projectile::VTABLE[0]);
        Lifecycle<RE::MissileProjectile,0xCC>::Install(RE::MissileProjectile::VTABLE[0]);
        Lifecycle<RE::BeamProjectile,0xCC>::Install(RE::BeamProjectile::VTABLE[0]);
        Lifecycle<RE::ArrowProjectile,0xCC>::Install(RE::ArrowProjectile::VTABLE[0]);
        Lifecycle<RE::Projectile,0xDA>::Install(RE::Projectile::VTABLE[0]);
        Lifecycle<RE::MissileProjectile,0xDA>::Install(RE::MissileProjectile::VTABLE[0]);
        Lifecycle<RE::BeamProjectile,0xDA>::Install(RE::BeamProjectile::VTABLE[0]);
        Lifecycle<RE::ArrowProjectile,0xDA>::Install(RE::ArrowProjectile::VTABLE[0]);
        }
        InstallStockEffects();return true;
    }catch(const std::exception& e){REX::ERROR("BPR visual hooks failed: {}",e.what());}
    return false;
}
}
