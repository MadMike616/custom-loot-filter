#pragma once

// Textbox compatibility path, including navigation normalization when the
// runtime accepts Panels::TextEntry. Owned by the SDK UI thread; routes keys
// solely to our focused native textbox.
// No keystrokes are logged, persisted, or routed from other processes/panels.
namespace EditorKeyboard {
inline std::atomic<HHOOK> hook{};
inline std::atomic_bool enabled{};
inline std::array<std::atomic_bool,256> captured{};
inline std::atomic<DWORD> ownerThread{};
inline void ClearCaptured() noexcept {for(auto& key:captured)key.store(false);}
inline std::uintptr_t (*Focused)() noexcept=EditorNative::FocusedInput;
inline void (*Insert)(std::uintptr_t,const char*) noexcept=EditorNative::Insert;
inline void (*Key)(std::uintptr_t,unsigned,bool) noexcept=EditorNative::Key;
inline bool (*Submit)(std::uintptr_t) noexcept{};
inline bool (*SingleLine)(std::uintptr_t) noexcept{};
inline auto AsyncState=&GetAsyncKeyState;
inline auto KeyboardState=&GetKeyboardState;
inline auto ToggleState=&GetKeyState;
inline auto Translate=&ToUnicodeEx;
inline LRESULT Next(int code,WPARAM message,LPARAM parameter) noexcept {
    return CallNextHookEx(nullptr,code,message,parameter);
}
inline auto Pass=Next;
inline auto RemoveHook=&UnhookWindowsHookEx;
inline HKL HostLayout() noexcept {
    if(GetCurrentThreadId()!=ownerThread || !Active.load() || !Session.load() || !OfflineGame())return nullptr;
    DWORD pid{};const auto foreground=GetForegroundWindow();
    const auto thread=foreground?GetWindowThreadProcessId(foreground,&pid):0;
    return pid==GetCurrentProcessId()?GetKeyboardLayout(thread):nullptr;
}
inline auto Layout=HostLayout;

inline bool IsModifier(unsigned key) noexcept {
    return key==VK_SHIFT || key==VK_LSHIFT || key==VK_RSHIFT || key==VK_CONTROL || key==VK_LCONTROL
        || key==VK_RCONTROL || key==VK_MENU || key==VK_LMENU || key==VK_RMENU
        || key==VK_LWIN || key==VK_RWIN || key==VK_CAPITAL || key==VK_NUMLOCK || key==VK_SCROLL;
}
inline bool IsEditingKey(unsigned key) noexcept {
    return key==VK_BACK || key==VK_DELETE || key==VK_LEFT || key==VK_RIGHT || key==VK_UP
        || key==VK_DOWN || key==VK_HOME || key==VK_END || key==VK_PRIOR || key==VK_NEXT;
}
inline bool Route(std::uintptr_t input,unsigned vk,unsigned scan,HKL layout,bool repeated) noexcept {
    if(!input || vk>255 || IsModifier(vk) || vk==VK_ESCAPE)return false;
    const bool ctrl=(AsyncState(VK_CONTROL)&0x8000)!=0;
    const bool alt=(AsyncState(VK_MENU)&0x8000)!=0;
    const bool windows=(AsyncState(VK_LWIN)&0x8000)!=0 || (AsyncState(VK_RWIN)&0x8000)!=0;
    if(windows || (alt && !ctrl))return false; // Preserve OS/window shortcuts.
    if(vk==VK_RETURN && !ctrl && !alt && Submit && Submit(input))return true;
    if(IsEditingKey(vk) || (ctrl && !alt && (vk=='A'||vk=='C'||vk=='V'||vk=='X'||vk=='Z'||vk=='Y'))) {
        const auto mapped=SingleLine && SingleLine(input)?(vk==VK_UP?VK_HOME:vk==VK_DOWN?VK_END:vk):vk;
        Key(input,mapped,repeated);return true;
    }
    if(ctrl && !alt)return true;
    if(vk>=VK_F1 && vk<=VK_F24)return true;
    if(vk==VK_TAB)return true;
    BYTE state[256]{};
    if(!KeyboardState(state))return true;
    // Low-level callbacks run before the asynchronous state reflects this key.
    state[vk]|=0x80;
    for(const auto key:{VK_SHIFT,VK_LSHIFT,VK_RSHIFT,VK_CONTROL,VK_LCONTROL,VK_RCONTROL,VK_MENU,VK_LMENU,VK_RMENU})
        state[key]=static_cast<BYTE>((state[key]&1)|((AsyncState(key)&0x8000)?0x80:0));
    state[VK_CAPITAL]=static_cast<BYTE>((state[VK_CAPITAL]&0x80)|(ToggleState(VK_CAPITAL)&1));
    std::array<wchar_t,8> wide{};
    const int count=Translate(vk,scan,state,wide.data(),static_cast<int>(wide.size()),0,layout);
    if(count>0) {
        std::array<char,33> utf8{};
        const auto size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),count,utf8.data(),static_cast<int>(utf8.size()-1),nullptr,nullptr);
        if(size>0 && (wide[0]>=L' ' || wide[0]==L'\r' || wide[0]==L'\n')) {
            if(wide[0]==L'\r')utf8[0]='\n';
            Insert(input,utf8.data());
        }
    }
    return true;
}
inline LRESULT CALLBACK Callback(int code,WPARAM message,LPARAM parameter) noexcept {
    const auto* event=reinterpret_cast<const KBDLLHOOKSTRUCT*>(parameter);
    if(code<0 || !event || event->vkCode>255)return Pass(code,message,parameter);
    const auto vk=event->vkCode;
    const bool down=message==WM_KEYDOWN || message==WM_SYSKEYDOWN;
    const bool up=message==WM_KEYUP || message==WM_SYSKEYUP;
    if(up && captured[vk].exchange(false))return 1;
    if(!down || !enabled.load())return Pass(code,message,parameter);
    const auto layout=Layout();
    if(!layout)return Pass(code,message,parameter);
    if(const auto input=Focused()) {
        const bool repeated=captured[vk].load();
        if(Route(input,vk,event->scanCode,layout,repeated)) {captured[vk].store(true);return 1;}
    }
    return Pass(code,message,parameter);
}
inline bool Start() noexcept {
    if(hook.load()) {enabled.store(true);return true;}
    if(!EditorNative::ready)return false;
    // WH_KEYBOARD_LL needs a message pump. Require the SDK UI thread to own
    // the foreground host window before installing on that same thread.
    DWORD pid{};const auto foreground=GetForegroundWindow();
    if(!foreground || GetWindowThreadProcessId(foreground,&pid)!=GetCurrentThreadId()
        || pid!=GetCurrentProcessId())return false;
    HMODULE module{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&Callback),&module))return false;
    if(ownerThread.exchange(GetCurrentThreadId())!=GetCurrentThreadId())ClearCaptured();
    hook.store(SetWindowsHookExW(WH_KEYBOARD_LL,Callback,module,0));
    enabled.store(hook.load()!=nullptr);return enabled.load();
}
inline bool (*InstallHook)() noexcept=Start;
inline bool Refresh() noexcept {
    // Windows can silently remove a low-level hook while the UI thread is
    // busy rebuilding a large native panel. A stored handle is not evidence
    // that it still receives events. Renew only after all widgets are ready.
    enabled.store(false);
    if(const auto previous=hook.exchange(nullptr))RemoveHook(previous);
    if(InstallHook())return true;
    ownerThread.store(0);ClearCaptured();return false;
}
inline void Stop() noexcept {
    enabled.store(false);
    if(const auto previous=hook.exchange(nullptr))RemoveHook(previous);
    ownerThread.store(0);ClearCaptured();
}
}
