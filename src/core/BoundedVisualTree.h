#pragma once
#include <array>
#include <cstddef>
#include <span>

namespace BPR::Core {
    // A union of several per-projectile render roots. Deduplication must happen
    // BEFORE culling: a shared child must retain its pre-suppression state once.
    template<class Node,std::size_t Capacity=128,std::size_t EdgeBudget=2048>
    struct VisualTree {
        std::array<Node*,Capacity> nodes{};
        std::size_t size{},edges{};
        bool limited{};
    };
    template<class Node,std::size_t Capacity=128,std::size_t EdgeBudget=2048,class Children>
    [[nodiscard]] VisualTree<Node,Capacity,EdgeBudget> CollectVisualTree(
        std::span<Node* const> roots,Children&& children) noexcept {
        VisualTree<Node,Capacity,EdgeBudget> result;
        auto append=[&](Node* node){
            if(result.edges==EdgeBudget){result.limited=true;return false;}
            ++result.edges;
            if(!node)return true;
            for(std::size_t i=0;i<result.size;++i)if(result.nodes[i]==node)return true;
            if(result.size==Capacity){result.limited=true;return false;}
            result.nodes[result.size++]=node;return true;
        };
        for(auto* root:roots)if(!append(root))break;
        for(std::size_t i=0;i<result.size&&!result.limited;++i)children(result.nodes[i],append);
        return result;
    }
}
