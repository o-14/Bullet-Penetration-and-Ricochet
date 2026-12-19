#pragma once
#include <atomic>
#include <cstdint>

namespace BPR::Core {
    class LogRateLimit {
        std::atomic_uint64_t state{};
        std::atomic_uint32_t skipped{};
    public:
        static constexpr std::uint32_t kLinesPerSecond=8;
        struct Admission {bool allowed{};std::uint32_t skippedPreviousWindow{};};
        void Reset() noexcept {state.store(0);skipped.store(0);}
        [[nodiscard]] Admission Take(std::uint32_t second) noexcept {
            auto observed=state.load(std::memory_order_relaxed);
            for(unsigned retry=0;retry<4;++retry){
                const auto window=static_cast<std::uint32_t>(observed>>32);
                if(static_cast<std::int32_t>(second-window)<0)break;
                const bool newWindow=window!=second;
                const auto used=newWindow?0U:static_cast<std::uint32_t>(observed);
                if(used>=kLinesPerSecond)break;
                const auto next=(std::uint64_t(second)<<32)|(used+1U);
                if(state.compare_exchange_weak(observed,next,std::memory_order_relaxed))
                    return {true,newWindow?skipped.exchange(0,std::memory_order_relaxed):0};
            }
            skipped.fetch_add(1,std::memory_order_relaxed);
            return {};
        }
    };
}
