#pragma once

// A temporary view override. Never changes a rule, active filter or saved file.
namespace RevealHidden {
inline std::array<std::atomic_uint64_t,3> held{};
inline std::atomic_uint64_t session{};
inline constexpr std::uint64_t RawModifier=1ULL<<63;
inline std::atomic_uint ModifierKey{VK_SHIFT};
inline std::atomic_bool ModifierAvailable{};
inline bool NoModifierInput() noexcept {return false;}
inline bool (*ModifierAllowed)() noexcept=NoModifierInput;
inline auto KeyState=&GetAsyncKeyState;
inline auto PollClock=&GetTickCount64;
inline std::atomic_uint64_t pollAt{};
inline std::atomic_bool observedModifier{},modifierContext{};
inline bool HostForeground() noexcept {
    DWORD pid{};const auto window=GetForegroundWindow();
    return window && GetWindowThreadProcessId(window,&pid) && pid==GetCurrentProcessId();
}
inline auto Foreground=HostForeground;
inline void ResetPoll() noexcept {const auto key=ModifierKey.load();observedModifier=key && (KeyState(static_cast<int>(key))&0x8000);pollAt=0;modifierContext=false;}
inline void Clear() noexcept {for(auto& key:held)key.store(0);session.store(0);ResetPoll();}
inline void ClearModifier() noexcept {for(auto& key:held)if(key.load()&RawModifier)key.store(0);ResetPoll();}
inline void SetModifier(unsigned key) noexcept {ClearModifier();ModifierKey.store(key==VK_SHIFT || key==VK_CONTROL?key:0);ResetPoll();}
inline std::uint64_t Pack(D2RL::Input::Binding binding) noexcept {
    const auto key=static_cast<std::uint32_t>(binding.key),modifier=static_cast<std::uint32_t>(binding.modifier);
    return key && key<=255 && modifier<=3 ? key|(static_cast<std::uint64_t>(modifier)<<32) : 0;
}
inline bool Begin(std::uint64_t binding,bool allow) noexcept {
    if(!allow || !Active.load() || !Session.load())return false;
    if(!Foreground()) {Clear();return false;}
    const auto current=Session.load();if(session.load()!=current)Clear();session.store(current);
    for(auto& key:held)if(key.load()==binding)return true;
    for(auto& key:held) {std::uint64_t empty{};if(key.compare_exchange_strong(empty,binding))return true;}
    return false;
}
inline bool Event(const D2RL::Input::ActionEvent* event,bool allow) noexcept {
    if(!D2RL::Input::HasActionEventField(event,D2RL::Input::ActionEventRequiredSize))return false;
    const auto binding=Pack(event->binding);if(!binding)return false;
    if(event->kind==D2RL::Input::ActionEventKind::Released) {
        for(auto& key:held)if(key.load()==binding)key.store(0);
        return true;
    }
    return event->kind==D2RL::Input::ActionEventKind::Pressed && Begin(binding,allow);
}
inline void ModifierEvent(const D2RL::Input::KeyEvent* event,bool allow) noexcept {
    if(!D2RL::Input::HasKeyEventField(event,D2RL::Input::KeyEventSize))return;
    const auto vk=event->virtualKey;
    const unsigned family=vk==VK_SHIFT || vk==VK_LSHIFT || vk==VK_RSHIFT?VK_SHIFT:
        vk==VK_CONTROL || vk==VK_LCONTROL || vk==VK_RCONTROL?VK_CONTROL:0;
    if(!ModifierAvailable.load() || !allow || !ModifierAllowed()) {ClearModifier();return;}
    if(!family || family!=ModifierKey.load())return;
    if(event->kind==D2RL::Input::KeyEventKind::Down) {(void)Begin(RawModifier|family,true);observedModifier=true;modifierContext=true;}
    // Asynchronous state may still contain this event's pre-release state.
    // Polling in Held handles that frame and either modifier's other side.
    else if(event->kind==D2RL::Input::KeyEventKind::Up && !(KeyState(static_cast<int>(family))&0x8000))ClearModifier();
}
inline void PollModifier() noexcept {
    if(!ModifierAvailable.load() || !ModifierKey.load())return;
    const auto now=PollClock();auto next=pollAt.load();
    if(now<next || !pollAt.compare_exchange_strong(next,now+4))return;
    const auto vk=ModifierKey.load();const bool down=(KeyState(static_cast<int>(vk))&0x8000)!=0;
    const bool was=observedModifier.exchange(down);
    const bool allow=Active.load() && Session.load() && Foreground() && ModifierAllowed();
    modifierContext=allow;
    if(!down || !allow) {for(auto& key:held)if(key.load()&RawModifier)key.store(0);return;}
    if(!was) {(void)Begin(RawModifier|vk,true);modifierContext=allow;observedModifier=down;pollAt=now+4;}
}
inline bool Held() noexcept {
    PollModifier();
    if(!session.load())return false;
    if(!Active.load() || !Session.load() || session.load()!=Session.load() || !Foreground()) {Clear();return false;}
    bool any{};
    for(auto& key:held) {
        const auto binding=key.load();if(!binding)continue;
        if((binding&RawModifier) && (!ModifierAvailable.load() || ModifierKey.load()!=(binding&255) || !modifierContext.load())) {key.store(0);continue;}
        const auto vk=static_cast<int>(binding&255);
        const auto modifier=static_cast<unsigned>(binding>>32);
        const auto modKey=modifier==1?VK_SHIFT:modifier==2?VK_CONTROL:modifier==3?VK_MENU:0;
        if(!(KeyState(vk)&0x8000) || (modKey && !(KeyState(modKey)&0x8000)))key.store(0);
        else any=true;
    }
    if(!any)session.store(0);
    return any;
}
}
