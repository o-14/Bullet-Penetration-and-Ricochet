#include "engine/VisualDiagnostics.h"
#include "runtime/Diagnostics.h"
#include "runtime/ContinuationState.h"
#include "pch.h"
#include <RE/B/BSMagicShaderParticles.h>
#include <RE/N/NiTimeController.h>
#include <array>
#include <algorithm>
#include <bit>
#include <cstring>
#include <format>
#include <mutex>
#include <string_view>

namespace BPR::Engine {
namespace {
    // Diagnostics only: bounded registries, no NiPointer/strong ownership.
    constexpr std::size_t kProjectileCapacity=512, kObjectCapacity=8192;
    constexpr std::size_t kNodeBudget=64, kControllerBudget=8, kAncestorBudget=8;
    struct LaunchContext {std::uint64_t chain{};std::uint32_t parent{};Core::Vector3 impact{};bool active{};};
    thread_local LaunchContext launch;
    thread_local bool inside{};
    struct Guard {bool entered{!inside};Guard(){if(entered)inside=true;}~Guard(){if(entered)inside=false;}};
    struct Owner {
        std::uintptr_t address{};std::uint32_t handle{};std::uint64_t id{},chain{},stamp{};
        std::uint32_t parent{},serial{},samples{};Core::Vector3 impact{};bool continuation{},ended{};
        std::array<std::uintptr_t,4> roots{};
        std::array<std::uint32_t,16> phaseCounts{};
        std::uint64_t lastFingerprint{};
    };
    struct Object {
        std::uintptr_t address{},parent{},target{};std::uint64_t id{},owner{},stamp{};
        std::uint32_t kind{};
    };
    std::mutex mutex;
    std::array<Owner,kProjectileCapacity> owners;
    std::array<Object,kObjectCapacity> objects;
    std::uint64_t nextOwner{1},nextObject{1},stamp{};
    std::string_view Safe(const char* value){return value?std::string_view(value).substr(0,80):std::string_view{};}
    std::string_view Name(const RE::NiObjectNET* o){return o?Safe(o->name.c_str()):std::string_view{};}
    std::string_view Type(const RE::NiObject* o){const auto* r=o?o->GetRTTI():nullptr;return r?Safe(r->GetName()):std::string_view{"unknown"};}
    std::uintptr_t Address(const void* p){return reinterpret_cast<std::uintptr_t>(p);}
    template<class... Args>void Label(Diagnostics::Event& e,std::format_string<Args...> fmt,Args&&... a){
        const auto r=std::format_to_n(e.label,sizeof(e.label)-1,fmt,std::forward<Args>(a)...);
        e.label[std::min<std::size_t>(r.size,sizeof(e.label)-1)]=0;
    }
    Diagnostics::Event Event(const Owner& owner){return {.kind=Diagnostics::Kind::Visual,.chain=owner.chain,.handle=owner.handle};}
    void IDs(Diagnostics::Event& e,std::size_t at,std::uint64_t id){e.integers[at]=static_cast<std::uint32_t>(id);e.integers[at+1]=static_cast<std::uint32_t>(id>>32);}
    void Point(Diagnostics::Event& e,std::size_t at,const RE::NiPoint3& p){e.numbers[at]=p.x;e.numbers[at+1]=p.y;e.numbers[at+2]=p.z;}
    void CorePoint(Diagnostics::Event& e,std::size_t at,Core::Vector3 p){e.numbers[at]=p.x;e.numbers[at+1]=p.y;e.numbers[at+2]=p.z;}
    void Life(const Owner& owner,std::string_view action,const char* phase,std::uintptr_t old=0,std::uintptr_t now=0){
        auto e=Event(owner);IDs(e,0,owner.id);e.integers[2]=owner.parent;e.integers[3]=owner.continuation;e.integers[4]=owner.serial;
        CorePoint(e,0,owner.impact);
        Label(e,"visual-life action={} phase={} owner={} parentHandle={:08X} continuation={} old={:016X} new={:016X} (observation; not destructor proof)",
            action,Safe(phase),owner.id,owner.parent,owner.continuation,old,now);Diagnostics::Publish(e);
    }
    Owner& OwnerFor(RE::Projectile& p){
        const auto address=Address(&p);const auto handle=Runtime::ProjectileHandleValue(p);
        Owner* oldest=&owners.front();
        for(auto& o:owners){
            // Kill callbacks precede final scenegraph release and pool return.
            // The full generation-bearing handle still identifies this shot.
            if(o.address==address&&o.handle==handle){o.stamp=++stamp;return o;}
            if(o.stamp<oldest->stamp)oldest=&o;
        }
        if(oldest->id&&!oldest->ended)Life(*oldest,"registry-eviction","bounded-capacity");
        *oldest={};oldest->address=address;oldest->handle=handle;oldest->id=nextOwner++;oldest->stamp=++stamp;
        if(launch.active){oldest->chain=launch.chain;oldest->parent=launch.parent;oldest->impact=launch.impact;oldest->continuation=true;}
        Life(*oldest,"projectile-first-observed","first-observation",0,address);return *oldest;
    }
    Object& ObjectFor(std::uintptr_t address){
        const auto key=(address>>4)^(address>>20)^(address>>36);
        const auto start=key%objects.size();Object* oldest=&objects[start];
        // Probe count is independent of registry occupancy, including when a
        // stress capture exhausts the table. No O(capacity) lookup per node.
        for(std::size_t i=0;i<128;++i){auto& o=objects[(start+i)%objects.size()];
            if(o.address==address){o.stamp=++stamp;return o;}
            if(!o.address){oldest=&o;break;}if(o.stamp<oldest->stamp)oldest=&o;
        }
        *oldest={};oldest->address=address;oldest->id=nextObject++;oldest->stamp=++stamp;return *oldest;
    }
    std::uint64_t ObjectID(const void* pointer){return pointer?ObjectFor(Address(pointer)).id:0;}
    void ObjectLife(Object& object,const Owner& owner,std::uintptr_t parent,std::uintptr_t target,std::uint32_t kind,const char* phase){
        const bool first=!object.owner;
        if(first||object.owner!=owner.id||object.parent!=parent||object.target!=target){
            auto e=Event(owner);IDs(e,0,object.id);IDs(e,2,owner.id);IDs(e,4,object.owner);e.integers[6]=kind;
            Label(e,"visual-life action={} phase={} object={} owner={} previousOwner={} parent={:016X}->{:016X} target={:016X}->{:016X} address={:016X} (observed binding; pointer reuse possible)",
                first?"object-first-observed":(object.owner!=owner.id?"owner-rebound":"parent-or-target-changed"),Safe(phase),object.id,owner.id,object.owner,object.parent,parent,object.target,target,object.address);
            Diagnostics::Publish(e);
        }
        object.owner=owner.id;object.parent=parent;object.target=target;object.kind=kind;
    }
    void Controllers(RE::NiAVObject& node,const Owner& owner,const char* phase){
        auto* controller=node.controllers.get();std::array<RE::NiTimeController*,kControllerBudget> seen{};std::size_t count{};
        for(;controller&&count<seen.size();controller=controller->next.get()){
            if(std::find(seen.begin(),seen.begin()+count,controller)!=seen.begin()+count)break;
            seen[count++]=controller;auto& object=ObjectFor(Address(controller));
            ObjectLife(object,owner,Address(&node),Address(controller->target),1,phase);
            auto e=Event(owner);IDs(e,0,object.id);IDs(e,2,ObjectID(&node));IDs(e,4,ObjectID(controller->target));IDs(e,6,ObjectID(controller->next.get()));IDs(e,8,owner.id);
            e.integers[10]=controller->flags.flags;e.integers[11]=owner.serial;e.integers[12]=static_cast<std::uint32_t>(count-1);
            e.numbers[0]=controller->frequency;e.numbers[1]=controller->phase;e.numbers[2]=controller->startTime;e.numbers[3]=controller->lastTime;e.numbers[4]=controller->scaledTime;
            Label(e,"visual-controller phase={} owner={} object={} node={} type={} target={} targetName={} next={} address={:016X} emitterLayout=unqualified",
                Safe(phase),owner.id,object.id,ObjectID(&node),Type(controller),ObjectID(controller->target),Name(controller->target),ObjectID(controller->next.get()),Address(controller));
            Diagnostics::Publish(e);
        }
        if(controller){auto e=Event(owner);Label(e,"visual-controller phase={} owner={} node={} limit-or-cycle=true budget={}",Safe(phase),owner.id,ObjectID(&node),kControllerBudget);Diagnostics::Publish(e);}
    }
    void Node(RE::NiAVObject& node,const Owner& owner,const char* phase,std::uint32_t role,std::uint32_t depth){
        auto& object=ObjectFor(Address(&node));ObjectLife(object,owner,Address(node.parent),0,0,phase);
        auto e=Event(owner);IDs(e,0,object.id);IDs(e,2,ObjectID(node.parent));IDs(e,4,owner.id);
        e.integers[6]=role;e.integers[7]=depth;e.integers[8]=node.GetAppCulled();e.integers[9]=node.IsGeometry()!=nullptr;e.integers[10]=node.IsParticleSystem()!=nullptr;e.integers[11]=owner.serial;
        // numbers: world xyz[0..2], local xyz[3..5], previousWorld xyz[6..8],
        // world 3x3 rows[9..17], local rows[18..26], world/local/previous scale[27..29].
        // previousWorld 3x3 is in label to keep API v1 unchanged.
        Point(e,0,node.world.translate);Point(e,3,node.local.translate);Point(e,6,node.previousWorld.translate);
        for(std::size_t r=0;r<3;++r)for(std::size_t c=0;c<3;++c){e.numbers[9+3*r+c]=node.world.rotate[r][c];e.numbers[18+3*r+c]=node.local.rotate[r][c];}
        e.numbers[27]=node.world.scale;e.numbers[28]=node.local.scale;e.numbers[29]=node.previousWorld.scale;
        Label(e,"visual-object phase={} owner={} object={} parent={} name={} type={} role={} depth={} address={:016X} previousRotate=({:.5f},{:.5f},{:.5f};{:.5f},{:.5f},{:.5f};{:.5f},{:.5f},{:.5f})",
            Safe(phase),owner.id,object.id,ObjectID(node.parent),Name(&node),Type(&node),role,depth,Address(&node),
            node.previousWorld.rotate[0][0],node.previousWorld.rotate[0][1],node.previousWorld.rotate[0][2],node.previousWorld.rotate[1][0],node.previousWorld.rotate[1][1],node.previousWorld.rotate[1][2],node.previousWorld.rotate[2][0],node.previousWorld.rotate[2][1],node.previousWorld.rotate[2][2]);
        Diagnostics::Publish(e);Controllers(node,owner,phase);
    }
    void Mix(std::uint64_t& hash,std::uint64_t value){hash^=value+0x9e3779b97f4a7c15ULL+(hash<<6)+(hash>>2);}
    void MixPoint(std::uint64_t& hash,const RE::NiPoint3& p){Mix(hash,std::bit_cast<std::uint32_t>(p.x));Mix(hash,std::bit_cast<std::uint32_t>(p.y));Mix(hash,std::bit_cast<std::uint32_t>(p.z));}
}

VisualDiagnosticLaunchScope::VisualDiagnosticLaunchScope(std::uint64_t chain,std::uint32_t parentHandle,Core::Vector3 impact) noexcept:
    priorChain(launch.chain),priorParent(launch.parent),priorImpact(launch.impact),priorActive(launch.active){launch={chain,parentHandle,impact,true};}
VisualDiagnosticLaunchScope::~VisualDiagnosticLaunchScope(){launch={priorChain,priorParent,priorImpact,priorActive};}

void VisualDiagnosticBind(RE::Projectile& p,std::uint64_t chain,std::uint32_t parentHandle,bool continuation,Core::Vector3 impact) noexcept {
    if(!Diagnostics::Active())return;Guard guard;if(!guard.entered)return;
    try{std::scoped_lock lock(mutex);auto& o=OwnerFor(p);o.chain=chain;
        // A later impact binds the chain but must not erase the launch-parent
        // association or the contact from which this continuation originated.
        if(parentHandle||!o.continuation){o.parent=parentHandle;o.impact=impact;}
        o.continuation=continuation;Life(o,"owner-bound","bind");}catch(...){}
}
void VisualDiagnosticSnapshot(RE::Projectile& p,const char* phase,RE::NiAVObject* root) noexcept {
    if(!Diagnostics::Active())return;Guard guard;if(!guard.entered)return;
    try{
        std::scoped_lock lock(mutex);auto& owner=OwnerFor(p);
        if(!root)root=p.Get3D();
        std::array<RE::NiAVObject*,4> roots{root,p.particles?p.particles->particlesRoot.get():nullptr,p.light.get(),p.muzzleFlashArt.get()};
        std::array<RE::NiAVObject*,kNodeBudget> visited{};std::array<std::uint32_t,kNodeBudget> roles{},depths{};std::size_t count{};
        auto append=[&](RE::NiAVObject* node,std::uint32_t role,std::uint32_t depth){if(!node||std::find(visited.begin(),visited.begin()+count,node)!=visited.begin()+count)return true;if(count==visited.size())return false;visited[count]=node;roles[count]=role;depths[count++]=depth;return true;};
        for(std::size_t i=0;i<roots.size();++i)append(roots[i],static_cast<std::uint32_t>(i),0);
        for(std::size_t i=0;i<count&&count<visited.size();++i)if(auto* branch=visited[i]->IsNode())
            for(std::uint16_t j=0;j<std::min<std::size_t>(branch->children.size(),kNodeBudget);++j)
                if(count==visited.size()||!append(branch->children[j].get(),roles[i],depths[i]+1))break;
        std::uint64_t fingerprint{};std::uint32_t phaseHash{};for(const auto ch:Safe(phase))phaseHash=phaseHash*33U+static_cast<unsigned char>(ch);
        for(std::size_t i=0;i<count;++i){auto* r=visited[i];Mix(fingerprint,Address(r));Mix(fingerprint,Address(r->parent));MixPoint(fingerprint,r->world.translate);MixPoint(fingerprint,r->local.translate);
            auto* controller=r->controllers.get();std::array<RE::NiTimeController*,kControllerBudget> seen{};std::size_t n{};
            while(controller&&n<seen.size()){
                if(std::find(seen.begin(),seen.begin()+n,controller)!=seen.begin()+n)break;seen[n++]=controller;
                Mix(fingerprint,Address(controller));Mix(fingerprint,Address(controller->target));controller=controller->next.get();
            }
        }
        auto& phaseCount=owner.phaseCounts[phaseHash%owner.phaseCounts.size()];++phaseCount;
        if(owner.samples>=120||(phaseCount>12&&fingerprint==owner.lastFingerprint))return;
        ++owner.samples;++owner.serial;owner.lastFingerprint=fingerprint;
        for(std::size_t i=0;i<roots.size();++i){
            const auto address=Address(roots[i]);if(owner.roots[i]!=address){Life(owner,address?"root-assignment-observed":"root-release-observed",phase,owner.roots[i],address);owner.roots[i]=address;}
        }
        auto state=Event(owner);IDs(state,0,owner.id);state.integers[2]=owner.serial;state.integers[3]=owner.parent;state.integers[4]=owner.continuation;state.integers[5]=p.IsBeamProjectile();
        state.integers[6]=p.particles&&p.particles->attached;state.integers[7]=p.particles&&p.particles->stopped;
        state.integers[12]=static_cast<std::uint32_t>(p.flags);
        state.integers[13]=static_cast<std::uint32_t>(p.flags>>32);
        Point(state,0,p.GetPosition());Point(state,3,p.velocity);Point(state,6,p.movementDirection);CorePoint(state,9,owner.impact);
        state.numbers[12]=p.age;state.numbers[13]=p.alpha;
        if(p.IsBeamProjectile()){
            auto& beam=static_cast<RE::BeamProjectile&>(p);Point(state,14,beam.launchData.origin);state.numbers[17]=beam.baseModelLength;
            state.integers[8]=beam.transformSet;state.integers[9]=beam.queueUncull;state.integers[10]=beam.launchData.tracer;state.integers[11]=beam.launchData.useOrigin;
        }
        Label(state,"visual-segment phase={} owner={} serial={} parentHandle={:08X} continuation={} endpointMeaning=named-node-transform-not-rendered-vertices emitterTargets=not-qualified",Safe(phase),owner.id,owner.serial,owner.parent,owner.continuation);Diagnostics::Publish(state);
        for(std::size_t i=0;i<count;++i){
            auto* node=visited[i];Node(*node,owner,phase,roles[i],depths[i]);
        }
        // Root ancestors are independently bounded. They identify an effect
        // attached to a weapon/muzzle/cell without traversing that whole tree.
        for(std::size_t i=0;i<roots.size();++i){auto* parent=roots[i]?roots[i]->parent:nullptr;std::array<RE::NiAVObject*,kAncestorBudget> seen{};std::size_t n{};
            while(parent&&n<seen.size()){if(std::find(seen.begin(),seen.begin()+n,parent)!=seen.begin()+n)break;seen[n++]=parent;Node(*parent,owner,phase,static_cast<std::uint32_t>(4+i),static_cast<std::uint32_t>(n));parent=parent->parent;}
        }
        // Explicit endpoint observations are emitted even if generic traversal
        // encountered its budget. GetObjectByName is avoided: it is unbounded.
        RE::NiAVObject* beamEnd=nullptr;RE::NiAVObject* vaporEnd=nullptr;
        for(std::size_t i=0;i<count;++i){if(Name(visited[i])=="BeamEnd")beamEnd=visited[i];if(Name(visited[i])=="Lightning02SmokeBullets")vaporEnd=visited[i];}
        auto segment=Event(owner);IDs(segment,0,owner.id);IDs(segment,2,ObjectID(root));IDs(segment,4,ObjectID(beamEnd));IDs(segment,6,ObjectID(vaporEnd));segment.integers[8]=owner.serial;segment.integers[9]=count==visited.size();
        if(root)Point(segment,0,root->world.translate);if(beamEnd)Point(segment,3,beamEnd->world.translate);if(vaporEnd)Point(segment,6,vaporEnd->world.translate);
        if(p.IsBeamProjectile())Point(segment,9,static_cast<RE::BeamProjectile&>(p).launchData.origin);CorePoint(segment,12,owner.impact);
        Label(segment,"visual-segment-nodes phase={} owner={} serial={} root={} BeamEnd={} Lightning02SmokeBullets={} visited={} limited={} positions=root[0:3],beam[3:6],vapor[6:9],launch[9:12],impact[12:15] not-pixel-proof",
            Safe(phase),owner.id,owner.serial,ObjectID(root),ObjectID(beamEnd),ObjectID(vaporEnd),count,count==visited.size());Diagnostics::Publish(segment);
    }catch(...){}
}
void VisualDiagnosticEnd(RE::Projectile& p,const char* phase) noexcept {
    if(!Diagnostics::Active())return;Guard guard;if(!guard.entered)return;
    try{std::scoped_lock lock(mutex);auto& o=OwnerFor(p);Life(o,"projectile-lifecycle-callback",phase);o.ended=true;}catch(...){}
}
void VisualDiagnosticReset() noexcept {
    if(!Diagnostics::Active())return;Guard guard;if(!guard.entered)return;
    try{std::scoped_lock lock(mutex);for(const auto& o:owners)if(o.id&&!o.ended)Life(o,"registry-reset","reset");owners={};objects={};}catch(...){}
}
}
