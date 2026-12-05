#include "preview_native_contract.hpp"
// Preview colors are applied at paint time. Its SDK panel, font layout and
// clipping widget remain alive throughout animation; native data is read only.
struct PreviewPaintState {
    std::uint64_t session{};LabelAnimation text{},background{};
    std::array<float,4> fill{0,0,0,0.5f};
    std::vector<std::array<float,4>> ink;
    int left{},top{},right{},bottom{};float scale=1;bool bounded{};
};
std::atomic<std::shared_ptr<const PreviewPaintState>> PreviewPaint;
bool PreviewPaintVerified{};void* OriginalPreviewRectangle{};
constexpr std::array<float,4> PreviewBackgroundMarker{248/255.0f,246/255.0f,241/255.0f,1};
std::array<float,4> PreviewGlyphMarker(std::size_t index,bool shadow=false) noexcept {
    return {(shadow?249.0f:250.0f)/255.0f,246/255.0f,static_cast<float>(index+17)/255.0f,1};
}
bool SamePreviewMarker(const float* color,const std::array<float,4>& marker) noexcept {
    return color && std::equal(marker.begin(),marker.end(),color,[](float a,float b){return std::isfinite(b) && std::abs(a-b)<0.00001f;});
}
std::optional<std::array<float,4>> PreviewGlyphColor(const float* color,std::uint64_t now,float x,float y) noexcept {
    if(!PreviewPaintVerified || !SmoothTextVerified || !Active.load() || !color)return {};
    if(std::abs(color[1]-246/255.0f)>0.00001f || std::abs(color[3]-1)>0.00001f
        || (std::abs(color[0]-250/255.0f)>0.00001f && std::abs(color[0]-249/255.0f)>0.00001f))return {};
    if(!std::all_of(color,color+4,[](float v){return std::isfinite(v) && v>=0 && v<=1;}))return {};
    const auto state=PreviewPaint.load();if(!state || !state->session || !state->bounded || state->session!=Session.load())return {};
    if(!IsHdGraphics || !IsHdGraphics() || !std::isfinite(state->scale) || state->scale<0.1f || state->scale>8)return {};
    const auto inside=[&](float a,float b){return std::isfinite(a) && std::isfinite(b) && a>=state->left-4 && a<=state->right+4 && b>=state->top-4 && b<=state->bottom+4;};
    if(!inside(x,y) && !inside(x*state->scale,y*state->scale) && !inside(x/state->scale,y/state->scale))return {};
    const auto index=static_cast<int>(std::lround(color[2]*255))-17;
    if(index<0 || static_cast<std::size_t>(index)>=state->ink.size())return {};
    const bool shadow=SamePreviewMarker(color,PreviewGlyphMarker(index,true));
    if(!shadow && !SamePreviewMarker(color,PreviewGlyphMarker(index)))return {};
    if(shadow)return std::array<float,4>{0,0,0,state->text==LabelAnimation::Flash?AnimationOpacity(state->text,now):1};
    return AnimatedRgba(state->ink[index],state->text,now,state->ink.size()>1?static_cast<float>(index)/(state->ink.size()-1):0.5f);
}
void PaintPreviewRectangleAt(std::uintptr_t caller,int left,int top,int right,int bottom,const float* color,int mode,std::uint64_t now) noexcept {
    const auto original=reinterpret_cast<DrawLabelRectFn>(OriginalPreviewRectangle);
    if(PreviewPaintVerified && Active.load() && caller==0x85a525 && SamePreviewMarker(color,PreviewBackgroundMarker)) {
        const auto state=PreviewPaint.load();
        if(state && state->session==Session.load() && state->bounded && IsHdGraphics && IsHdGraphics() && left==state->left && top==state->top
            && right==state->right && bottom==state->bottom && right>left && bottom>top) {
            if(state->background==LabelAnimation::RainbowSweep) {
                const int strips=std::min(1024,right-left);
                for(int i=0;i<strips;++i) {
                    const auto fill=AnimatedRgba(state->fill,state->background,now,(i+0.5f)/strips);
                    original(left+(right-left)*i/strips,top,left+(right-left)*(i+1)/strips,bottom,fill.data(),mode);
                }
            } else {const auto fill=AnimatedRgba(state->fill,state->background,now);original(left,top,right,bottom,fill.data(),mode);}
            return;
        }
    }
    original(left,top,right,bottom,color,mode);
}
void __fastcall PaintPreviewRectangle(int left,int top,int right,int bottom,const float* color,int mode) noexcept {
    PaintPreviewRectangleAt(reinterpret_cast<std::uintptr_t>(_ReturnAddress())-Context->exeBase,left,top,right,bottom,color,mode,GetTickCount64());
}
