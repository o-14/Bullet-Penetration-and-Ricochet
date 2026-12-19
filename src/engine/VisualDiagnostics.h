#pragma once
#include "core/Vector3.h"
#include <cstdint>

namespace RE { class Projectile; class NiAVObject; }
namespace BPR::Engine {
    // Read-only probes. No engine references are retained and no scenegraph
    // mutation or gameplay decision is performed by this module.
    void VisualDiagnosticSnapshot(RE::Projectile&, const char* phase, RE::NiAVObject* root=nullptr) noexcept;
    void VisualDiagnosticBind(RE::Projectile&, std::uint64_t chain, std::uint32_t parentHandle,
        bool continuation, Core::Vector3 impact) noexcept;
    void VisualDiagnosticEnd(RE::Projectile&, const char* phase) noexcept;
    void VisualDiagnosticReset() noexcept;

    // Native PostLoad3D can run inside the launch call, before it returns a
    // handle. A stack-scoped thread-local context preserves that association.
    class VisualDiagnosticLaunchScope {
        std::uint64_t priorChain{};
        std::uint32_t priorParent{};
        Core::Vector3 priorImpact{};
        bool priorActive{};
    public:
        VisualDiagnosticLaunchScope(std::uint64_t chain, std::uint32_t parentHandle, Core::Vector3 impact) noexcept;
        ~VisualDiagnosticLaunchScope();
        VisualDiagnosticLaunchScope(const VisualDiagnosticLaunchScope&)=delete;
        VisualDiagnosticLaunchScope& operator=(const VisualDiagnosticLaunchScope&)=delete;
    };
}
