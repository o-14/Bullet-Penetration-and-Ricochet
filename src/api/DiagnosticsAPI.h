#pragma once
#include <cstdint>
#include <type_traits>

namespace BPR::Diagnostics
{
    inline constexpr std::uint32_t kAPIVersion = 1;
    enum class Kind : std::uint32_t {
        Configuration, Impact, Decision, Ray, Launch, Visual, Rejected, Reset, Detail
    };
    // No borrowed strings, dereferenceable engine pointers, STL objects or
    // runtime-dependent layouts cross this DLL boundary. Visual probe labels
    // may carry opaque address tokens for correlation; the companion never
    // dereferences them. Payload meanings are documented with the probes.
    struct Event {
        std::uint32_t size{sizeof(Event)};
        Kind kind{};
        std::uint64_t chain{};
        std::uint32_t handle{}, projectile{}, ammo{}, material{};
        std::uint32_t integers[16]{};
        float numbers[32]{};
        char label[2048]{};
    };
    using Sink = void (*)(const Event*) noexcept;
    struct API {
        std::uint32_t size;
        std::uint32_t version;
        bool (*subscribe)(Sink) noexcept;
        void (*unsubscribe)(Sink) noexcept;
    };
    using GetAPI = const API* (*)(std::uint32_t) noexcept;
    static_assert(std::is_trivially_copyable_v<Event>);
}
