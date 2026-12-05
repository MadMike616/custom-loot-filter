// A separate SDK-owned panel keeps hover refreshes away from the live search
// textbox and the scroll table. No extra native/OS hook is installed.
namespace EditorPreview {
D2RL::Panels::RegistrationHandle panel{};
D2RL::Resources::RegistrationHandle resource{};
bool loaded{},wanted{},queued{},reported{};
std::uintptr_t generation{1};std::uint64_t session{},lastTick{};
std::string current;
std::optional<std::size_t> (*HoveredRow)() noexcept=EditorNative::HoveredRow;
std::string Key(const EditorChoice& choice) {return choice.previewKey.empty()?choice.value:choice.previewKey;}
template<std::size_t N> std::string TintNumbers(const std::array<float,N>& values) {
    std::string result="[";
    for(const auto value:values) {
        std::array<char,48> buffer{};
        const auto parsed=std::to_chars(buffer.data(),buffer.data()+buffer.size(),value,std::chars_format::general,std::numeric_limits<float>::max_digits10);
        if(parsed.ec!=std::errc{})throw std::runtime_error("Cannot format preview color");
        if(result.size()>1)result+=',';result.append(buffer.data(),parsed.ptr);
    }
    return result+"]";
}
std::string TintFields(const std::optional<ItemPicker::ItemTint>& tint) {
    if(!tint)return {};
    const auto& range=tint->range;
    return ",\"useAdvancedColoring\":true,\"recolorRange\":{\"hue\":"+TintNumbers(std::array{range[0],range[1]})
        +",\"saturation\":"+TintNumbers(std::array{range[2],range[3]})+",\"value\":"+TintNumbers(std::array{range[4],range[5]})
        +"},\"hsvTransform\":"+TintNumbers(tint->hsv)+",\"tint\":"+TintNumbers(tint->tint);
}

std::string Layout(const EditorChoice* choice) {
    std::string children="{\"type\":\"ClickCatcherWidget\",\"name\":\"PreviewClickCatcher\",\"fields\":{\"rect\":"+JsonRect({0,0,390,510})+"}}";
    const auto add=[&](std::string text){children+=','+text;};
    add(TextWidget("PreviewTitle",EditorText("CLFItemPreview"),{30,26,330,40},24,true,false,true));
    if(choice) {
        add("{\"type\":\"ClipViewWidget\",\"name\":\"PreviewNameClip\",\"fields\":{\"rect\":"+JsonRect({32,76,326,82})
            +",\"clipMouseInput\":true},\"children\":["+TextWidget("PreviewName",choice->name.empty()?choice->title:choice->name,{0,0,326,82},24,true,true)+"]}");
        RecordIndexSelector selector;
        const auto number=ParseRecordIndexSelector(choice->value,selector)?std::to_string(selector.id):choice->value;
        add(TextWidget("PreviewCode",choice->previewKey.empty()?choice->value:EditorText("Field_index")+": "+number,{32,156,326,34},20,true));
    }
    if(choice && !choice->imageVariants.empty()) {
        std::string images;
        for(std::size_t i=0;i<choice->imageVariants.size();++i) {
            if(i)images+=',';
            images+="{\"type\":\"ImageWidget\",\"name\":"+JsonQuote("PreviewItemImage"+std::to_string(i+1))+",\"fields\":{\"rect\":"
                +JsonRect({8+static_cast<int>(i%3)*110,34+static_cast<int>(i/3)*110,98,98})
                +",\"filename\":"+JsonQuote(choice->imageVariants[i])+",\"frame\":0"
                +TintFields(i<choice->variantTints.size()?choice->variantTints[i]:choice->tint)+"}}";
        }
        add("{\"type\":\"ClipViewWidget\",\"name\":\"PreviewImageClip\",\"fields\":{\"rect\":"+JsonRect({32,198,326,280})
            +",\"clipMouseInput\":true},\"children\":["+images+"]}");
    } else if(choice && !choice->image.empty()) {
        const int width=98*choice->imageWidth,height=98*choice->imageHeight;
        const auto scale=std::min({1.0,294.0/width,280.0/height});
        const auto x=static_cast<int>((390-width*scale)/2),y=static_cast<int>(198+(280-height*scale)/2);
        add("{\"type\":\"ClipViewWidget\",\"name\":\"PreviewImageClip\",\"fields\":{\"rect\":"+JsonRect({32,198,326,280})
            +",\"clipMouseInput\":true},\"children\":[{\"type\":\"ImageWidget\",\"name\":\"PreviewItemImage\",\"fields\":{\"rect\":{\"x\":"
            +std::to_string(x-32)+",\"y\":"+std::to_string(y-198)+",\"width\":"+std::to_string(width)+",\"height\":"+std::to_string(height)
            +",\"scale\":"+std::to_string(scale)+"},\"filename\":"+JsonQuote(choice->image)+TintFields(choice->tint)+"}}]}");
    } else add(TextWidget("PreviewHint",EditorText(choice?"CLFImageUnavailable":"CLFHoverItem"),{40,214,310,232},24,true,true));
    return "{\"type\":\"Panel\",\"name\":\"custom-loot-filter/LootFilterPreview\",\"fields\":{\"anchor\":{\"x\":0.5,\"y\":0.44},\"priority\":8499},\"children\":[{\"type\":\"ImageWidget\",\"name\":\"PreviewFrame\",\"fields\":{\"rect\":"
        +JsonRect({-EditorGeometry::SearchPanelWidth/2-390,-820,390,510})+",\"filename\":\"d2rloader\\\\custom-loot-filter\\\\editor-preview-panel\"},\"children\":["+children+"]}]}";
}
void Close(bool unloadLayout=true) noexcept {
    if(panel && EditorPanels) {
        if(unloadLayout)(void)EditorPanels->closePanel(Context,panel);
        if(unloadLayout && loaded && EditorWidgets) {
            const D2RL::Widgets::UiAction unload{.structSize=D2RL::Widgets::UiActionSize,
                .target="PanelManager",.command="UnloadPanel",.text="custom-loot-filter/LootFilterPreview"};
            (void)EditorWidgets->dispatchUiAction(Context,&unload);
        }
        loaded=false;
    }
    if(resource && EditorResources)(void)EditorResources->unregisterResource(Context,resource);
    resource=0;current.clear();
}
void Present(const EditorChoice* choice) {
    Close();const auto json=Layout(choice);
    const D2RL::Resources::ResourceRegistration registration{.structSize=D2RL::Resources::ResourceRegistrationSize,
        .path="data/global/ui/layouts/custom-loot-filter/LootFilterPreviewhd.json",.bytes=json.data(),.byteCount=json.size()};
    if(EditorResources->registerResource(Context,&registration,&resource)!=D2RL::Resources::Result::Success)
        throw std::runtime_error("Cannot register item preview layout");
    if(!panel || EditorPanels->openPanel(Context,panel)!=D2RL::Panels::Result::Success)
        throw std::runtime_error("Cannot open item preview panel");
    loaded=true;current=choice?Key(*choice):std::string{};
}
void Queue();
void __cdecl Tick(const D2RL::PluginContext*,void* data) noexcept {
    if(reinterpret_cast<std::uintptr_t>(data)!=generation)return;
    queued=false;
    if(!wanted || !Active.load() || !Session.load() || Session.load()!=session || !OfflineGame() || !EditorShown) {StopItemPreview();return;}
    D2RL::Panels::PanelInfo info{.structSize=D2RL::Panels::PanelInfoSize};
    if(EditorPanels->getPanelInfo(Context,EditorPanel,&info)!=D2RL::Panels::Result::Success
        || info.presentationState!=D2RL::Panels::PresentationState::Open) {StopItemPreview();return;}
    try {
        const auto now=GetTickCount64();
        if(now-lastTick>=30) {
            lastTick=now;
            if(const auto row=HoveredRow();row && *row<EditorRows.size()) {
                const auto& command=EditorRows[*row].command;std::int32_t index{};
                if(command.starts_with("V:") && ParseNumber(std::string_view(command).substr(2),index)
                    && index>=0 && static_cast<std::size_t>(index)<EditorChoices.size()) {
                    const auto& choice=EditorChoices[index];if(Key(choice)!=current)Present(&choice);
                }
            }
        }
        Queue();
    }catch(const std::exception& error) {
        if(!reported) {Context->LogError(error.what());reported=true;}
        StopItemPreview();
    }
}
void Queue() {
    if(queued)return;
    queued=true;
    if(!Threads || !Threads->runOnUiThread || Threads->runOnUiThread(Context,Tick,reinterpret_cast<void*>(generation))!=D2RL::Threads::Result::Success) {
        queued=false;throw std::runtime_error("Cannot queue item preview update");
    }
}
}
bool RegisterItemPreview() noexcept {
    if(EditorPreview::panel)return true;
    try {
        const auto json=EditorPreview::Layout(nullptr);
        const D2RL::Resources::ResourceRegistration resource{.structSize=D2RL::Resources::ResourceRegistrationSize,
            .path="data/global/ui/layouts/custom-loot-filter/LootFilterPreviewhd.json",.bytes=json.data(),.byteCount=json.size()};
        if(EditorResources->registerResource(Context,&resource,&EditorPreview::resource)!=D2RL::Resources::Result::Success)return false;
        // Panel registrations are accepted only during D2RLoaderLoadPlugin.
        // Runtime hover changes replace the resource and reopen this handle.
        const D2RL::Panels::PanelRegistration entry{.structSize=D2RL::Panels::PanelRegistrationSize,
            .flags=D2RL::Panels::PanelFlags::None,.localId="LootFilterPreview"};
        const auto result=EditorPanels->registerPanel(Context,&entry,&EditorPreview::panel);
        if(result!=D2RL::Panels::Result::Success) {
            D2RL::LogErrorF(Context,"Custom Loot Filter could not register its item preview (result=%u).",static_cast<unsigned>(result));
            return false;
        }
        return true;
    }catch(...) {return false;}
}
void StopItemPreview() noexcept {
    EditorPreview::wanted=false;EditorPreview::queued=false;++EditorPreview::generation;EditorPreview::Close();
}
void ShutdownItemPreview() noexcept {
    EditorPreview::wanted=false;EditorPreview::queued=false;++EditorPreview::generation;
    // Shutdown need not run on the UI thread. The SDK unregister operation
    // owns its native close; do not dispatch native layout actions here.
    EditorPreview::Close(false);
    if(EditorPreview::panel && EditorPanels)(void)EditorPanels->unregisterPanel(Context,EditorPreview::panel);
    EditorPreview::panel=0;
}
void SyncItemPreview(bool wanted) {
    if(!wanted) {if(EditorPreview::wanted || EditorPreview::loaded || EditorPreview::resource)StopItemPreview();return;}
    if(!EditorPreview::panel)return;
    try {
        EditorPreview::wanted=true;EditorPreview::session=Session.load();
        // A new search/filter replaces the row map. Clear the old image rather
        // than allowing stale native widget pointers to select a different row.
        EditorPreview::Present(nullptr);EditorPreview::Queue();
    }catch(const std::exception& error) {
        if(!EditorPreview::reported) {Context->LogError(error.what());EditorPreview::reported=true;}
        StopItemPreview();
    }
}
