#pragma once
#include <D2RLPlugin/api.h>
#include <cstddef>
#include <cstdint>

// Optional client for I Hate TOMLs' documented settings-menu v1 interface.
// Wire declarations follow its public integration header; connection handling
// belongs to this plugin. No IHT implementation or configuration is changed.
namespace CustomLootFilter::Iht {
using OpenFn=void(__cdecl*)(void*) noexcept;
struct InterfaceInfo {std::uint32_t structSize,flags;OpenFn open;void* user;};
struct ClientInfo;
struct MenuService {
    std::uint32_t serviceSize,serviceVersion;
    std::uint64_t (__cdecl* registerClient)(const D2RL::PluginContext*,const ClientInfo*) noexcept;
    void (__cdecl* unregisterClient)(std::uint64_t) noexcept;
    void (__cdecl* valueChanged)(std::uint64_t,const char*) noexcept;
    void (__cdecl* open)(std::uint64_t) noexcept;
    std::uint64_t (__cdecl* registerInterface)(const D2RL::PluginContext*,const InterfaceInfo*) noexcept;
};
static_assert(sizeof(InterfaceInfo)==24 && sizeof(MenuService)==48);
static_assert(offsetof(MenuService,registerInterface)==40);

class Connection {
public:
    bool Start(const D2RL::PluginContext* context,OpenFn open,void* user=nullptr) noexcept {
        Stop();
        if(!context || !open)return false;
        context_=context;interface_={sizeof(InterfaceInfo),0,open,user};
        if(context_->QueryService(&communication_)!=D2RL::ServiceQueryResult::Success
            || !D2RL::HasPluginCommunicationServiceField(communication_,D2RL::PluginCommunicationServiceRequiredSize)
            || !communication_->acquireService || !communication_->releaseService) {
            communication_=nullptr;return false;
        }
        if(TryRegister())return true;
        // A later-loading IHT publishes its service before DataTablesLoaded.
        constexpr auto required=offsetof(D2RL::LifecycleService,unregisterDataTablesLoadedListener)
            +sizeof(D2RL::LifecycleService::unregisterDataTablesLoadedListener);
        if(context_->QueryService(&lifecycle_)==D2RL::ServiceQueryResult::Success
            && D2RL::HasLifecycleServiceField(lifecycle_,required)
            && lifecycle_->registerDataTablesLoadedListener && lifecycle_->unregisterDataTablesLoadedListener) {
            const D2RL::Lifecycle::DataTablesLoadedListener listener{
                .structSize=sizeof(listener),.callback=AfterLoad,.userData=this};
            (void)lifecycle_->registerDataTablesLoadedListener(context_,&listener,&listener_);
        } else lifecycle_=nullptr;
        return false;
    }
    bool Registered() const noexcept {return registration_!=0;}
    void Stop() noexcept {
        if(listener_ && lifecycle_)(void)lifecycle_->unregisterDataTablesLoadedListener(context_,listener_);
        listener_=0;
        if(registration_ && menu_)menu_->unregisterClient(registration_);
        registration_=0;(void)menu_.Reset();
        context_=nullptr;communication_=nullptr;lifecycle_=nullptr;retried_=false;
    }
private:
    bool TryRegister() noexcept {
        if(registration_)return true;
        if(D2RL::PluginCommunication::Acquire(context_,communication_,"i-hate-tomls","settings-menu",1,
                sizeof(MenuService),&menu_)!=D2RL::PluginCommunication::Result::Success)return false;
        if(menu_ && menu_.Size()>=sizeof(MenuService) && menu_.Version()>=1
            && menu_->serviceSize>=sizeof(MenuService) && menu_->serviceVersion>=1
            && menu_->registerInterface && menu_->unregisterClient)
            registration_=menu_->registerInterface(context_,&interface_);
        if(!registration_)(void)menu_.Reset();
        return Registered();
    }
    static void __cdecl AfterLoad(const D2RL::PluginContext*,const D2RL::Lifecycle::DataTablesLoadedEvent*,void* user) noexcept {
        auto& self=*static_cast<Connection*>(user);
        if(!self.retried_) {self.retried_=true;(void)self.TryRegister();}
    }
    const D2RL::PluginContext* context_{};
    const D2RL::PluginCommunicationService* communication_{};
    const D2RL::LifecycleService* lifecycle_{};
    D2RL::Lifecycle::ListenerHandle listener_{};
    D2RL::PluginCommunication::ServiceLease<MenuService> menu_;
    InterfaceInfo interface_{};
    std::uint64_t registration_{};
    bool retried_{};
};
}
