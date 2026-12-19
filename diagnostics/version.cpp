#include <F4SE/F4SE.h>
#include "runtime/SupportedRuntimes.h"
F4SE_PLUGIN_VERSION=[]() noexcept {
    F4SE::PluginVersionData v{};
    v.PluginVersion({3,2,0,0});v.PluginName("BPRDiagnostics");v.AuthorName("o14");
    v.UsesAddressLibrary(true);v.UsesAddressLibraryNG(true);
    v.IsLayoutDependent(true);v.IsLayoutDependentNG(true);
    BPR::Runtime::DeclareSupportedRuntimes(v);return v;
}();
