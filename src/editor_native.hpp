#pragma once
#include "editor_native_contract.hpp"

// Compatibility calls for services absent from the public loader. No hooks,
// patches, SDK-opaque handle casts, or game-version gates. Every call is on the
// SDK UI thread, and only descendants of our currently open panel are changed.
namespace EditorNative {
inline bool ready{};
inline bool hoverReady{};
inline bool Verify() noexcept {
    ready=hoverReady=false;
    if(!Context || !Context->exeBase || !CoreBase)return false;
    for(const auto& w:GameWitnesses) {
        std::array<unsigned char,512> bytes{};
        if(w.bytes.size()>bytes.size() || !ReadBytes(Context->exeBase+w.rva,bytes.data(),w.bytes.size())
            || !std::equal(w.bytes.begin(),w.bytes.end(),bytes.begin()))return false;
    }
    for(const auto& w:CoreWitnesses) {
        std::array<unsigned char,512> bytes{};
        if(w.bytes.size()>bytes.size() || !ReadBytes(CoreBase+w.rva,bytes.data(),w.bytes.size())
            || !std::equal(w.bytes.begin(),w.bytes.end(),bytes.begin()))return false;
    }
    std::uintptr_t lookup{},child{};
    if(!Read(CoreBase+0x7034d8,lookup) || lookup!=Context->exeBase+0x89f760
        || !Read(CoreBase+0x703250,child) || child!=Context->exeBase+0x855c90)return false;
    std::array<unsigned char,sizeof(HoveredBytes)> hover{};
    hoverReady=ReadBytes(Context->exeBase+0x876180,hover.data(),hover.size())
        && std::equal(std::begin(HoveredBytes),std::end(HoveredBytes),hover.begin());
    ready=true;return true;
}
inline bool Named(std::uintptr_t widget,const char* name) noexcept {
    std::uintptr_t pointer{};std::array<char,128> text{};
    const auto size=std::strlen(name)+1;
    return widget && size<=text.size() && Read(widget+8,pointer)
        && ReadBytes(pointer,text.data(),size) && std::memcmp(text.data(),name,size)==0;
}
inline bool IsType(std::uintptr_t widget,std::uintptr_t table) noexcept {
    std::uintptr_t actual{};return Read(widget,actual) && actual==Context->exeBase+table;
}
inline std::uintptr_t Find(const char* name) noexcept {
    if(!ready)return 0;
    std::uintptr_t slot{},manager{};
    if(!Read(CoreBase+0x701bb0,slot) || !Read(slot,manager) || !manager)return 0;
    using Lookup=std::uintptr_t(__fastcall*)(std::uintptr_t,const char*);
    const auto panel=reinterpret_cast<Lookup>(Context->exeBase+0x89f760)(manager,"custom-loot-filter/LootFilterEditor");
    std::uint8_t active{},visible{};
    if(!Named(panel,"custom-loot-filter/LootFilterEditor") || !Read(panel+0x50,active)
        || !Read(panel+0x51,visible) || !active || !visible)return 0;
    const auto child=reinterpret_cast<Lookup>(Context->exeBase+0x855c90)(panel,name);
    return Named(child,name)?child:0;
}
inline bool FocusInput(std::uintptr_t widget) noexcept {
    if(!ready || !widget || !IsType(widget,0x1d77a60))return false;
    std::uintptr_t owner{};std::uint8_t active{},visible{};
    if(!Read(widget+0x550,owner) || !Named(owner,"custom-loot-filter/LootFilterEditor")
        || !Read(owner+0x50,active) || !Read(owner+0x51,visible) || !active || !visible
        || !Read(widget+0x51,visible) || !visible)return false;
    auto ancestor=widget;bool owned=false;
    for(unsigned depth=0;ancestor && depth<12;++depth) {
        if(ancestor==owner) {owned=true;break;}
        if(!Read(ancestor+0x30,ancestor))return false;
    }
    if(!owned)return false;
    for(const auto& w:FocusWitnesses)if(!Context->CheckExpectedBytes(w.rva,w.bytes.data(),static_cast<std::uint32_t>(w.bytes.size())))return false;
    std::uintptr_t router{},manager{},focused{};
    if(!Read(Context->exeBase+0x3440170,router) || !Read(router+0xd0,manager) || !manager)return false;
    // The control setter reads its owning panel at +0x550. The panel setter
    // at 0x8682B0 interprets +0x160 as a saved control pointer and must never
    // receive an InputTextBox (that offset contains unrelated input data).
    using Set=void(__fastcall*)(std::uintptr_t,std::uintptr_t);
    reinterpret_cast<Set>(Context->exeBase+0x868230)(manager,widget);
    return Read(manager+0x190,focused) && focused==widget;
}
inline bool Focus(const char* name) noexcept {
    return FocusInput(Find(name));
}
inline bool Populate(const char* name,const std::string& value) noexcept {
    const auto widget=Find(name);
    if(!widget || !IsType(widget,0x1d77a60) || value.size()>4095)return false;
    struct StringView {const char* text;std::uint64_t length;};
    const StringView text{value.c_str(),value.size()};
    using Set=void(__fastcall*)(std::uintptr_t,const StringView*);
    reinterpret_cast<Set>(Context->exeBase+0x88dff0)(widget,&text);
    return true;
}
inline std::uintptr_t FocusedInput() noexcept {
    if(!ready)return 0;
    std::uintptr_t router{},manager{},input{};
    if(!Read(Context->exeBase+0x3440170,router) || !Read(router+0xd0,manager)
        || !Read(manager+0x190,input) || !input || !IsType(input,0x1d77a60))return 0;
    auto ancestor=input;
    for(unsigned depth=0;ancestor && depth<12;++depth) {
        if(Named(ancestor,"custom-loot-filter/LootFilterEditor")) {
            std::uint8_t active{},visible{};
            return Read(ancestor+0x50,active) && Read(ancestor+0x51,visible) && active && visible?input:0;
        }
        if(!Read(ancestor+0x30,ancestor))return 0;
    }
    return 0;
}
inline std::optional<std::size_t> HoveredRow() noexcept {
    if(!ready || !hoverReady)return {};
    std::uintptr_t router{},manager{},widget{};
    if(!Read(Context->exeBase+0x3440170,router) || !Read(router+0xd0,manager)
        || !Read(manager+0x178,widget) || !widget)return {};
    auto ancestor=widget;bool owned=false;
    for(unsigned depth=0;ancestor && depth<12;++depth) {
        if(Named(ancestor,"custom-loot-filter/LootFilterEditor")) {
            std::uint8_t active{},visible{};
            owned=Read(ancestor+0x50,active) && Read(ancestor+0x51,visible) && active && visible;break;
        }
        if(!Read(ancestor+0x30,ancestor))return {};
    }
    if(!owned)return {};
    std::uintptr_t pointer{};std::array<char,96> text{};
    if(!Read(widget+8,pointer))return {};
    for(std::size_t i=0;i<text.size();++i) {
        if(!Read(pointer+i,text[i]))return {};
        if(!text[i]) {
            const std::string_view name(text.data(),i);
            if(!name.starts_with("RuleRow") || Find(text.data())!=widget)return {};
            const auto end=name.find_first_not_of("0123456789",7);
            if(end==name.npos || end==7 || (name.substr(end)!="Check" && name.substr(end)!="CheckHover"))return {};
            std::int32_t index{};
            if(ParseNumber(name.substr(7,end-7),index) && index>=0)return static_cast<std::size_t>(index);
            return {};
        }
    }
    return {};
}
inline void Insert(std::uintptr_t input,const char* text) noexcept {
    if(!ready || !IsType(input,0x1d77a60))return;
    using Fn=void(__fastcall*)(std::uintptr_t,const char*,bool);
    reinterpret_cast<Fn>(Context->exeBase+0x887b30)(input,text,true);
}
inline void Key(std::uintptr_t input,unsigned key,bool repeated) noexcept {
    if(!ready || !IsType(input,0x1d77a60))return;
    // Native InputKeyEvent fields used by the textbox's own editing handler.
    std::array<unsigned char,64> event{};
    event[0x10]=static_cast<unsigned char>(key);event[0x14]=1;event[0x15]=repeated?1:0;
    using Fn=bool(__fastcall*)(std::uintptr_t,const void*);
    (void)reinterpret_cast<Fn>(Context->exeBase+0x88b280)(input,event.data());
}
inline bool Rectangle(std::uintptr_t widget,D2RL::Widgets::Rect& rect) noexcept {
    if(!ready || !widget)return false;
    using Get=D2RL::Widgets::Rect*(__fastcall*)(std::uintptr_t,D2RL::Widgets::Rect*);
    reinterpret_cast<Get>(Context->exeBase+0x8562a0)(widget,&rect);
    return rect.width>=0 && rect.width<=100000 && rect.height>=0 && rect.height<=100000;
}
inline std::optional<float> Scroll() noexcept {
    const auto controller=Find("RuleScrollController");float value{};
    if(!controller || !IsType(controller,0x1d78848) || !Read(controller+0x5cc,value)
        || !std::isfinite(value) || value<0 || value>1)return std::nullopt;
    return value;
}
inline void RestoreScroll(float value,int width,int height) noexcept {
    const auto controller=Find("RuleScrollController");
    if(!controller || !IsType(controller,0x1d78848) || !std::isfinite(value) || value<0 || value>1)return;
    using Set=void(__fastcall*)(std::uintptr_t,float,bool);
    reinterpret_cast<Set>(Context->exeBase+0x8952b0)(controller,value,true);
    using Child=std::uintptr_t(__fastcall*)(std::uintptr_t,const char*);
    using Position=void(__fastcall*)(std::uintptr_t,int);
    // The stock arrows and thumb have different widths and default origins.
    // Center their actual rectangles on the same track, including hitboxes.
    for(const auto name:{"UpArrow","DownArrow","Bar"}) {
        const auto child=reinterpret_cast<Child>(Context->exeBase+0x855c90)(controller,name);
        D2RL::Widgets::Rect rect{};
        if(!Named(child,name) || !Rectangle(child,rect) || rect.width>width || rect.height>height)continue;
        reinterpret_cast<Position>(Context->exeBase+0x857570)(child,(width-rect.width)/2);
    }
}
}
