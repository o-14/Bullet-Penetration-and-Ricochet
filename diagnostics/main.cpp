#include <RE/Fallout.h>
#include <F4SE/F4SE.h>
#include "api/DiagnosticsAPI.h"
#include "config/IniDocument.h"
#include "runtime/SupportedRuntimes.h"
#include <Windows.h>
#include <ShlObj.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <string_view>
#include <thread>

namespace {
    using namespace BPR::Diagnostics;
    const API* api{};
    std::mutex mutex;
    std::mutex outputMutex;
    std::condition_variable wake;
    struct Queued {Event event;std::uint64_t sequence, microseconds;};
    std::deque<Queued> queue;
    std::uint64_t sequence{};
    std::atomic_uint64_t dropped{};
    std::atomic_uint64_t filteredObjectDetails{};
    std::atomic_bool capped{};
    std::uint32_t maxEvents=50000, categoryMask=0x1FF;
    bool objectDetails=true;
    std::ofstream output;
    std::jthread worker;
    void Receive(const Event* event) noexcept {
        if(capped.load(std::memory_order_relaxed) || !event || event->size!=sizeof(Event) ||
           static_cast<unsigned>(event->kind)>=9 ||
           (categoryMask & (1U<<static_cast<unsigned>(event->kind)))==0) return;
        // Keep root/endpoint/state and gameplay evidence under automatic-fire
        // load while intentionally omitting verbose object walks. This check
        // precedes the queue lock/copy; it is not overflow or lost evidence in
        // the selected compact capture contract. Never dereference a token.
        if(!objectDetails && event->kind==Kind::Visual){
            const std::string_view label{event->label,sizeof(event->label)};
            if(label.starts_with("visual-object ") || label.starts_with("visual-controller ") ||
               label.starts_with("visual-life ") || label.starts_with("stock-render-roots") ||
               label.starts_with("post-load-root")){
                filteredObjectDetails.fetch_add(1,std::memory_order_relaxed);
                return;
            }
        }
        try {
            std::scoped_lock lock(mutex);
            if(queue.size()>=4096) {++dropped; return;}
            const auto now=std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
            queue.push_back({*event,++sequence,static_cast<std::uint64_t>(now)});
        } catch(...) {++dropped;}
    }
    void Write(const Queued& item) {
        const auto& e=item.event;
        static constexpr const char* names[]{"configuration","impact","decision","ray","launch","visual","rejected","reset","detail"};
        const auto index=static_cast<unsigned>(e.kind);
        output<<"{\"sequence\":"<<item.sequence<<",\"microseconds\":"<<item.microseconds
              <<",\"event\":\""<<(index<9?names[index]:"unknown")<<"\",\"chain\":"<<e.chain
              <<",\"handle\":"<<e.handle<<",\"projectile\":"<<e.projectile
              <<",\"ammo\":"<<e.ammo<<",\"material\":"<<e.material<<",\"integers\":[";
        for(unsigned i=0;i<16;++i) output<<(i?",":"")<<e.integers[i];
        output<<"],\"numbers\":[";
        for(unsigned i=0;i<32;++i) {
            output<<(i?",":"");
            if(std::isfinite(e.numbers[i])) output<<e.numbers[i]; else output<<"null";
        }
        output<<"],\"label\":\"";
        for(char c:e.label) {if(!c)break; if(c=='"'||c=='\\')output<<'\\'; if(static_cast<unsigned char>(c)>=32)output<<c;}
        output<<"\"}\n";
    }
    void Attach(F4SE::MessagingInterface::Message* message) {
        if(!message || message->type!=F4SE::MessagingInterface::kPostLoad || api) return;
        std::scoped_lock outputLock(outputMutex);
        const auto module=GetModuleHandleW(L"BPR.dll");
        const auto getter=module?reinterpret_cast<GetAPI>(GetProcAddress(module,"BPR_GetDiagnosticsAPI")):nullptr;
        api=getter?getter(kAPIVersion):nullptr;
        if(!api || api->size!=sizeof(API) || api->version!=kAPIVersion || !api->subscribe(Receive)) {
            output<<"diagnostics API unavailable/incompatible; no engine hooks installed\n";output.flush();api=nullptr;
        } else {output<<"BPR diagnostics API v1 attached; no gameplay hooks installed\n";output.flush();}
    }
}
F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* f4se) {
    F4SE::Init(f4se,{.logName="BPRDiagnostics-loader"});
    if(!BPR::Runtime::SupportsRuntime(f4se->RuntimeVersion())) return false;
    PWSTR documents{};
    if(FAILED(SHGetKnownFolderPath(FOLDERID_Documents,0,nullptr,&documents)))return false;
    const auto folder=std::filesystem::path(documents)/"My Games"/F4SE::GetSaveFolderName()/"F4SE";
    CoTaskMemFree(documents);
    BPR::Config::IniDocument settings;
    (void)settings.Load("Data/F4SE/Plugins/BPRDiagnostics.ini");
    if(auto text=settings.Find("Diagnostics","MaxEvents")) {
        std::uint32_t value{};if(BPR::Config::ParseUnsigned(*text,value))maxEvents=std::clamp(value,100U,1000000U);
    }
    if(auto text=settings.Find("Diagnostics","CategoryMask")) {
        std::uint32_t value{};if(BPR::Config::ParseUnsigned(*text,value))categoryMask=value&0x1FFU;
    }
    if(auto text=settings.Find("Diagnostics","ObjectDetails")) {
        bool value{};if(BPR::Config::ParseBool(*text,value))objectDetails=value;
    }
    output.open(folder/"BPRDiagnostics.log",std::ios::trunc);
    if(!output) return false;
    output<<"BPRDiagnostics capture ObjectDetails="<<(objectDetails?"true":"false")<<"\n";
    output<<"BPRDiagnostics 3.2.0 runtime="<<f4se->RuntimeVersion().string()<<" maxEvents="<<maxEvents<<"\n";output.flush();
    worker=std::jthread([](std::stop_token stop){
        std::uint32_t written=0;
        while(!stop.stop_requested()) {
            std::deque<Queued> pending;
            {std::unique_lock lock(mutex);wake.wait_for(lock,std::chrono::milliseconds(100));pending.swap(queue);}
            std::scoped_lock outputLock(outputMutex);
            for(const auto& event:pending) {
                if(written<maxEvents){Write(event);++written;}
                else if(!capped.exchange(true)){
                    output<<"{\"captureLimitReached\":true}\n";
                    if(api)api->unsubscribe(Receive);
                }
            }
            if(auto count=dropped.exchange(0))output<<"{\"dropped\":"<<count<<"}\n";
            if(auto count=filteredObjectDetails.exchange(0,std::memory_order_relaxed))
                output<<"{\"filteredObjectDetails\":"<<count<<"}\n";
            output.flush();
        }
    });
    return F4SE::GetMessagingInterface()->RegisterListener(Attach);
}
F4SE_PLUGIN_QUERY(const F4SE::QueryInterface* f4se,F4SE::PluginInfo* info) {
    if(!f4se||!info||f4se->IsEditor())return false;
    info->infoVersion=F4SE::PluginInfo::kVersion;info->name="BPRDiagnostics";
    info->version=REL::Version{3,2,0,0}.pack();return BPR::Runtime::SupportsRuntime(f4se->RuntimeVersion());
}
