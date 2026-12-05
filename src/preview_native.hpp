#include "preview_native_contract.hpp"
namespace PreviewNative {
bool Verified() noexcept {
    return EditorNative::ready && PreviewPaintVerified && std::all_of(std::begin(Checks),std::end(Checks),[](const auto& w){return Context->CheckExpectedBytes(w.rva,w.bytes.data(),static_cast<std::uint32_t>(w.bytes.size()));});
}
std::uintptr_t Panel() noexcept {
    if(!Verified())return 0;
    std::uintptr_t slot{},manager{};if(!Read(CoreBase+0x701bb0,slot) || !Read(slot,manager) || !manager)return 0;
    using Lookup=std::uintptr_t(__fastcall*)(std::uintptr_t,const char*);
    const auto panel=reinterpret_cast<Lookup>(Context->exeBase+0x89f760)(manager,"custom-loot-filter/LootTextPreview");
    std::uint8_t active{},visible{};
    return EditorNative::Named(panel,"custom-loot-filter/LootTextPreview") && Read(panel+0x50,active) && active
        && Read(panel+0x51,visible) && visible?panel:0;
}
std::uintptr_t Child(std::uintptr_t panel,const char* name) noexcept {
    using Lookup=std::uintptr_t(__fastcall*)(std::uintptr_t,const char*);
    const auto child=reinterpret_cast<Lookup>(Context->exeBase+0x855c90)(panel,name);
    if(!EditorNative::Named(child,name))return 0;
    auto ancestor=child;
    for(unsigned depth=0;ancestor && depth<12;++depth) {
        std::uint8_t visible{};if(!Read(ancestor+0x51,visible) || !visible)return 0;
        if(ancestor==panel)return child;
        if(!Read(ancestor+0x30,ancestor))return 0;
    }
    return 0;
}
bool Bind(PreviewPaintState& state) {
    const auto panel=Panel();if(!panel)return false;
    const auto background=Child(panel,"LivePreviewBackground");
    if(!background || !EditorNative::IsType(background,0x1d740c8))return false;
    D2RL::Widgets::Rect rect{};if(!EditorNative::Rectangle(background,rect))return false;
    LabelPoint point{};
    using Origin=LabelPoint*(__fastcall*)(std::uintptr_t,LabelPoint*);
    using Scale=float(__fastcall*)(std::uintptr_t);
    reinterpret_cast<Origin>(Context->exeBase+0x8562f0)(background,&point);
    const auto scale=reinterpret_cast<Scale>(Context->exeBase+0x1e6750)(background);
    if(!std::isfinite(scale) || scale<0.1f || scale>8 || rect.width<1 || rect.width>1400 || rect.height<1 || rect.height>120
        || std::abs(static_cast<std::int64_t>(point.x))>65536 || std::abs(static_cast<std::int64_t>(point.y))>65536)return false;
    for(std::size_t i=0;i<state.ink.size();++i)if(!Child(panel,("LivePreviewTextSpan"+std::to_string(i)).c_str()))return false;
    state.left=point.x;state.top=point.y;state.scale=scale;
    state.right=point.x+static_cast<int>(rect.width*scale);state.bottom=point.y+static_cast<int>(rect.height*scale);
    return state.bounded=state.right>state.left && state.bottom>state.top;
}
}
