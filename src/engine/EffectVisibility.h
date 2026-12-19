#pragma once
#include <RE/N/NiAVObject.h>
#include <RE/N/NiNode.h>
#include <array>
#include <cstddef>
#include <utility>
#include <span>
#include "core/BoundedVisualTree.h"

namespace BPR::Engine {
    // Only owns AppCulled changes on this projectile's visual subtree. No
    // shader alpha/material mutations, controller removal or shared-form edits.
    class EffectVisibility {
        struct Saved {RE::NiPointer<RE::NiAVObject> object;bool culled{};};
        std::array<Saved,128> saved{};
        std::size_t count{};
        static auto Collect(std::span<RE::NiAVObject* const> roots) noexcept {
            return Core::CollectVisualTree<RE::NiAVObject>(roots,[](auto* object,auto&& append){
                if(auto* node=object->IsNode())
                    for(std::uint16_t j=0;j<node->children.size();++j)
                        if(!append(node->children[j].get()))break;
            });
        }
        void LearnUnculls() noexcept {
            // False cannot be our suppression write. Preserve the latest
            // engine intent rather than a stale, pre-initialization hidden bit.
            for(std::size_t i=0;i<count;++i)
                if(saved[i].object && !saved[i].object->GetAppCulled())saved[i].culled=false;
        }
    public:
        EffectVisibility()=default;
        EffectVisibility(const EffectVisibility&)=delete;
        EffectVisibility& operator=(const EffectVisibility&)=delete;
        EffectVisibility(EffectVisibility&& other) noexcept:
            saved(std::move(other.saved)),count(std::exchange(other.count,0)){}
        EffectVisibility& operator=(EffectVisibility&& other) noexcept {
            if(this!=&other){Restore();saved=std::move(other.saved);count=std::exchange(other.count,0);}
            return *this;
        }
        struct Result {std::size_t visited{},hidden{},saved{},geometry{},hiddenGeometry{};bool limited{};};
        static Result Inspect(RE::NiAVObject* root) noexcept {
            std::array<RE::NiAVObject*,1> roots{root};return Inspect(roots);
        }
        static Result Inspect(std::span<RE::NiAVObject* const> roots) noexcept {
            const auto nodes=Collect(roots);Result result;
            result.visited=nodes.size;result.limited=nodes.limited;
            for(std::size_t i=0;i<nodes.size;++i){
                auto* object=nodes.nodes[i];const bool hidden=object->GetAppCulled();
                result.hidden+=hidden?1U:0U;
                if(object->IsGeometry()){++result.geometry;result.hiddenGeometry+=hidden?1U:0U;}
            }
            return result;
        }
        Result Hide(std::span<RE::NiAVObject* const> roots) noexcept {
            Result result;
            LearnUnculls();
            const auto nodes=Collect(roots);result.limited=nodes.limited;
            // Collect flags before setting a parent: a subclass may propagate
            // its cull call into children, and those prior states matter.
            for(std::size_t i=0;i<nodes.size;++i){
                auto* object=nodes.nodes[i];
                std::size_t known=0;
                while(known<count && saved[known].object.get()!=object)++known;
                if(known==count){
                    if(count==saved.size()){result.limited=true;continue;}
                    saved[count++]={object,object->GetAppCulled()};
                }
            }
            for(std::size_t i=0;i<count;++i){
                if(saved[i].object)saved[i].object->SetAppCulled(true);
            }
            result.visited=nodes.size;result.saved=count;
            for(std::size_t i=0;i<nodes.size;++i)result.hidden+=nodes.nodes[i]->GetAppCulled()?1U:0U;
            return result;
        }
        void Restore() noexcept {
            LearnUnculls();
            // Parents first, then explicit child states, for propagating nodes.
            for(std::size_t i=0;i<count;++i){
                if(saved[i].object)saved[i].object->SetAppCulled(saved[i].culled);
            }
            Clear();
        }
        void Clear() noexcept {for(std::size_t i=0;i<count;++i)saved[i]={};count=0;}
        [[nodiscard]] bool Active()const noexcept{return count!=0;}
    };
}
