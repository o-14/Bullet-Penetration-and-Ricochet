#include "runtime/Diagnostics.h"
#include <atomic>
namespace BPR::Diagnostics {
    namespace {
        std::atomic<Sink> sink{};
        bool Subscribe(Sink value) noexcept {
            Sink expected=nullptr;
            return value && (sink.compare_exchange_strong(expected,value) || expected==value);
        }
        void Unsubscribe(Sink value) noexcept { sink.compare_exchange_strong(value,nullptr); }
        const API api{sizeof(API),kAPIVersion,Subscribe,Unsubscribe};
    }
    bool Active() noexcept { return sink.load(std::memory_order_acquire)!=nullptr; }
    void Publish(const Event& event) noexcept {
        if(const auto callback=sink.load(std::memory_order_acquire)) callback(&event);
    }
}
extern "C" __declspec(dllexport) const BPR::Diagnostics::API*
BPR_GetDiagnosticsAPI(std::uint32_t version) noexcept {
    return version==BPR::Diagnostics::kAPIVersion ? &BPR::Diagnostics::api : nullptr;
}
