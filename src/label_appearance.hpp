bool LabelAppearanceVerified{};
std::size_t LabelColorMarker(std::string_view text) noexcept {
    if(text.starts_with("\xEE\x81\xBE") || text.starts_with("\xC3\xBF" "c"))return text.size()>3?3:0;
    if(text.starts_with("\xFF" "c"))return text.size()>2?2:0;
    return 0;
}
float AnimationOpacity(LabelAnimation mode,std::uint64_t time) noexcept {
    if(mode==LabelAnimation::Flash)return (time/500)%2?0.0f:1.0f;
    if(mode==LabelAnimation::Pulse || mode==LabelAnimation::RainbowPulse) {
        const auto period=mode==LabelAnimation::RainbowPulse?6000u:1800u;
        return 0.25f+0.75f*(0.5f+0.5f*std::cos(static_cast<float>(time%period)*6.28318530718f/period));
    }
    return 1.0f;
}
bool RainbowAnimation(LabelAnimation mode) noexcept {
    return mode==LabelAnimation::Rainbow || mode==LabelAnimation::RainbowPulse || mode==LabelAnimation::RainbowSweep;
}
std::array<float,4> AnimatedRgba(std::array<float,4> color,LabelAnimation mode,std::uint64_t time,float position=0) noexcept {
    if(RainbowAnimation(mode)) {
        float hue=mode==LabelAnimation::RainbowPulse?static_cast<float>(time%12000)/12000.0f:static_cast<float>(time%4200)/4200.0f;
        if(mode==LabelAnimation::RainbowSweep)hue=position-static_cast<float>(time%6000)/6000.0f;
        const float h=(hue-std::floor(hue))*6;const int sector=std::min(5,static_cast<int>(h));
        const float f=h-sector;const std::array<std::array<float,3>,6> rgb{{{1,f,0},{1-f,1,0},{0,1,f},{0,1-f,1},{f,0,1},{1,0,1-f}}};
        std::copy(rgb[sector].begin(),rgb[sector].end(),color.begin());
    }
    color[3]*=AnimationOpacity(mode,time);return color;
}
std::size_t LabelGlyphCount(std::string_view text) noexcept {
    std::size_t count{};
    for(std::size_t i=0;i<text.size();)if(const auto marker=LabelColorMarker(text.substr(i)))i+=marker+1;
        else {if((static_cast<unsigned char>(text[i])&0xc0)!=0x80)++count;++i;}
    return count;
}
struct TextAnimationState {LabelAnimation mode{};std::uint64_t time{},session{};std::size_t glyphs{},index{};};
thread_local TextAnimationState PaintingLabel;
bool SmoothTextVerified{};void* OriginalLabelGlyph{};
using PaintGlyphFn=void(__fastcall*)(const void*,float,float,const float*) noexcept;
struct ScopedTextAnimation {
    TextAnimationState previous=PaintingLabel;
    ScopedTextAnimation(LabelAnimation mode,std::uint64_t time,std::size_t glyphs=0) noexcept {PaintingLabel={mode,time,Session.load(),glyphs,0};}
    ~ScopedTextAnimation(){PaintingLabel=previous;}
};
struct ScopedLabelFlash {
    char* text{};char first{};
    ScopedLabelFlash(const void* value,bool hidden) noexcept {
        if(hidden && Read(reinterpret_cast<std::uintptr_t>(value),first)) {text=static_cast<char*>(const_cast<void*>(value));*text=0;}
    }
    ~ScopedLabelFlash(){if(text)*text=first;}
};
#include "preview_paint.hpp"
void PaintLabelGlyphAt(std::uintptr_t caller,const void* glyph,float x,float y,const float* color) noexcept {
    std::array<float,4> tint{};const float* used=color;
    if(SmoothTextVerified && Active.load() && PaintingLabel.session && PaintingLabel.session==Session.load()
        && PaintingLabel.mode!=LabelAnimation::None && caller==Native::LabelGlyphReturn
        && color) {
        std::memcpy(tint.data(),color,sizeof(tint));
        if(std::all_of(tint.begin(),tint.end(),[](float v){return std::isfinite(v) && v>=0 && v<=1;})) {
            // Advance in glyph order, without assuming native x coordinates use
            // the same scale as the label rectangle. Never move a glyph.
            const float position=PaintingLabel.glyphs>1?static_cast<float>(PaintingLabel.index)/(PaintingLabel.glyphs-1):0.5f;
            ++PaintingLabel.index;tint=AnimatedRgba(tint,PaintingLabel.mode,PaintingLabel.time,position);used=tint.data();
        }
    }
    if(used==color && caller==Native::LabelGlyphReturn)if(const auto preview=PreviewGlyphColor(color,GetTickCount64(),x,y)) {tint=*preview;used=tint.data();}
    reinterpret_cast<PaintGlyphFn>(OriginalLabelGlyph)(glyph,x,y,used);
}
bool PaintRainbowBackground(const GroundLabelRect& rect,const std::array<float,4>& base,std::uint64_t time) noexcept {
    // Reuse the validated label rectangle renderer. All strips share exact
    // integer edges; no native structure or original color buffer is changed.
    if(!DrawLabelRect || !IsHdGraphics || !IsHdGraphics() || rect.width<=0 || rect.width>8192 || rect.height<=0 || rect.height>512
        || rect.topLeft.x < -65536 || rect.topLeft.x > 65536 || rect.topLeft.y < -65536 || rect.topLeft.y > 65536)return false;
    if(!std::all_of(base.begin(),base.end(),[](float v){return std::isfinite(v) && v>=0 && v<=1;}))return false;
    const int strips=std::min(1024,rect.width);
    for(int i=0;i<strips;++i) {
        const auto color=AnimatedRgba(base,LabelAnimation::RainbowSweep,time,(i+0.5f)/strips);
        DrawLabelRect(rect.topLeft.x+rect.width*i/strips,rect.topLeft.y,
            rect.topLeft.x+rect.width*(i+1)/strips,rect.topLeft.y+rect.height,color.data(),1);
    }
    return true;
}
void __fastcall PaintLabelGlyph(const void* glyph,float x,float y,const float* color) noexcept {
    PaintLabelGlyphAt(reinterpret_cast<std::uintptr_t>(_ReturnAddress())-Context->exeBase,glyph,x,y,color);
}
struct NativeLabelExtent {std::string text;int width{},height{};float scale{};std::uint64_t session{};};
std::mutex LabelExtentMutex;std::array<NativeLabelExtent,32> LabelExtents;std::size_t LabelExtentNext{};
std::atomic_bool CaptureLabelExtents{};
float(__fastcall* LabelUiScale)() noexcept{};
std::string PlainLabelText(std::string_view value) {
    std::string plain;for(std::size_t i=0;i<value.size();)if(const auto marker=LabelColorMarker(value.substr(i)))i+=marker+1;else plain+=value[i++];return plain;
}
void RememberLabelExtent(const GroundLabelRect& rect,const void* source) noexcept {
    if(!CaptureLabelExtents.load(std::memory_order_relaxed) || !LabelUiScale || !IsHdGraphics || !IsHdGraphics() || rect.width<=0 || rect.width>8192 || rect.height<=0 || rect.height>512)return;
    std::array<char,GroundLabelCapacity> value{};if(!ReadBytes(reinterpret_cast<std::uintptr_t>(source),value.data(),value.size()))return;
    const auto* end=static_cast<const char*>(std::memchr(value.data(),0,value.size()));if(!end)return;
    const auto scale=LabelUiScale();if(!std::isfinite(scale) || scale<0.1f || scale>8)return;
    try {
        auto text=PlainLabelText(std::string_view(value.data(),end-value.data()));std::lock_guard lock(LabelExtentMutex);
        auto it=std::find_if(LabelExtents.begin(),LabelExtents.end(),[&](const auto& entry){return entry.text==text;});
        if(it==LabelExtents.end())it=LabelExtents.begin()+(LabelExtentNext++%LabelExtents.size());
        *it={std::move(text),rect.width,rect.height,scale,Session.load()};
    }catch(...){}
}
std::optional<NativeLabelExtent> LabelExtentFor(std::string_view text) {
    std::lock_guard lock(LabelExtentMutex);for(const auto& entry:LabelExtents)if(entry.session==Session.load() && entry.text==text)return entry;return {};
}
