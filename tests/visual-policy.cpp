#include "core/StockEffectPolicy.h"
#include "core/PenetrationModel.h"
#include "core/SurfaceResponse.h"
#include "core/ContinuationPower.h"
#include "core/LogRateLimit.h"
#include "core/BoundedVisualTree.h"
#include "config/Settings.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <limits>
#include <array>
// Do not use C assert: release builds may define NDEBUG.
void Check(bool value){if(!value)throw std::runtime_error("BPR policy test failed");}
int main(){
    using namespace BPR::Core;
    LogRateLimit logRate;
    for(unsigned i=0;i<LogRateLimit::kLinesPerSecond;++i)Check(logRate.Take(100).allowed);
    Check(!logRate.Take(100).allowed);
    const auto nextLogWindow=logRate.Take(101);
    Check(nextLogWindow.allowed && nextLogWindow.skippedPreviousWindow==1);
    Check(!logRate.Take(100).allowed); // late callers cannot reopen an old window
    logRate.Reset();Check(logRate.Take(1).allowed);
    // Exhaust every requested/laser/explosive combination. In particular,
    // hiding stock bullet effects must never hide a resolved native laser.
    for(unsigned mask=0;mask<8;++mask)
        Check(ShouldHideStockEffect(mask&1U,mask&2U,mask&4U)==(mask==1));
    struct VisualNode {std::array<VisualNode*,4> children{};};
    VisualNode a,b,c,light;
    a.children={&b,&c,nullptr,nullptr};b.children={&c,&a,nullptr,nullptr};
    std::array<VisualNode*,3> roots{&a,&c,&light};
    const auto children=[](auto* n,auto&& append){for(auto* child:n->children)if(!append(child))break;};
    const auto tree=CollectVisualTree<VisualNode>(roots,children);
    Check(tree.size==4 && !tree.limited); // shared root/child and cycle counted once
    const auto limited=CollectVisualTree<VisualNode,3>(roots,children);
    Check(limited.size==3 && limited.limited);
    const auto edgeLimited=CollectVisualTree<VisualNode,128,4>(roots,children);
    Check(edgeLimited.edges==4 && edgeLimited.limited);
    const auto split=PrepareContinuationPower(0.2F,0.85F,5);
    Check(split && split->nativeDivisor==5 && std::abs(split->expected-0.17F)<0.00001F);
    Check(std::abs(split->launchArgument/5-0.17F)<0.00001F);
    const auto pellet=PrepareContinuationPower(0.125F,0.6453096F,8);
    Check(pellet && pellet->nativeDivisor==8);
    Check(std::abs(pellet->expected-0.0806637F)<0.000001F);
    Check(std::abs(pellet->launchArgument/8-pellet->expected)<0.000001F);
    const auto pelletNext=PrepareContinuationPower(pellet->expected,0.8F,8);
    Check(pelletNext && std::abs(pelletNext->launchArgument/8-pellet->expected*0.8F)<0.000001F);
    const auto single=PrepareContinuationPower(1,0.85F,1);
    Check(single && single->launchArgument==single->expected && single->nativeDivisor==1);
    // Armament's missile-style pellets reproduce the same native division.
    const auto missilePellet=PrepareContinuationPower(0.125F,0.6379808F,8);
    Check(missilePellet && missilePellet->nativeDivisor==8);
    Check(std::abs(missilePellet->launchArgument/8-0.0797476F)<0.000001F);
    const auto missileSingle=PrepareContinuationPower(1,0.9F,1);
    Check(missileSingle && missileSingle->launchArgument==missileSingle->expected);
    Check(!PrepareContinuationPower(1,0.5F,128));
    Check(!PrepareContinuationPower(std::numeric_limits<float>::infinity(),0.5F,5));
    Check(!PrepareContinuationPower(1,1.01F,5));
    Check(!PrepareContinuationPower(-1,0.5F,5));
    const auto nextSplit=PrepareContinuationPower(split->expected,0.8F,5);
    Check(nextSplit && std::abs(nextSplit->launchArgument/5-0.136F)<0.00001F);
    ImpactPolicySettings controls;
    controls.player.enablePenetration=false;
    Check(!AllowsPenetration(ShooterClass::kPlayer,controls));
    Check(AllowsPenetration(ShooterClass::kNPC,controls));
    controls.allowPropRicochets=false;
    Check(!AllowsRicochet(ShooterClass::kPlayer,ImpactOwnerClass::kProp,true,controls));
    Check(AllowsRicochet(ShooterClass::kPlayer,ImpactOwnerClass::kWorld,true,controls));
    Check(!AllowsRicochet(ShooterClass::kPlayer,ImpactOwnerClass::kWorld,false,controls));
    Check(!ReachedLimit(128,0));Check(ReachedLimit(2,2));Check(!ReachedLimit(1,2));
    ReceiverSettings receiver;receiver.enabled=false;
    Check(ReceiverMultiplier(10,100,receiver)==1);
    Check(RemainingFraction(100,10,4)==0);Check(RemainingFraction(0,10,4)==1);
    const auto reflection=ReflectedDirection({1,-1,0},{0,1,0});
    Check(reflection.x>0 && reflection.y>0 && std::abs(reflection.z)<0.00001F);
    auto data=BPR::Config::BuiltInDefaults();
    BPR::Config::IniDocument ini;
    Check(ini.Parse("[Visuals]\nTracerMode=2\nLaserReflections=true\nDuration=0.1\nWidth=1.0\n"));
    BPR::Config::ApplyDocument(data,ini);
    // Removed renderer keys in an old installed INI are harmless and cannot
    // activate any BPR renderer. The remaining hide default stays unchanged.
    Check(data.runtime.suppressProjectileTrails);
    Check(data.runtime.damageFalloffExponent==4);
    Check(data.runtime.rebound.chancePercent==50);
    Check(std::abs(MaximumDepth(16.5F,1,1,1.14F)-18.81F)<.001F);
    Check(std::abs(RemainingFraction(9.405F,18.81F,4)-.9375F)<.00001F);
    ReboundInput laser{};laser.incoming={1,.1F,0};laser.surfaceNormal={0,-1,0};
    laser.projectile.energyBeam=true;laser.settings.chancePercent=100;
    laser.originalDamage=30;laser.currentFraction=1;laser.surface.conductive=true;
    Check(EvaluateRebound(laser).accepted);
    laser.originalDamage=0;Check(!EvaluateRebound(laser).accepted);
    laser.hasTypedWeaponDamage=true;Check(EvaluateRebound(laser).accepted);
    laser.surface.conductive=false;Check(!EvaluateRebound(laser).accepted);
    std::cout<<"native laser exclusion, legacy config, unchanged formulas/defaults and laser gameplay: PASS\n";
}
