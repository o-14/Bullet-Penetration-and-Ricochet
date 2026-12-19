#pragma once
#include "api/DiagnosticsAPI.h"
#include <algorithm>
#include <cstring>
#include <string_view>
#include <format>
namespace BPR::Diagnostics {
    [[nodiscard]] bool Active() noexcept;
    void Publish(const Event&) noexcept;
    inline void Label(Event& event, std::string_view label) noexcept {
        const auto count=std::min(label.size(),sizeof(event.label)-1);
        std::memcpy(event.label,label.data(),count);
        event.label[count]=0;
    }
    // Legacy diagnostic probes are routed only to an installed companion.
    // No logger, formatting, filesystem operation or allocation when absent.
    template<class... Args> void Trace(std::format_string<Args...> format, Args&&... args) noexcept {
        if(!Active())return;
        try {
            Event event{.kind=Kind::Detail};
            auto result=std::format_to_n(event.label,sizeof(event.label)-1,format,std::forward<Args>(args)...);
            event.label[std::min<std::size_t>(result.size,sizeof(event.label)-1)]=0;
            Publish(event);
        } catch(...) {}
    }
}
