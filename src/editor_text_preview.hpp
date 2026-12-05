#include "preview_native.hpp"
namespace EditorTextPreview {
D2RL::Panels::RegistrationHandle panel{};D2RL::Resources::RegistrationHandle resource{};
bool wanted{},loaded{},loadedSelector{},queued{},reported{};std::uintptr_t generation{1};std::uint64_t session{},lastTick{};std::string current;
bool armed{};bool (*BindSurface)(PreviewPaintState&)=PreviewNative::Bind;
struct Result {std::string formatted,warning;};
bool AnimationSelector() noexcept {
    return Draft.page==EditorPage::Appearance && Draft.kind=="label"
        && (Draft.appearanceKind=="animation" || Draft.appearanceKind=="background_animation");
}
bool ActivePage() noexcept {return (Draft.page==EditorPage::Form && Draft.combinedAction) || AnimationSelector();}
Result SelectorSample() {return {"\xEE\x81\xBE" "0PREVIEW",{}};}
char SampleItemColor() {
    const auto qualities=SplitValues(ArrayDisplay(RuleString("qualities")));
    if(qualities.size()==1)switch(ParseQuality(Editor::Unquote(qualities[0]))) {
        case Quality::Magic:return '3';
        case Quality::Set:return '2';
        case Quality::Rare:return '9';
        case Quality::Unique:return UniqueGold;
        case Quality::Crafted:return '@';
        default:break;
    }
    return DefaultTextColor;
}
Result Evaluate(const std::string& value) {
    Result result;const bool label=Draft.kind=="label";
    const auto source=value.empty() && label?std::string("{item}"):value;
    std::string compiled;const auto* error=ConfigReader::ExpandText(source,compiled,label);
    if(error || source.empty()) {result.warning=EditorText(error && std::string_view(error).find("exceeds")!=std::string_view::npos?"CLFPreviewTooLong":"CLFPreviewInvalid");return result;}
    std::uint32_t sample=PackCode("rin");
    const auto codes=SplitValues(ArrayDisplay(RuleString("codes")));if(codes.size()==1)if(const auto code=PackCode(Editor::Unquote(codes[0])))sample=code;
    char name[224]{};const std::string sampleName(ItemReferenceName(sample,name,sizeof(name)));
    char sampleColor=SampleItemColor();
    if(!label)for(const auto& color:NamedColors)if(color.name==Draft.actionColor)sampleColor=color.chatCode;
    result.formatted=ExampleResult(source,!label,sampleName,sampleColor);
    if(source.size()>(label?127:MaxNoticeTemplateBytes) || (label && result.formatted.size()>=GroundLabelCapacity)
        || (!label && result.formatted.size()>=MaxNoticeTemplateBytes*4+224+16))result.warning=EditorText("CLFPreviewTooLong");
    for(std::size_t i=0;i<source.size();++i)if(const auto token=ReadItemTextToken(std::string_view(source).substr(i));token.length && token.code) {
        char resolved[224]{};const auto referenceName=ItemReferenceName(token.code,resolved,sizeof(resolved));
        if(!ItemTextNames.contains(token.code) && referenceName==UnpackCode(token.code).data())result.warning=EditorText("CLFPreviewUnknown")+" "+UnpackCode(token.code).data();
        i+=token.length-1;
    }
    for(auto& c:result.formatted)if(c=='\r' || c=='\n' || c=='\t')c=' ';
    return result;
}
struct Geometry {
    std::string text;bool label{},ready{},calibrated{},native{};
    std::uint64_t session{},started{},created{};int point=40,width=16,height=54,nativeWidth{};float scale{};
};
Geometry geometry;
void PrepareGeometry(const Result& result,std::uint64_t now) {
    const auto text=PlainLabelText(result.formatted);const bool label=Draft.kind=="label";
    const auto actual=label?LabelExtentFor(text):std::nullopt;
    const bool reset=geometry.text!=text || geometry.label!=label || geometry.session!=Session.load()
        || (actual && (!geometry.native || std::abs(geometry.scale-actual->scale)>0.01f));
    if(!reset)return;
    const int point=label?40:24;
    geometry={.text=text,.label=label,.session=Session.load(),.started=now,.point=point,
        .width=std::clamp(static_cast<int>(LabelGlyphCount(result.formatted)*point*0.58f)+8,16,1400),
        .height=std::clamp(static_cast<int>(point*1.35f),24,120)};
    if(actual) {
        geometry.native=true;geometry.scale=actual->scale;
        geometry.nativeWidth=static_cast<int>(std::lround(actual->width/actual->scale));
        geometry.width=std::clamp(geometry.nativeWidth,16,1400);
        geometry.height=std::clamp(static_cast<int>(std::lround(actual->height/actual->scale)),24,120);
    }
    // Keep an unanimated layout alive long enough for native fitToText to settle.
    // A color/animation change never invalidates these dimensions or point size.
    current.clear();
    armed=false;PreviewPaint.store(nullptr);
}
LabelAnimation PreviewMode(const std::string& value) {
    const auto it=std::find(AnimationNames.begin(),AnimationNames.end(),value);return it==AnimationNames.end()?LabelAnimation::None:static_cast<LabelAnimation>(it-AnimationNames.begin());
}
LabelAnimation SelectedMode() {
    for(const auto& choice:EditorChoices)if(choice.checked)return PreviewMode(choice.value);
    return LabelAnimation::None;
}
std::pair<int,int> PreviewExtent(const Result& result) {
    PrepareGeometry(result,GetTickCount64());return {geometry.width,geometry.height};
}
std::string Layout(const Result& result,std::uint64_t now=GetTickCount64()) {
    const bool selector=AnimationSelector();if(!selector)PrepareGeometry(result,now);const bool label=Draft.kind=="label";
    const int width=selector?280:geometry.width,height=selector?64:geometry.height;
    const int left=selector?600:80,top=selector?450:640,point=selector?32:geometry.point;
    // Phase is evaluated by the guarded paint callbacks, never by rebuilding
    // font widgets or replacing the preview's clipping view each frame.
    const bool markers=label && PreviewPaintVerified && armed;
    std::array<float,4> background{0,0,0,0.5f};
    if(label) {if(Draft.actionBackground=="black")background=BlackBackground.rgba;
        for(const auto& color:NamedColors)if(color.name==Draft.actionBackground)background=color.rgba;}
    if(markers)background=PreviewBackgroundMarker;
    auto content=TextWidget("LivePreviewHeading",EditorText("CLFLivePreview"),{left,top-40,selector?280:1400,32},22,false,false,true);
    content+=",{\"type\":\"RectangleWidget\",\"name\":\"LivePreviewBackground\",\"fields\":{\"rect\":"+JsonRect({left,top,width,height})+",\"color\":"+EditorPreview::TintNumbers(background)+"}}";
    if(label)for(const auto& color:NamedColors)if((selector && color.name=="gold") || (!selector && color.name==Draft.actionColor)) {
        const std::array<D2RL::Widgets::Rect,4> edges{{{left,top,width,2},{left,top+height-2,width,2},{left,top+2,2,height-4},{left+width-2,top+2,2,height-4}}};
        for(std::size_t i=0;i<edges.size();++i)content+=",{\"type\":\"RectangleWidget\",\"name\":"+JsonQuote("LivePreviewBorder"+std::to_string(i))+",\"fields\":{\"rect\":"+JsonRect(edges[i])+",\"color\":"+EditorPreview::TintNumbers(color.rgba)+"}}";
    }
    auto text=ExampleWidgets("LivePreviewText",result.formatted,{selector?16:4,0,width-(selector?32:8),height},point,false,false,1,nullptr,label,LabelAnimation::None,0,markers);
    const std::string alignTop="\"v\":\"top\"",center="\"v\":\"center\"";std::size_t at{};
    while((at=text.find(alignTop,at))!=text.npos){text.replace(at,alignTop.size(),center);at+=center.size();}
    content+=",{\"type\":\"ClipViewWidget\",\"name\":\"LivePreviewClip\",\"fields\":{\"rect\":"+JsonRect({left,top,width,height})+",\"clipMouseInput\":false},\"children\":["+text+"]}";
    if(!result.warning.empty())content+=','+TextWidget("LivePreviewWarning",result.warning,{80,770,1400,50},18,false,true,false,false,true,false,true);
    return "{\"type\":\"Panel\",\"name\":\"custom-loot-filter/LootTextPreview\",\"fields\":{\"anchor\":{\"x\":0.5,\"y\":0.5},\"priority\":8501},\"children\":[{\"type\":\"Widget\",\"name\":\"LivePreviewRoot\",\"fields\":{\"rect\":"+JsonRect(selector?D2RL::Widgets::Rect{-780,-410,1560,820}:D2RL::Widgets::Rect{-780,-520,1560,1040})+"},\"children\":["+content+"]}]}";
}
std::array<float,4> SampleInk(char color) {
    switch(color) {
        case 'D':return {199/255.0f,179/255.0f,119/255.0f,1};case '1':return {1,77/255.0f,77/255.0f,1};
        case '2':return {0,1,0,1};case '3':return {105/255.0f,105/255.0f,1,1};case '5':return {105/255.0f,105/255.0f,105/255.0f,1};
        case '@':return {1,168/255.0f,0,1};case '9':return {1,1,100/255.0f,1};case ';':return {174/255.0f,0,1,1};
        case 'O':return {1,128/255.0f,200/255.0f,1};default:return {1,1,1,1};
    }
}
void Publish(const Result& result) {
    if(Draft.kind!="label" || !PreviewPaintVerified || !IsHdGraphics || !IsHdGraphics()) {armed=false;PreviewPaint.store(nullptr);return;}
    auto state=std::make_shared<PreviewPaintState>();state->session=Session.load();
    const bool selector=AnimationSelector();
    state->text=selector?(Draft.appearanceKind=="animation"?SelectedMode():LabelAnimation::None):PreviewMode(Draft.actionAnimation);
    state->background=selector?(Draft.appearanceKind=="background_animation"?SelectedMode():LabelAnimation::None):PreviewMode(Draft.actionBackgroundAnimation);
    if(!selector && !geometry.ready)state->text=state->background=LabelAnimation::None;
    if(Draft.actionBackground=="black")state->fill=BlackBackground.rgba;
    for(const auto& color:NamedColors)if(color.name==Draft.actionBackground)state->fill=color.rgba;
    char color='0';
    for(std::size_t i=0;i<result.formatted.size() && state->ink.size()<128;) {
        const auto rest=std::string_view(result.formatted).substr(i);
        if(const auto marker=LabelColorMarker(rest)) {color=rest[marker];i+=marker+1;}
        else {if((static_cast<unsigned char>(result.formatted[i])&0xc0)!=0x80)state->ink.push_back(SampleInk(color));++i;}
    }
    if(BindSurface(*state)) {armed=true;PreviewPaint.store(std::move(state));}
    else PreviewPaint.store(nullptr);
}
bool Measure(const Result& result) {
    if(geometry.ready || !EditorWidgets || !EditorWidgets->getWidgetRect)return false;
    D2RL::Widgets::WidgetHandle root{};if(EditorWidgets->findPanel(Context,"custom-loot-filter/LootTextPreview",&root)!=D2RL::Widgets::Result::Success)return false;
    int width{};for(int i=0;i<128;++i) {
        D2RL::Widgets::WidgetHandle span{};const auto name="LivePreviewTextSpan"+std::to_string(i);
        if(EditorWidgets->findWidget(Context,root,name.c_str(),&span)!=D2RL::Widgets::Result::Success)break;
        D2RL::Widgets::Rect rect{};if(EditorWidgets->getWidgetRect(Context,span,&rect)!=D2RL::Widgets::Result::Success || rect.width<0 || rect.width>32768)return false;
        width+=rect.width;
    }
    if(width<=0 || width>32768)return false;
    if(geometry.text!=PlainLabelText(result.formatted))return false;
    if(geometry.native && !geometry.calibrated) {
        geometry.calibrated=true;
        const int point=std::clamp(static_cast<int>(std::lround(geometry.point*std::max(8,geometry.nativeWidth-8)/static_cast<float>(width))),12,96);
        if(std::abs(point-geometry.point)>1) {geometry.point=point;current.clear();return true;}
    }
    if(!geometry.native)geometry.width=std::clamp(width+8,16,1400);
    geometry.ready=true;
    return true;
}
void Close(bool ui=true) noexcept {
    PreviewPaint.store(nullptr);
    if(loaded && ui && EditorPanels && panel) {
        (void)EditorPanels->closePanel(Context,panel);
        const D2RL::Widgets::UiAction unload{.structSize=D2RL::Widgets::UiActionSize,.target="PanelManager",.command="UnloadPanel",.text="custom-loot-filter/LootTextPreview"};
        if(EditorWidgets)(void)EditorWidgets->dispatchUiAction(Context,&unload);
    }
    loaded=false;if(resource && EditorResources)(void)EditorResources->unregisterResource(Context,resource);resource=0;current.clear();
}
void Present(const Result& result,std::uint64_t now=GetTickCount64()) {
    const bool selector=AnimationSelector();if(loaded && selector!=loadedSelector)armed=false;if(!selector)PrepareGeometry(result,now);
    if(!selector && !geometry.ready && loaded && !loadedSelector && !current.empty() && now-geometry.created>=100) {
        (void)Measure(result);
        if(!geometry.ready && now-geometry.started>=600)geometry.ready=true;
    }
    const auto json=Layout(result,now);if(json==current){Publish(result);return;}Close();
    const D2RL::Resources::ResourceRegistration registration{.structSize=D2RL::Resources::ResourceRegistrationSize,.path="data/global/ui/layouts/custom-loot-filter/LootTextPreviewhd.json",.bytes=json.data(),.byteCount=json.size()};
    if(EditorResources->registerResource(Context,&registration,&resource)!=D2RL::Resources::Result::Success || EditorPanels->openPanel(Context,panel)!=D2RL::Panels::Result::Success)throw std::runtime_error("Cannot update live text preview");
    loaded=true;loadedSelector=selector;current=json;if(!selector)geometry.created=now;
    Publish(result);
}
void Queue();
void __cdecl Tick(const D2RL::PluginContext*,void* data) noexcept {
    if(reinterpret_cast<std::uintptr_t>(data)!=generation)return;queued=false;
    if(!wanted || !EditorShown || !Active.load() || !session || Session.load()!=session || !OfflineGame() || !ActivePage()) {StopTextPreview();return;}
    D2RL::Panels::PanelInfo info{.structSize=D2RL::Panels::PanelInfoSize};
    if(EditorPanels->getPanelInfo(Context,EditorPanel,&info)!=D2RL::Panels::Result::Success || info.presentationState!=D2RL::Panels::PresentationState::Open) {StopTextPreview();return;}
    try {
        const auto now=GetTickCount64();if(now-lastTick>=33) {
            lastTick=now;D2RL::Widgets::WidgetHandle widget{};char text[4096]{};std::uint32_t required{};
            if(AnimationSelector())Present(SelectorSample());
            else if(EditorWidgets->findWidget(Context,EditorRoot,"Value",&widget)==D2RL::Widgets::Result::Success
                && EditorWidgets->getInputText(Context,widget,text,sizeof(text),&required)==D2RL::Widgets::Result::Success)Present(Evaluate(text));
        }
        Queue();
    }catch(const std::exception& e){if(!reported){Context->LogError(e.what());reported=true;}StopTextPreview();}
}
void Queue() {
    if(queued)return;queued=true;
    if(!Threads || !Threads->runOnUiThread || Threads->runOnUiThread(Context,Tick,reinterpret_cast<void*>(generation))!=D2RL::Threads::Result::Success) {queued=false;throw std::runtime_error("Cannot queue live text preview");}
}
}
bool RegisterTextPreview() {
    if(EditorTextPreview::panel)return true;
    const D2RL::Panels::PanelRegistration entry{.structSize=D2RL::Panels::PanelRegistrationSize,.flags=D2RL::Panels::PanelFlags::None,.localId="LootTextPreview"};
    return EditorPanels->registerPanel(Context,&entry,&EditorTextPreview::panel)==D2RL::Panels::Result::Success;
}
void StopTextPreview() noexcept {
    CaptureLabelExtents.store(false,std::memory_order_relaxed);
    EditorTextPreview::wanted=EditorTextPreview::queued=EditorTextPreview::armed=false;++EditorTextPreview::generation;EditorTextPreview::Close();
}
void ShutdownTextPreview() noexcept {
    CaptureLabelExtents.store(false,std::memory_order_relaxed);
    EditorTextPreview::wanted=EditorTextPreview::queued=EditorTextPreview::armed=false;++EditorTextPreview::generation;EditorTextPreview::Close(false);
    if(EditorTextPreview::panel && EditorPanels)(void)EditorPanels->unregisterPanel(Context,EditorTextPreview::panel);EditorTextPreview::panel=0;
}
void SyncTextPreview(bool wanted) {
    CaptureLabelExtents.store(wanted,std::memory_order_relaxed);
    if(!wanted) {if(EditorTextPreview::wanted || EditorTextPreview::loaded)StopTextPreview();return;}
    if(!EditorTextPreview::panel)return;
    try {EditorTextPreview::wanted=true;EditorTextPreview::session=Session.load();EditorTextPreview::Present(EditorTextPreview::AnimationSelector()?EditorTextPreview::SelectorSample():EditorTextPreview::Evaluate(EditorInputText("Value")));EditorTextPreview::Queue();}
    catch(const std::exception& e){if(!EditorTextPreview::reported){Context->LogError(e.what());EditorTextPreview::reported=true;}StopTextPreview();}
}
