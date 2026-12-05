// Native widgets, owned resources, and SDK UI-thread calls only. Rebuilding the
// layout also works on loaders that expose only the original WidgetService.
bool EditorHasInputSetter{};
bool EditorRevealSettings{};
unsigned EditorRevealChoice{};
std::array<std::string,3> EditorRevealTitles;
bool EditorPanelLoaded{},EditorShown{};
const D2RL::ResourceService* EditorResources{};
D2RL::Resources::RegistrationHandle EditorLayoutResource{};
std::unordered_map<std::string,std::string> EditorTexts,EditorInputs;
std::unordered_map<std::string,std::string> EditorFieldErrors;
std::unordered_map<std::string,bool> EditorVisibility;
std::unordered_map<std::string,D2RL::Widgets::Rect> EditorRects;
constexpr std::array<const char*,10> EditorInputNames{"Name","Code","Value","Params","Count","Search","Description","Gold","Max","Volume"};
struct EditorRow {std::string command,title,value,tooltip;bool heading{};std::optional<bool> boolean;bool choice{};bool spacer{};int columns{2};bool tierHeader{};std::optional<std::size_t> ruleIndex;bool canMoveUp{},canMoveDown{},ruleEnabled{true};std::string groupCommand;bool bonus{},bonusLinked{},bonusGrouped{},bonusTop{},bonusBottom{};std::string comment;bool ruleCollapsed{};std::string bonusUp,bonusDown;};
std::vector<EditorRow> EditorRows;
bool EditorRulesVisible{},EditorTestVisible{},EditorTestButtonVisible{},EditorRuleSummaryVisible{};
bool EditorKindsVisible{},EditorProfilesVisible{},EditorLargeValue{};
bool EditorDeleteConfirm{};
bool EditorSoundForm{},EditorAudioSettings{},EditorAudioShortcut{};
std::vector<DropSounds::Choice> EditorSoundChoices;
bool EditorBooleanForm{},EditorAreasForm{},EditorAreaTowns{},EditorAppearanceForm{};
struct EditorChoice {
    std::string value,title;bool checked{};std::string search;
    CustomLootFilter::ItemPicker::Group group{CustomLootFilter::ItemPicker::Group::Other};
    std::string sortFamily,image,name;int tier{},potionColumn{-1},potionRank{},imageWidth{1},imageHeight{1};
    int logicalRank{INT32_MAX};std::vector<std::string> imageVariants;std::string previewKey;
    std::optional<CustomLootFilter::ItemPicker::ItemTint> tint;
    std::vector<std::optional<CustomLootFilter::ItemPicker::ItemTint>> variantTints;
    std::string tierFamily;
    std::string catalogGroup;int catalogRank{};
};
std::vector<EditorChoice> EditorChoices;
std::vector<std::string> EditorRetainedCodes;
bool EditorChoiceForm{},EditorChoiceScroll{};
bool EditorSearchPicker{},EditorSelectedOnly{},EditorItemPicker{};
bool EditorTwoColumns{},EditorCombinedAction{},EditorGoldControls{};
bool EditorHelpAvailable{},EditorHelpOpen{};
bool EditorActionColorsVisible{},EditorNamedParameters{};
bool EditorBonusRange{},EditorParameterMatch{};
bool EditorCommentForm{},EditorInlineBonus{},InlineBonusNeedsClass{},EditorSeparateBonus{},EditorPresenceSkill{};
int EditorLeftButtonPointSize=20;
std::vector<EditorChoice> EditorInlineChoices;
std::vector<std::size_t> EditorInlineVisible;
std::size_t EditorInlinePage{},EditorInlinePages{1};
std::vector<std::pair<std::string,std::string>> EditorExamples;
std::string EditorActionColor;
bool EditorSelectedOnlyAutomatic{};
constexpr std::size_t EditorIndexPageSize=160;
std::size_t EditorChoicePage{},EditorChoicePageCount{1};
bool EditorPagedChoices{};
std::string EditorAppliedSearch;
std::size_t EditorRowAdvance(std::size_t i) noexcept {
    if(!EditorTwoColumns || !EditorRows[i].choice)return 1;
    std::size_t count=1;
    while(count<static_cast<std::size_t>(EditorRows[i].columns) && i+count<EditorRows.size()
        && EditorRows[i+count].choice && EditorRows[i+count].columns==EditorRows[i].columns)++count;
    return count;
}
int EditorPhysicalRows() noexcept {
    int count{};for(std::size_t i=0;i<EditorRows.size();i+=EditorRowAdvance(i))++count;return count;
}
auto EditorViewport() noexcept {return EditorSoundForm?D2RL::Widgets::Rect{600,280,812,316}:EditorRuleSummaryVisible?EditorGeometry::SummaryViewport:EditorSearchPicker?EditorGeometry::ItemViewport:EditorRulesVisible?D2RL::Widgets::Rect{80,296,1320,1128}:EditorGeometry::RuleViewport;}
int EditorContentHeight() noexcept {return EditorRuleSummaryVisible?static_cast<int>(EditorRows.size())*EditorGeometry::SummaryRowHeight:EditorPhysicalRows()*EditorGeometry::RuleHeight;}
bool EditorNeedsScroll() noexcept {return EditorContentHeight()>EditorViewport().height;}
auto EditorController() noexcept {return EditorSoundForm?D2RL::Widgets::Rect{1422,312,52,252}:EditorRuleSummaryVisible?EditorGeometry::SummaryController:EditorSearchPicker?EditorGeometry::ItemController:EditorRulesVisible?D2RL::Widgets::Rect{1420,328,52,1064}:EditorGeometry::RuleController;}
std::array<std::string,2> EditorBooleanTitles{"False","True"};
int EditorRuleScroll{},EditorKindScroll{},EditorProfileScroll{},EditorValueScroll{},EditorSummaryScroll{};
bool TallEditorPanel() noexcept {return !EditorSoundForm && (EditorRulesVisible || EditorTestVisible || EditorKindsVisible || EditorProfilesVisible || EditorChoiceScroll);}
bool EditorValidationPanel() noexcept {return !TallEditorPanel() && !EditorFieldErrors.empty();}
bool EditorExpandedPanel() noexcept {return EditorValidationPanel() || EditorCombinedAction;}
D2RL::Widgets::Rect EditorBaseInput(std::string_view name) {
    auto rect=EditorGeometry::Input(name);
    if(name=="Volume")return {600,196,880,48};
    if(EditorSoundForm && name=="Search")return {600,196,448,48};
    if(EditorRulesVisible && name=="Search")return {80,196,520,48};
    if(EditorBonusRange && name=="Value")rect.width=400;
    if(EditorLargeValue && name=="Value")rect={80,280,1300,300};
    if(EditorCombinedAction && name=="Value")rect={600,196,880,80};
    if(EditorCommentForm && name=="Value")rect={600,196,880,160};
    if(EditorNamedParameters && name=="Params")rect=EditorInlineBonus?D2RL::Widgets::Rect{600,420,880,166}:EditorPresenceSkill?D2RL::Widgets::Rect{600,288,880,108}:D2RL::Widgets::Rect{600,376,880,108};
    if(EditorInlineBonus && name=="Search")rect={600,372,880,44};
    if(EditorParameterMatch && name=="Count")rect={600,524,880,60};
    return rect;
}
int EditorErrorShift(int y) {
    if(!EditorValidationPanel())return 0;
    std::unordered_set<int> rows;
    for(const auto& [field,message]:EditorFieldErrors)if(EditorVisibility[field] || (field=="Params" && EditorNamedParameters) || (field=="Count" && EditorParameterMatch)) {
        const auto row=EditorBaseInput(field).y;if(row<y)rows.insert(row);
    }
    return static_cast<int>(rows.size())*32;
}
int EditorTestScroll{};
int& EditorScrollOffset() noexcept {return EditorRuleSummaryVisible?EditorSummaryScroll:EditorTestVisible?EditorTestScroll:EditorRulesVisible?EditorRuleScroll:EditorKindsVisible?EditorKindScroll:EditorChoiceScroll?EditorValueScroll:EditorProfileScroll;}
bool (*EditorNativePopulate)(const char*,const std::string&) noexcept=EditorNative::Populate;
std::optional<float> (*EditorNativeScroll)() noexcept=EditorNative::Scroll;
void (*EditorNativeRestore)(float,int,int) noexcept=EditorNative::RestoreScroll;

std::string JsonQuote(std::string_view text) {
    std::string result="\"";
    constexpr char hex[]="0123456789abcdef";
    for(unsigned char c:text) {
        if(c=='"')result+="\\\"";
        else if(c=='\\')result+="\\\\";
        else if(c<32) {result+="\\u00";result+=hex[c>>4];result+=hex[c&15];}
        else result+=static_cast<char>(c);
    }
    return result+'"';
}
std::string JsonRect(const D2RL::Widgets::Rect& rect) {
    return "{\"x\":"+std::to_string(rect.x)+",\"y\":"+std::to_string(rect.y)
        +",\"width\":"+std::to_string(rect.width)+",\"height\":"+std::to_string(rect.height)+"}";
}
std::string TextWidget(const std::string& name,const std::string& value,D2RL::Widgets::Rect rect,
    int pointSize=20,bool centered=false,bool wrap=false,bool gold=false,bool nativeFit=false,bool top=false,bool muted=false,bool red=false) {
    const auto color=red?std::string("{\"r\":255,\"g\":77,\"b\":77,\"a\":255}"):muted?
        (gold?std::string("{\"r\":199,\"g\":179,\"b\":119,\"a\":170}"):std::string("{\"r\":255,\"g\":255,\"b\":255,\"a\":170}")):
        JsonQuote(gold?"$FontColorGold":"$FontColorWhite");
    return "{\"type\":\"TextBoxWidget\",\"name\":"+JsonQuote(name)+",\"fields\":{\"rect\":"+JsonRect(rect)
        +(nativeFit?",\"truncateWithEllipsis\":true":"")
        +",\"text\":"+JsonQuote(value)+",\"style\":{\"fontColor\":"+color
        +",\"pointSize\":"+std::to_string(pointSize)+",\"dropShadow\":\"$DefaultDropShadow\","
        "\"alignment\":{\"h\":"+JsonQuote(centered?"center":"left")+",\"v\":"+JsonQuote(top?"top":"center")+"},"
        "\"options\":{\"lineWrap\":"+(wrap?"true":"false")+",\"newlineHandling\":\"standard\"}}}}";
}
std::string ExampleColor(char color) {
    switch(color) {
    case 'D':return "{\"r\":199,\"g\":179,\"b\":119,\"a\":255}";
    case '1':return "{\"r\":255,\"g\":77,\"b\":77,\"a\":255}";
    case '2':return "{\"r\":0,\"g\":255,\"b\":0,\"a\":255}";
    case '3':return JsonQuote("$FontColorBlue");
    case '5':return "{\"r\":105,\"g\":105,\"b\":105,\"a\":255}";
    case '@':return "{\"r\":255,\"g\":168,\"b\":0,\"a\":255}";
    case '9':return "{\"r\":255,\"g\":255,\"b\":100,\"a\":255}";
    case ';':return "{\"r\":174,\"g\":0,\"b\":255,\"a\":255}";
    case 'O':return "{\"r\":255,\"g\":128,\"b\":200,\"a\":255}";
    default:return JsonQuote("$FontColorWhite");
    }
}
std::string PreviewMarkerJson(std::size_t index,bool shadow=false) {
    const auto color=PreviewGlyphMarker(index,shadow);
    return "{\"r\":"+std::to_string(static_cast<int>(std::lround(color[0]*255)))+",\"g\":246,\"b\":"+std::to_string(index+17)+",\"a\":255}";
}
std::string ExampleWidgets(const std::string& name,std::string_view formatted,D2RL::Widgets::Rect rect,int pointSize=26,bool muted=false,bool nativeFit=false,float opacity=1.0f,const std::array<float,4>* tint=nullptr,bool glyphs=false,LabelAnimation animation=LabelAnimation::None,std::uint64_t time=0,bool paintMarkers=false) {
    // TextBoxWidget does not decode chat color escapes. Native StackWidget
    // and fitToText lay out ordinary text runs using the game's font metrics.
    std::string children,run;char color='0';std::size_t index{};const auto count=LabelGlyphCount(formatted);
    const auto flush=[&] {
        if(run.empty())return;
        if(!children.empty())children+=',';
        auto ink=ExampleColor(color);
        const auto sweep=AnimatedRgba({1,1,1,1},animation,time,count>1?static_cast<float>(index)/(count-1):0.5f);
        const auto* usedTint=animation==LabelAnimation::RainbowSweep?&sweep:tint;
        if(usedTint)ink="{\"r\":"+std::to_string(static_cast<int>((*usedTint)[0]*255))+",\"g\":"+std::to_string(static_cast<int>((*usedTint)[1]*255))+",\"b\":"+std::to_string(static_cast<int>((*usedTint)[2]*255))+",\"a\":255}";
        if(opacity<1) {
            if(ink==JsonQuote("$FontColorBlue"))ink="{\"r\":105,\"g\":105,\"b\":255,\"a\":255}";
            if(ink==JsonQuote("$FontColorWhite"))ink="{\"r\":255,\"g\":255,\"b\":255,\"a\":255}";
            if(const auto at=ink.rfind("255}");at!=ink.npos)ink.replace(at,4,std::to_string(static_cast<int>(std::clamp(opacity,0.0f,1.0f)*255))+"}");
        }
        if(muted) {
            if(ink==JsonQuote("$FontColorBlue"))ink="{\"r\":105,\"g\":105,\"b\":255,\"a\":170}";
            else if(ink==JsonQuote("$FontColorWhite"))ink="{\"r\":255,\"g\":255,\"b\":255,\"a\":170}";
            else if(const auto at=ink.rfind("255}");at!=ink.npos)ink.replace(at,4,"170}");
        }
        const auto shadow=paintMarkers && index<128?PreviewMarkerJson(index,true):opacity<=0?std::string("{\"r\":0,\"g\":0,\"b\":0,\"a\":0}"):JsonQuote("$DefaultDropShadow");
        if(paintMarkers && index<128)ink=PreviewMarkerJson(index);
        children+="{\"type\":\"TextBoxWidget\",\"name\":"+JsonQuote(name+"Span"+std::to_string(index++))
            +",\"fields\":{\"rect\":"+(nativeFit?JsonRect(rect):"{\"x\":0,\"y\":0,\"height\":"+std::to_string(rect.height)+"}")
            +(nativeFit?",\"truncateWithEllipsis\":true":",\"fitToText\":true")+",\"text\":"+JsonQuote(run)
            +",\"style\":{\"fontFace\":\"Exocet\",\"fontColor\":"+ink+",\"pointSize\":"+std::to_string(pointSize)+",\"dropShadow\":"+shadow+","
            "\"alignment\":{\"h\":\"left\",\"v\":\"top\"},\"options\":{\"lineWrap\":false,\"newlineHandling\":\"standard\"}}}}";
        run.clear();
    };
    for(std::size_t i=0;i<formatted.size();) {
        if(formatted.substr(i).starts_with("\xEE\x81\xBE") && i+3<formatted.size()) {
            const auto next=formatted[i+3];if(next!=color) {flush();color=next;}i+=4;
        } else {
            run+=formatted[i++];
            // Live labels keep the same glyph spans for every color mode.
            // Continue through a complete UTF-8 code point before flushing.
            if(glyphs && (i==formatted.size() || (static_cast<unsigned char>(formatted[i])&0xc0)!=0x80))flush();
        }
    }
    flush();
    if(nativeFit)return children;
    return "{\"type\":\"StackWidget\",\"name\":"+JsonQuote(name)+",\"fields\":{\"rect\":"+JsonRect(rect)
        +",\"direction\":\"LeftRight\",\"padding\":0},\"children\":["+children+"]}";
}
std::string CommentFormat(const std::string& source) {
    std::string format;if(ConfigReader::ExpandText(source,format,false))return source;
    std::string result;
    for(const char c:format) {
        if(c==RestoreLabelColor) {result+="\xEE\x81\xBE";result+=DefaultTextColor;}
        else result+=c=='\n' || c=='\r' || c=='\t'?' ':c;
    }
    return result;
}
std::string CommentText(const std::string& source) {
    const auto formatted=CommentFormat(source);std::string result;
    for(std::size_t i=0;i<formatted.size();) {
        if(std::string_view(formatted).substr(i).starts_with("\xEE\x81\xBE") && i+3<formatted.size())i+=4;
        else result+=formatted[i++];
    }
    return result;
}
std::string CommentWidgets(const std::string& name,const std::string& source,D2RL::Widgets::Rect rect,bool muted,int pointSize=24,int fittingSize=15) {
    const auto formatted=CommentFormat(source);std::string plain;char color='0';std::optional<char> firstColor;bool singleColor=true;
    for(std::size_t i=0;i<formatted.size();) {
        if(std::string_view(formatted).substr(i).starts_with("\xEE\x81\xBE") && i+3<formatted.size()) {color=formatted[i+3];i+=4;}
        else {if(!firstColor)firstColor=color;else if(*firstColor!=color)singleColor=false;plain+=formatted[i++];}
    }
    rect.y+=(rect.height-32)/2;rect.height=32;
    // Let the game measure a plain or single-color comment across the full
    // value column. Its native ellipsis uses the real Exocet glyph widths.
    if(singleColor)return ExampleWidgets(name,std::string("\xEE\x81\xBE")+firstColor.value_or('0')+plain,rect,pointSize,muted,true);
    const auto fitted=EditorGeometry::FitLine(plain,rect.width,fittingSize);
    const bool shortened=fitted!=plain;const auto limit=shortened?fitted.size()-3:plain.size();
    std::string clipped;std::size_t count{};
    for(std::size_t i=0;i<formatted.size() && count<limit;) {
        if(std::string_view(formatted).substr(i).starts_with("\xEE\x81\xBE") && i+3<formatted.size()) {clipped+=formatted.substr(i,4);i+=4;}
        else {clipped+=formatted[i++];++count;}
    }
    if(shortened)clipped+="...";
    // Mixed-color runs retain a bounded estimate, calibrated for comment text,
    // without nesting a ClipView that could break the table's scroll scissor.
    return ExampleWidgets(name,clipped,rect,pointSize,muted);
}
std::string EditorClickButton(const std::string& name,const std::string& command,D2RL::Widgets::Rect rect,
    const std::string& sprite,const std::string& tooltip,const std::string& children) {
    return "{\"type\":\"ButtonWidget\",\"name\":"+JsonQuote(name)+",\"fields\":{\"rect\":"+JsonRect(rect)
        +",\"filename\":"+JsonQuote("d2rloader\\custom-loot-filter\\"+sprite)
        +",\"normalFrame\":0,\"pressedFrame\":1,\"disabledFrame\":2,\"hoveredFrame\":3,"
        +(tooltip.empty()?std::string{}:"\"tooltipString\":"+JsonQuote(tooltip)+",\"tooltipStyle\":\"$StyHlpTt\",")
        +"\"onClickMessage\":"+JsonQuote("PanelManager:ClosePanel:custom-loot-filter-editor/"+command)
        +"},\"children\":["+children+"]}";
}
std::string CheckboxChoice(const std::string& name,const std::string& command,int x,int y,bool checked,const std::string& title,int width,bool item=false,bool fitted=false,bool muted=false) {
    // A separate inert focusable label reports native hover without expanding
    // the checkbox's clickable square or changing the selected value.
    // Nested ClipViews replace the native scissor and can disable the outer
    // scroll viewport. Let TextBox measure its font and fit within its width.
    const auto label=TextWidget(name+"Text",item||fitted?title:EditorGeometry::FitLine(title,width-56,24),{0,0,width-56,54},24,false,false,false,item||fitted,false,muted);
    return EditorClickButton(name,command,{x+8,y+7,40,40},(std::string(checked?"editor-checkbox-on":"editor-checkbox-off")+(muted?"-muted":"")),item?"":title,"")+','
        +"{\"type\":\"FocusableWidget\",\"name\":"+JsonQuote(name+"Hover")+",\"fields\":{\"rect\":"+JsonRect({x+56,y,width-56,54})
        +(item?std::string{}:",\"tooltipString\":"+JsonQuote(title)+",\"tooltipStyle\":\"$StyHlpTt\"")+"},\"children\":["+label+"]}";
}
std::string BooleanChoices(const std::string& name,const std::string& command,int x,int y,bool value,bool muted=false) {
    std::string result;
    for(const bool choice:{true,false}) {
        if(!result.empty())result+=',';
        const auto title=EditorBooleanTitles[choice?1:0];
        result+=CheckboxChoice(name+(choice?"True":"False"),command+(choice?"1":"0"),x+(choice?0:372),y,value==choice,title,352,false,false,muted);
    }
    return result;
}
std::string RuleScrollWidgets() {
    std::string rows;
    const int tableWidth=EditorSoundForm?812:EditorSearchPicker?EditorGeometry::PickerTableWidth:1300;
    for(std::size_t i=0;i<EditorRows.size();i+=EditorRowAdvance(i)) {
        const auto& row=EditorRows[i];const auto name="RuleRow"+std::to_string(i);
        const bool muted=EditorRulesVisible && !row.ruleEnabled && !row.ruleIndex;
        const auto titleWidth=row.ruleIndex?690:(row.heading && row.command.empty()) || row.command.starts_with("A:") || row.command.starts_with("G:") || row.command.starts_with("K:")?tableWidth-40:EditorTestVisible?602:row.bonus?404:452;
        const auto title=TextWidget(name+"Key",row.ruleIndex || row.bonus || row.command.starts_with("K:")?row.title:EditorGeometry::FitLine(row.title,titleWidth,EditorGeometry::RuleFontSize),
            {20,0,titleWidth,EditorGeometry::RuleContentHeight},EditorGeometry::RuleFontSize,false,false,row.heading,row.bonus || row.command.starts_with("K:"),false,muted,row.ruleIndex && !row.ruleEnabled);
        const int valueX=EditorTestVisible?652:502,valueWidth=EditorTestVisible?628:row.bonus?666:778;
        const auto value=row.comment.empty()?TextWidget(name+"Value",EditorGeometry::FitLine(row.value,valueWidth,EditorGeometry::RuleFontSize),
            {valueX,0,valueWidth,EditorGeometry::RuleContentHeight},EditorGeometry::RuleFontSize,false,false,row.heading,false,false,muted)
            :CommentWidgets(name+"Comment",row.comment,{valueX,0,valueWidth,EditorGeometry::RuleContentHeight},muted);
        if(!rows.empty())rows+=',';
        const auto choices=[&] {
            std::string result;
            const int width=EditorSoundForm?406:EditorSearchPicker?(row.columns==3?EditorGeometry::TierColumnWidth:EditorGeometry::PickerColumnWidth):EditorTwoColumns?650:1300;
            for(std::size_t column=0;column<EditorRowAdvance(i);++column) {
                if(column)result+=',';
                const auto& cell=EditorRows[i+column];const auto cellName="RuleRow"+std::to_string(i+column);
                result+="{\"type\":\"Widget\",\"name\":"+JsonQuote(cellName)+",\"fields\":{\"rect\":"+JsonRect({static_cast<int>(column)*width,4,width,54})+"},\"children\":["
                    +(cell.command.empty()?std::string{}:CheckboxChoice(cellName+"Check",cell.command,0,0,cell.boolean.value_or(false),cell.title,width-20,EditorItemPicker,EditorTwoColumns))+"]}";
            }
            // A TableRow has one column. Keep every choice inside that cell
            // so native table layout cannot reposition the other items.
            return "{\"type\":\"Widget\",\"name\":"+JsonQuote("ChoicePair"+std::to_string(i))
                +",\"fields\":{\"rect\":"+JsonRect({0,0,tableWidth,EditorGeometry::RuleHeight})+"},\"children\":["+result+"]}";
        };
        const auto ruleHeading=[&] {
            const auto arrow=[&](bool up,bool enabled) {
                const auto arrowName=name+(up?"MoveUp":"MoveDown");
                const auto sprite=std::string("editor-rule-")+(up?"up":"down");
                const D2RL::Widgets::Rect rect{0,up?0:30,26,24};
                if(enabled)return EditorClickButton(arrowName,std::string(up?"U:":"D:")+std::to_string(*row.ruleIndex),rect,sprite,
                    EditorTexts[up?"MoveUp":"MoveDown"],"");
                return "{\"type\":\"ImageWidget\",\"name\":"+JsonQuote(arrowName+"Disabled")+",\"fields\":{\"rect\":"+JsonRect(rect)
                    +",\"filename\":"+JsonQuote("d2rloader\\custom-loot-filter\\"+sprite)+",\"frame\":2}}";
            };
            return "{\"type\":\"Widget\",\"name\":"+JsonQuote(name)+",\"fields\":{\"rect\":"+JsonRect({0,4,1300,54})+"},\"children\":["
                +arrow(true,row.canMoveUp)+','+arrow(false,row.canMoveDown)+','
                +EditorClickButton(name+"Options",row.command,{40,0,1154,54},"editor-rule-heading-fold",row.tooltip,title+','
                    +TextWidget(name+"Value",EditorGeometry::FitLine(row.value,404,EditorGeometry::RuleFontSize),{730,0,404,54},EditorGeometry::RuleFontSize,false,false,true))+','
                +EditorClickButton(name+"Fold","C:"+std::to_string(*row.ruleIndex),{1204,7,40,40},"editor-fold-button",EditorTexts[row.ruleCollapsed?"ExpandRule":"CollapseRule"],
                    TextWidget(name+"FoldText",row.ruleCollapsed?"+":"-",{0,0,40,40},24,true,false,true))+','
                +EditorClickButton(name+"Enabled","E:"+std::to_string(*row.ruleIndex),{1254,7,40,40},row.ruleEnabled?"editor-checkbox-on":"editor-checkbox-off",EditorTexts["RuleEnabledHint"],"")+"]}";
        };
        const auto bonusRow=[&] {
            std::string result;
            const auto arrow=[&](bool up) {
                const auto arrowName=name+(up?"BonusUp":"BonusDown");const auto& command=up?row.bonusUp:row.bonusDown;
                const auto sprite=muted?std::string("editor-bonus-")+(up?"up-muted":"down-muted"):std::string("editor-rule-")+(up?"up":"down");
                const D2RL::Widgets::Rect rect{0,up?0:30,26,24};
                if(!command.empty())return EditorClickButton(arrowName,command,rect,sprite,EditorTexts[up?"MoveBonusUp":"MoveBonusDown"],"");
                return "{\"type\":\"ImageWidget\",\"name\":"+JsonQuote(arrowName+"Disabled")+",\"fields\":{\"rect\":"+JsonRect(rect)
                    +",\"filename\":"+JsonQuote("d2rloader\\custom-loot-filter\\"+sprite)+",\"frame\":2}}";
            };
            const auto rail=[&](const std::string& suffix,D2RL::Widgets::Rect rect) {
                return "{\"type\":\"RectangleWidget\",\"name\":"+JsonQuote(name+suffix)+",\"fields\":{\"rect\":"+JsonRect(rect)
                    +",\"color\":[0.65,0.55,0.35,"+(muted?std::string("0.67"):std::string("1.0"))+"]}}";
            };
            if(row.bonusGrouped) {
                result+=rail("Rail",{102,0,2,62})+',';
                if(row.bonusTop)result+=rail("GroupTop",{102,0,1198,2})+',';
                if(row.bonusBottom)result+=rail("GroupBottom",{102,60,1198,2})+',';
            }
            result+=arrow(true)+','+arrow(false)+',';
            if(!row.groupCommand.empty())result+=EditorClickButton(name+"Group",row.groupCommand,{36,4,60,54},muted?"editor-bonus-link-move-muted":"editor-bonus-link-move",
                EditorTexts[row.bonusLinked?"GroupSplit":"GroupJoin"],TextWidget(name+"GroupText",EditorTexts[row.bonusLinked?"GroupOr":"GroupAnd"],{4,0,52,54},18,true,false,row.bonusLinked,false,false,muted))+',';
            result+=EditorClickButton(name,row.command,{112,4,1188,54},muted?"editor-bonus-row-muted":"editor-bonus-row",row.tooltip,title+','+value);
            if(row.bonusGrouped)result+=','+rail("RightRail",{1298,0,2,62});
            return "{\"type\":\"Widget\",\"name\":"+JsonQuote(name+"Bonus")+",\"fields\":{\"rect\":"+JsonRect({0,0,1300,62})+"},\"children\":["+result+"]}";
        };
        const auto tierHeader=[&] {
            std::string result;
            for(int column=0;column<3;++column) {
                if(column)result+=',';
                const auto& caption=column==0?row.title:column==1?row.value:row.tooltip;
                result+=TextWidget(name+"Tier"+std::to_string(column),EditorGeometry::FitLine(caption,EditorGeometry::TierColumnWidth-76,24),
                    {column*EditorGeometry::TierColumnWidth+56,4,EditorGeometry::TierColumnWidth-76,54},24,false,false,true);
            }
            return "{\"type\":\"Widget\",\"name\":"+JsonQuote(name)+",\"fields\":{\"rect\":"+JsonRect({0,0,tableWidth,EditorGeometry::RuleHeight})+"},\"children\":["+result+"]}";
        };
        const auto content=row.ruleIndex?ruleHeading():row.bonus?bonusRow():row.tierHeader?tierHeader():row.spacer?"{\"type\":\"Widget\",\"name\":"+JsonQuote(name)+",\"fields\":{\"rect\":"+JsonRect({0,0,tableWidth,EditorGeometry::RuleHeight})+"}}":row.choice?choices()
            : row.boolean.has_value()
            ? "{\"type\":\"Widget\",\"name\":"+JsonQuote(name)+",\"fields\":{\"rect\":"+JsonRect({0,4,1300,EditorGeometry::RuleContentHeight})+"},\"children\":["
                +"{\"type\":\"ImageWidget\",\"name\":"+JsonQuote(name+"Background")+",\"fields\":{\"rect\":"+JsonRect({0,0,1300,54})
                +",\"filename\":"+JsonQuote(std::string("d2rloader\\custom-loot-filter\\editor-rule-row")+(muted?"-muted":""))+"}},"
                +EditorClickButton(name+"Edit",row.command,{0,0,490,54},muted?"editor-boolean-key-muted":"editor-boolean-key",row.tooltip,title)+','
                +BooleanChoices(name+"Choice","T:"+row.command.substr(2)+":",502,0,*row.boolean,muted)+"]}"
            : row.command.empty() && row.title.empty()
            ? "{\"type\":\"RectangleWidget\",\"name\":"+JsonQuote(name)+",\"fields\":{\"rect\":{\"x\":0,\"y\":30,\"width\":1300,\"height\":2},\"color\":[0.55,0.44,0.25,1.0]}}"
            : row.command.empty()
            ? "{\"type\":\"Widget\",\"name\":"+JsonQuote(name)+",\"fields\":{\"rect\":"+JsonRect({0,4,tableWidth,EditorGeometry::RuleContentHeight})+"},\"children\":["+title+','+value+"]}"
            : EditorClickButton(name,row.command,{0,4,1300,EditorGeometry::RuleContentHeight},muted?"editor-rule-row-muted":"editor-rule-row",row.tooltip,title+','+value);
        rows+="{\"type\":\"TableRowWidget\",\"name\":"+JsonQuote(name+"Container")+",\"children\":["+content+"]}";
    }
    const auto viewport=EditorViewport();
    const auto view="{\"type\":\"ClipViewWidget\",\"name\":\"RuleViewport\",\"fields\":{\"rect\":"+JsonRect(viewport)
        +",\"clipMouseInput\":true},\"children\":[{\"type\":\"ScrollViewWidget\",\"name\":\"RuleScrollView\","
        "\"fields\":{\"fitToParent\":true"+(EditorNeedsScroll()?std::string(",\"scrollControllerName\":\"RuleScrollController\""):std::string{})+"},\"children\":[{"
        "\"type\":\"TableWidget\",\"name\":\"RuleTable\",\"fields\":{\"rect\":"
        +JsonRect({0,0,tableWidth,EditorPhysicalRows()*EditorGeometry::RuleHeight})
        +",\"columns\":[{\"width\":"+std::to_string(tableWidth)+",\"alignment\":{\"h\":\"left\",\"v\":\"top\"}}],\"rowHeight\":"+std::to_string(EditorGeometry::RuleHeight)+"},"
        "\"children\":["+rows+"]}]}]}";
    if(!EditorNeedsScroll())return view;
    return view+","
        "{\"type\":\"ScrollControllerWidget\",\"name\":\"RuleScrollController\",\"fields\":{\"rect\":"
        +JsonRect(EditorController())+",\"upArrowFilepath\":\"FrontEnd\\\\HD\\\\Final\\\\FrontEnd_ScrollUpBtn\","
        "\"downArrowFilepath\":\"FrontEnd\\\\HD\\\\Final\\\\FrontEnd_ScrollDownBtn\","
        "\"barFilepath\":\"PauseMenu\\\\VerticalIndicator\",\"viewName\":\"RuleScrollView\","
        "\"wheelScrollSound\":\"cursor_scroll_hd\",\"buttonScrollSound\":\"cursor_scroll_hd\"}}";
}
std::string RuleSummaryWidgets() {
    // Read-only rows reuse the rule-list captions and values. The native scroll
    // view contains long rules without introducing any editing hit targets.
    constexpr int rowHeight=EditorGeometry::SummaryRowHeight,width=EditorGeometry::SummaryViewport.width;
    std::string rows;
    for(std::size_t i=0;i<EditorRows.size();++i) {
        const auto& row=EditorRows[i];const auto name="SummaryRow"+std::to_string(i);
        const bool muted=!row.ruleEnabled;const int x=row.bonusGrouped?18:0;
        const auto title=(row.bonusLinked?EditorTexts["GroupOr"]+": ":std::string{})+row.title;
        std::string content=TextWidget(name+"Key",title,{x,2,width-x-8,26},22,false,false,true,true,false,muted);
        if(!row.comment.empty())content+=','+CommentWidgets(name+"Comment",row.comment,{x,28,width-x-8,48},muted,26,16);
        else if(!row.value.empty())content+=','+TextWidget(name+"Value",row.value,{x,28,width-x-8,48},20,false,true,false,true,true,muted);
        if(row.bonusGrouped) {
            const auto rail=[&](const char* part,D2RL::Widgets::Rect rect) {return "{\"type\":\"RectangleWidget\",\"name\":"+JsonQuote(name+part)+",\"fields\":{\"rect\":"+JsonRect(rect)+",\"color\":[0.65,0.55,0.35,"+(muted?std::string("0.67"):std::string("1.0"))+"]}}";};
            content+=','+rail("Rail",{0,0,2,rowHeight});content+=','+rail("RightRail",{width-2,0,2,rowHeight});
            if(row.bonusTop)content+=','+rail("TopRail",{0,0,width,2});
            if(row.bonusBottom)content+=','+rail("BottomRail",{0,rowHeight-2,width,2});
        }
        if(!rows.empty())rows+=',';
        rows+="{\"type\":\"TableRowWidget\",\"name\":"+JsonQuote(name+"TableRow")+",\"children\":[{\"type\":\"Widget\",\"name\":"+JsonQuote(name)+",\"fields\":{\"rect\":"+JsonRect({0,0,width,rowHeight})+"},\"children\":["+content+"]}]}";
    }
    const int height=static_cast<int>(EditorRows.size())*rowHeight;const bool scroll=height>EditorViewport().height;
    std::string result="{\"type\":\"ClipViewWidget\",\"name\":\"RuleViewport\",\"fields\":{\"rect\":"+JsonRect(EditorViewport())
        +",\"clipMouseInput\":true},\"children\":[{\"type\":\"ScrollViewWidget\",\"name\":\"RuleScrollView\",\"fields\":{\"fitToParent\":true"
        +(scroll?std::string(",\"scrollControllerName\":\"RuleScrollController\""):std::string{})
        +"},\"children\":[{\"type\":\"TableWidget\",\"name\":\"RuleTable\",\"fields\":{\"rect\":"+JsonRect({0,0,width,height})
        +",\"columns\":[{\"width\":"+std::to_string(width)+",\"alignment\":{\"h\":\"left\",\"v\":\"top\"}}],\"rowHeight\":"+std::to_string(rowHeight)+"},\"children\":["+rows+"]}]}]}";
    if(scroll)result+=",{\"type\":\"ScrollControllerWidget\",\"name\":\"RuleScrollController\",\"fields\":{\"rect\":"+JsonRect(EditorController())+",\"upArrowFilepath\":\"FrontEnd\\\\HD\\\\Final\\\\FrontEnd_ScrollUpBtn\",\"downArrowFilepath\":\"FrontEnd\\\\HD\\\\Final\\\\FrontEnd_ScrollDownBtn\",\"barFilepath\":\"PauseMenu\\\\VerticalIndicator\",\"viewName\":\"RuleScrollView\",\"wheelScrollSound\":\"cursor_scroll_hd\",\"buttonScrollSound\":\"cursor_scroll_hd\"}}";
    return result;
}
std::string BuildEditorLayout() {
    // First child catches empty-space clicks behind all interactive controls.
    const bool tall=TallEditorPanel();const auto height=tall?EditorGeometry::TallPanelHeight:EditorExpandedPanel()?1040:EditorGeometry::PanelHeight;
    const int panelWidth=EditorSearchPicker?EditorGeometry::SearchPanelWidth:EditorGeometry::PanelWidth;
    std::string children="{\"type\":\"ClickCatcherWidget\",\"name\":\"PanelClickCatcher\",\"fields\":{\"rect\":"+JsonRect({0,0,panelWidth,height})+"}}";
    const auto add=[&](std::string child){children+=',';children+=child;};
    const auto text=[&](const std::string& name,D2RL::Widgets::Rect rect) {
        if(EditorVisibility.contains(name) && !EditorVisibility.at(name))return;
        const auto entry=EditorTexts.find(name);
        if(entry==EditorTexts.end() || entry->second.empty())return;
        const bool centered=name=="Heading" || name=="Status" || name=="Editing";
        if(centered && (EditorHelpAvailable || EditorTestButtonVisible || EditorAudioShortcut))rect.width=1056;
        if(centered && EditorSearchPicker)rect.width+=panelWidth-EditorGeometry::PanelWidth;
        const auto value=name=="Status"||name=="Editing"?EditorGeometry::FitLine(entry->second,rect.width):entry->second;
        const auto field=name=="ParameterNamesLabel"?std::string("Params"):name=="SelectedBonusLabel"?std::string("Count"):name.ends_with("Label")?name.substr(0,name.size()-5):std::string{};
        const bool invalid=EditorFieldErrors.contains(field);
        const auto widget=TextWidget(name,value,{0,0,rect.width,rect.height},name=="Heading"?30:name=="SummaryHeading"?26:name=="CountHint"?18:20,centered,name=="GroupHint" || name=="Preview" || name=="ConditionHint" || name=="ParameterNames" || name=="CountHint" || name=="TestHint" || name=="SummaryHint" || name=="AreaSummary",false,false,name=="CountHint" || name=="TestHint" || name=="SummaryHint" || name=="AreaSummary",false,invalid);
        // Wrapping and clipping also contain a long unbroken value or error.
        add("{\"type\":\"ClipViewWidget\",\"name\":"+JsonQuote(name+"Clip")+",\"fields\":{\"rect\":"+JsonRect(rect)
            +",\"clipMouseInput\":true},\"children\":["+widget+"]}");
    };
    text("Heading",EditorGeometry::Heading);text("Status",EditorGeometry::Status);
    text("Editing",EditorGeometry::Editing);text("Preview",EditorRevealSettings?D2RL::Widgets::Rect{600,180,880,380}:EditorDeleteConfirm?D2RL::Widgets::Rect{80,180,1400,392}:EditorAreasForm?D2RL::Widgets::Rect{80,420,448,180}:EditorAudioSettings?D2RL::Widgets::Rect{600,280,880,270}:EditorSoundForm?D2RL::Widgets::Rect{80,464,448,142}:EditorCombinedAction || EditorCommentForm?D2RL::Widgets::Rect{80,320,448,286}:(EditorInlineBonus || EditorSeparateBonus)?D2RL::Widgets::Rect{80,464,448,148}:EditorHelpAvailable?D2RL::Widgets::Rect{80,548,448,60}:EditorVisibility["Description"]?(EditorVisibility["L2"]?D2RL::Widgets::Rect{80,400,448,190}:D2RL::Widgets::Rect{80,320,448,270}):EditorGeometry::Preview);
    if(EditorRevealSettings)for(unsigned i=0;i<EditorRevealTitles.size();++i)
        add(CheckboxChoice("RevealKey"+std::to_string(i),"RevealModifier:"+std::to_string(i),80,196+static_cast<int>(i)*76,EditorRevealChoice==i,EditorRevealTitles[i],500,false,true));
    if(EditorRuleSummaryVisible) {
        const auto frame=EditorGeometry::SummaryFrame;
        const std::array<D2RL::Widgets::Rect,4> edges{{{frame.x,frame.y,frame.width,2},{frame.x,frame.y+frame.height-2,frame.width,2},{frame.x,frame.y,2,frame.height},{frame.x+frame.width-2,frame.y,2,frame.height}}};
        for(std::size_t edge=0;edge<edges.size();++edge)add("{\"type\":\"RectangleWidget\",\"name\":"+JsonQuote("SummaryBorder"+std::to_string(edge))+",\"fields\":{\"rect\":"+JsonRect(edges[edge])+",\"color\":[0.647,0.557,0.353,1.0]}}");
        text("SummaryHeading",EditorGeometry::SummaryHeading);text("SummaryHint",EditorGeometry::SummaryHint);
        if(EditorNeedsScroll())add("{\"type\":\"ImageWidget\",\"name\":\"ScrollTrackBackground\",\"fields\":{\"rect\":"+JsonRect(EditorGeometry::SummaryTrack)+",\"filename\":\"d2rloader\\\\custom-loot-filter\\\\editor-summary-scroll-track\"}}");
        add(RuleSummaryWidgets());
    }
    if(EditorRulesVisible)text("GroupHint",{80,1532,1300,72});
    if(EditorKindsVisible)text("ConditionHint",{80,1532,1300,72});
#if CLF_ENABLE_TEST_ITEM
    if(EditorTestButtonVisible)add(EditorClickButton("TestItemsButton","TestItems",{1176,48,336,60},"editor-header-button",EditorTexts["TestItems"],
        TextWidget("TestItemsButtonText",EditorTexts["TestItems"],{20,0,296,60},24,true)));
#endif
    if(EditorTestVisible)text("TestHint",{80,1540,1300,72});
    if(EditorAudioShortcut)add(EditorClickButton("AudioSettingsButton","AudioSettings",{1176,48,336,60},"editor-header-button",EditorTexts["AudioSettings"],
        TextWidget("AudioSettingsText",EditorTexts["AudioSettings"],{20,0,296,60},24,true,false,false,true)));
    if(EditorHelpAvailable) {
        const D2RL::Widgets::Rect helpRect{1176,48,336,60};
        add(EditorClickButton("HelpToggle","Help",helpRect,"editor-header-button","",
            TextWidget("HelpToggleText",EditorTexts["HelpToggle"],{20,0,helpRect.width-40,60},24,true)));
        if(EditorHelpOpen) {
            add("{\"type\":\"ImageWidget\",\"name\":\"HelpFrame\",\"fields\":{\"rect\":"+JsonRect({panelWidth,0,720,820})
                +",\"filename\":\"d2rloader\\\\custom-loot-filter\\\\editor-help-panel\"},\"children\":["
                +"{\"type\":\"ClickCatcherWidget\",\"name\":\"HelpClickCatcher\",\"fields\":{\"rect\":"+JsonRect({0,0,720,820})+"}},"
                +TextWidget("HelpHeading",EditorTexts["HelpHeading"],{32,32,656,50},28,true,false,true)+','
                +"{\"type\":\"ClipViewWidget\",\"name\":\"HelpBodyClip\",\"fields\":{\"rect\":"+JsonRect({40,104,640,666})
                +",\"clipMouseInput\":true},\"children\":["+([&] {
                    if(EditorExamples.empty())return TextWidget("HelpBody",EditorTexts["HelpBody"],{0,0,640,666},20,false,true,false,false,true);
                    std::string result=TextWidget("ExamplesIntro",EditorTexts["ExamplesIntro"],{0,0,640,136},20,false,true,false,false,true);
                    for(std::size_t i=0;i<EditorExamples.size();++i) {
                        const int y=144+static_cast<int>(i)*104;
                        result+=','+TextWidget("ExampleSource"+std::to_string(i),EditorExamples[i].first,{0,y,640,44},20,false,true,false,false,true);
                        result+=','+ExampleWidgets("ExampleResult"+std::to_string(i),EditorExamples[i].second,{0,y+44,640,52});
                    }
                    result+=','+TextWidget("ExamplesColorsHeading",EditorTexts["ExamplesColorsHeading"],{0,456,640,28},20,false,false,true,false,true);
                    constexpr std::array<std::string_view,3> names{"gold white red green","blue gray orange yellow","purple pink default"};
                    for(std::size_t row=0;row<names.size();++row) {
                        std::string formatted;auto remaining=names[row];
                        while(!remaining.empty()) {
                            const auto end=remaining.find(' ');const auto name=remaining.substr(0,end);
                            char color=DefaultTextColor;for(const auto& entry:CustomLootFilter::NamedColors)if(entry.name==name)color=entry.chatCode;
                            if(name=="pink")color='O';formatted+="\xEE\x81\xBE";formatted+=color;formatted+="{"+std::string(name)+"}  ";
                            remaining.remove_prefix(end==remaining.npos?remaining.size():end+1);
                        }
                        result+=','+ExampleWidgets("ExamplePalette"+std::to_string(row),formatted,{0,488+static_cast<int>(row)*48,640,48},20);
                    }
                    return result;
                })()+"]}]}");
        }
    }
    if(tall || EditorSoundForm) {
        const auto viewport=EditorViewport();
        if(EditorNeedsScroll())add("{\"type\":\"ImageWidget\",\"name\":\"ScrollTrackBackground\",\"fields\":{\"rect\":"+JsonRect({EditorController().x-2,viewport.y,56,viewport.height})
            +",\"filename\":"+JsonQuote(EditorSoundForm?"d2rloader\\custom-loot-filter\\editor-summary-scroll-track":(EditorSearchPicker || EditorRulesVisible)?"d2rloader\\custom-loot-filter\\editor-search-scroll-track":"d2rloader\\custom-loot-filter\\editor-scroll-track")+"}}");
        add(RuleScrollWidgets());
    }
    if(EditorSearchPicker) {
        text("SearchResults",{80,264,1780,24});
        text("PickerHelp",{80,1600,1320,24});
        add(CheckboxChoice("SelectedOnly","S",EditorPagedChoices||EditorGoldControls?544:808,1533,EditorSelectedOnly,EditorTexts["SelectedOnly"],EditorPagedChoices||EditorGoldControls?440:820));
        if(EditorGoldControls)add(EditorClickButton("GoldComparison","GoldCompare",{1000,1528,416,64},"editor-action-button",EditorTexts["GoldComparison"],
            TextWidget("GoldComparisonText",EditorTexts["GoldComparison"],{20,0,376,64},24,true)));
        if(EditorPagedChoices) {
            if(EditorChoicePage)add(EditorClickButton("IndexPreviousPage","PagePrevious",{1000,1528,416,64},"editor-action-button",EditorTexts["PreviousPage"],
                TextWidget("IndexPreviousText",EditorGeometry::FitLine(EditorTexts["PreviousPage"],376,24),{20,0,376,64},24,true)));
            if(EditorChoicePage+1<EditorChoicePageCount)add(EditorClickButton("IndexNextPage","PageNext",{1440,1528,416,64},"editor-action-button",EditorTexts["NextPage"],
                TextWidget("IndexNextText",EditorGeometry::FitLine(EditorTexts["NextPage"],376,24),{20,0,376,64},24,true)));
        }
    }
    if(EditorActionColorsVisible) {
        const auto shift=EditorErrorShift(324);text("ActionColorLabel",{600,324+shift,880,32});
        for(std::size_t index=0;index<=CustomLootFilter::NamedColors.size();++index) {
            const auto color=index?std::string(CustomLootFilter::NamedColors[index-1].name):std::string{};
            const auto title=index?EditorTexts["ActionColor"+std::to_string(index)]:EditorTexts["ActionDefaultColor"];
            add(CheckboxChoice("ActionColor"+std::to_string(index),"C:"+std::to_string(index),600+static_cast<int>(index%3)*293,
                360+shift+static_cast<int>(index/3)*54,EditorActionColor==color,title,280,true));
        }
    }
    if(EditorSeparateBonus) {
        const auto y=EditorPresenceSkill?288:376;const auto shift=EditorErrorShift(y);
        text("ParameterNamesLabel",{600,y-36+shift,880,32});text("ParameterNames",{600,y+shift,880,108});
    }
    if(EditorInlineBonus) {
        const auto shift=EditorErrorShift(420);
        for(std::size_t position=EditorInlinePage*6;position<std::min(EditorInlineVisible.size(),(EditorInlinePage+1)*6);++position) {
            const auto index=EditorInlineVisible[position];const auto& choice=EditorInlineChoices[index];const auto slot=position%6;
            auto title=choice.title;
            if(InlineBonusNeedsClass)title+=" ("+choice.catalogGroup+")";
            add(CheckboxChoice("InlineBonus"+std::to_string(index),"V:"+std::to_string(index),600+static_cast<int>(slot%2)*440,
                432+shift+static_cast<int>(slot/2)*54,choice.checked,title,432,false,true));
        }
        text("InlineResults",{600,596+shift,880,24});
    }
    if(EditorParameterMatch) {
        const auto shift=EditorErrorShift(524);text("SelectedBonusLabel",{600,488+shift,880,32});
        add(EditorClickButton("ParameterMatch","ParameterMatch",{600,524+shift,880,60},"editor-parameter-match",EditorTexts["ParameterMatch"],
            TextWidget("ParameterMatchText",EditorGeometry::FitLine(EditorTexts["ParameterMatch"],840,20),{20,0,840,60},20,true)));
    } else if(EditorVisibility["Count"])text("CountHint",{784,522+EditorErrorShift(524),696,80});
    if(EditorChoiceForm && !EditorChoiceScroll) {
        text("ValueLabel",{80,232,1300,32});
        for(std::size_t i=0;i<EditorChoices.size();++i) {
            const auto& option=EditorChoices[i];
            add(CheckboxChoice("ValueChoice"+std::to_string(i),"V:"+std::to_string(i),80+static_cast<int>(i%(EditorAppearanceForm?3:2))*(EditorAppearanceForm?430:650),
                276+static_cast<int>(i/(EditorAppearanceForm?3:2))*62,option.checked,option.title,EditorAppearanceForm?416:620,false,EditorAppearanceForm));
        }
    }
    if(EditorAreasForm) {
        add(CheckboxChoice("AreaTowns","AreaTowns",600,196,EditorAreaTowns,EditorTexts["AreaTowns"],880));
        text("AreaSummary",{600,280,880,280});
    }

    if(EditorBooleanForm) {
        text("ValueLabel",EditorGeometry::InputLabel("Value"));
        add(BooleanChoices("BooleanValue","T:",600,306,EditorInputs["Value"]=="true"));
    }
    for(const auto prefix:{'L','B','P'})for(int i=0;i<(prefix=='L'?4:prefix=='B'?6:1);++i) {
        const auto name=std::string(1,prefix)+std::to_string(i);
        if(!EditorVisibility[name])continue;
        const auto rect=prefix=='P'?EditorGeometry::Selector:EditorRects.at(name);
        const bool largeLeft=prefix=='L' && (EditorLeftButtonPointSize==24 || (name=="L2" && EditorVisibility["Description"]));
        const auto label=TextWidget(name+"Text",largeLeft?EditorGeometry::ButtonTitles[name]:EditorTexts[name+"Text"],{20,0,rect.width-40,rect.height},prefix=='B'?24:prefix=='L'?EditorLeftButtonPointSize:20,true,false,false,largeLeft);
        add(EditorClickButton(name,name,rect,prefix=='B'?"editor-action-button":"editor-list-button",EditorGeometry::ButtonTitles[name],label));
    }
    for(const auto name:EditorInputNames) {
        if(!EditorVisibility[name])continue;
        auto label=EditorGeometry::InputLabel(name);
        if(std::strcmp(name,"Volume")==0)label={600,160,880,32};
        if(EditorSoundForm && std::strcmp(name,"Search")==0)label={600,160,880,32};
        auto rect=EditorBaseInput(name);
        if(EditorBonusRange && std::strcmp(name,"Value")==0) {label.width=400;rect.width=400;}
        if(EditorLargeValue && std::strcmp(name,"Value")==0) {label={80,244,1300,32};rect={80,280,1300,300};}
        if(EditorCombinedAction && std::strcmp(name,"Value")==0) {label={600,160,880,32};rect={600,196,880,80};}
        if(EditorCommentForm && std::strcmp(name,"Value")==0) {label={600,160,880,32};rect={600,196,880,160};}
        if(EditorInlineBonus && std::strcmp(name,"Search")==0)label={600,340,880,26};
        const auto shift=EditorErrorShift(rect.y);label.y+=shift;rect.y+=shift;
        text(std::string(name)+"Label",label);
        const bool description=std::strcmp(name,"Description")==0;
        const int inputSize=std::strcmp(name,"Name")==0?30:24;
        const bool multiline=description || std::strcmp(name,"Params")==0 || (EditorLargeValue && !EditorCombinedAction && std::strcmp(name,"Value")==0);
        const bool wrap=multiline || (EditorCombinedAction && std::strcmp(name,"Value")==0);
        const auto input="{\"type\":\"InputTextBoxWidget\",\"name\":"+JsonQuote(name)+",\"fields\":{\"rect\":"+JsonRect({0,0,rect.width,rect.height})
            +",\"maxStringLength\":"+(description?"512":"4095")+",\"alwaysAcceptsKeyInput\":false,\"canInsertNewlines\":"+(multiline?"true":"false")
            +",\"backgroundColor\":[0.025,0.025,0.025,0.95],\"padding\":{\"left\":10,\"right\":10,\"top\":6,\"bottom\":6},"
            "\"fontType\":\"12ptF\",\"fontStyle\":{\"fontFace\":\"Exocet\",\"fontColor\":\"$FontColorWhite\",\"pointSize\":"+std::to_string(inputSize)
            +",\"alignment\":{\"h\":\"left\",\"v\":"+JsonQuote(multiline?"top":"center")+"},\"options\":{\"lineWrap\":"+(wrap?"true":"false")+",\"newlineHandling\":\"standard\"}}}}";
        const std::array<D2RL::Widgets::Rect,4> edges{{{rect.x-2,rect.y-2,rect.width+4,2},
            {rect.x-2,rect.y+rect.height,rect.width+4,2},{rect.x-2,rect.y,2,rect.height},
            {rect.x+rect.width,rect.y,2,rect.height}}};
        for(std::size_t edge=0;edge<edges.size();++edge)
            add("{\"type\":\"RectangleWidget\",\"name\":"+JsonQuote(std::string(name)+"Border"+std::to_string(edge))
                +",\"fields\":{\"rect\":"+JsonRect(edges[edge])+",\"color\":"+(EditorFieldErrors.contains(name)?std::string("[0.95,0.18,0.17,1.0]"):std::string("[0.647,0.557,0.353,1.0]"))+"}}");
        add("{\"type\":\"ClipViewWidget\",\"name\":"+JsonQuote(std::string(name)+"Clip")+",\"fields\":{\"rect\":"+JsonRect(rect)
            +",\"clipMouseInput\":true},\"children\":["+input+"]}");
    }
    if(EditorValidationPanel())for(const auto& [field,message]:EditorFieldErrors) {
        if(!EditorVisibility[field] && !(field=="Params" && EditorNamedParameters) && !(field=="Count" && EditorParameterMatch))continue;
        auto rect=EditorBaseInput(field);const auto originalY=rect.y;rect.y+=EditorErrorShift(originalY)+rect.height+4;rect.height=24;
        if(field=="Count") {rect.width=880;rect.y=606+EditorErrorShift(originalY);}
        if(field=="Params" && EditorInlineBonus)rect.y=628+EditorErrorShift(originalY);
        add(TextWidget("Error"+field,message,rect,18,false,false,false,true,true,false,true));
    }
    return std::string("{\"type\":\"Panel\",\"name\":\"custom-loot-filter/LootFilterEditor\",\"fields\":{\"anchor\":{\"x\":0.5,\"y\":")
        +(tall?"0.44":"0.5")+"},\"priority\":8500},\"children\":[{\"type\":\"ImageWidget\",\"name\":\"Frame\",\"fields\":{\"rect\":"
        +JsonRect({-panelWidth/2,-height/2,panelWidth,height})+",\"filename\":"+JsonQuote(EditorSearchPicker?"d2rloader\\custom-loot-filter\\editor-panel-search":tall?"d2rloader\\custom-loot-filter\\editor-panel-tall":EditorExpandedPanel()?"d2rloader\\custom-loot-filter\\editor-panel-validation":"d2rloader\\custom-loot-filter\\editor-panel")+"},\"children\":["+children+"]}]}";
}
void CaptureEditorInputs() {
    if(!EditorPanelLoaded || !EditorShown)return;
    if((TallEditorPanel() || EditorRuleSummaryVisible || EditorSoundForm) && EditorNeedsScroll())if(const auto value=EditorNativeScroll()) {
        const auto range=std::max(0,EditorContentHeight()-EditorViewport().height);
        EditorScrollOffset()=static_cast<int>(std::lround(*value*range));
    }
    for(const auto name:EditorInputNames) {
        if(!EditorVisibility[name])continue;
        D2RL::Widgets::WidgetHandle widget{};
        if(EditorWidgets->findWidget(Context,EditorRoot,name,&widget)!=D2RL::Widgets::Result::Success)
            throw std::runtime_error("Cannot find editor input");
        std::array<char,4096> text{};std::uint32_t size{};
        if(EditorWidgets->getInputText(Context,widget,text.data(),static_cast<std::uint32_t>(text.size()),&size)
            !=D2RL::Widgets::Result::Success)throw std::runtime_error("Cannot read editor input");
        EditorInputs[name]=text.data();
    }
    CaptureEditorMetadata();
}
void PresentEditorLayout() {
    if(!EditorShown)return;
    const auto json=BuildEditorLayout();
    if(EditorPanelLoaded) {
        if(EditorPanels->closePanel(Context,EditorPanel)!=D2RL::Panels::Result::Success)
            throw std::runtime_error("Cannot close editor before refreshing its layout");
        const D2RL::Widgets::UiAction unload{.structSize=D2RL::Widgets::UiActionSize,
            .target="PanelManager",.command="UnloadPanel",.text="custom-loot-filter/LootFilterEditor"};
        if(EditorWidgets->dispatchUiAction(Context,&unload)!=D2RL::Widgets::Result::Success)
            throw std::runtime_error("The loader could not unload the editor layout");
        EditorPanelLoaded=false;
    }
    if(EditorLayoutResource) {
        if(EditorResources->unregisterResource(Context,EditorLayoutResource)!=D2RL::Resources::Result::Success)
            throw std::runtime_error("Cannot refresh editor layout resource");
        EditorLayoutResource=0;
    }
    const D2RL::Resources::ResourceRegistration resource{.structSize=D2RL::Resources::ResourceRegistrationSize,
        .path="data/global/ui/layouts/custom-loot-filter/LootFilterEditorhd.json",.bytes=json.data(),.byteCount=json.size()};
    if(EditorResources->registerResource(Context,&resource,&EditorLayoutResource)!=D2RL::Resources::Result::Success)
        throw std::runtime_error("Cannot register refreshed editor layout");
    if(EditorPanels->openPanel(Context,EditorPanel)!=D2RL::Panels::Result::Success)
        throw std::runtime_error("Cannot open refreshed editor layout");
    EditorPanelLoaded=true;
    if(EditorWidgets->findPanel(Context,"custom-loot-filter/LootFilterEditor",&EditorRoot)!=D2RL::Widgets::Result::Success)
        throw std::runtime_error("Cannot find refreshed editor panel");
    for(const auto name:EditorInputNames)if(EditorVisibility[name]) {
        D2RL::Widgets::WidgetHandle widget{};
        if(EditorWidgets->findWidget(Context,EditorRoot,name,&widget)!=D2RL::Widgets::Result::Success)throw std::runtime_error("Cannot find editor input");
        if(EditorHasInputSetter) {
            if(EditorWidgets->setInputText(Context,widget,EditorInputs[name].c_str())!=D2RL::Widgets::Result::Success)throw std::runtime_error("Cannot populate editor input");
        } else if(!EditorNativePopulate(name,EditorInputs[name]))throw std::runtime_error("Native text entry layout could not be validated; editor closed without changing the filter");
        if(std::strcmp(name,"Search")==0
            && D2RL::HasWidgetServiceField(EditorWidgets,D2RL::WidgetServiceSetWidgetEventMessageFieldEnd)
            && EditorWidgets->setWidgetEventMessage
            && EditorWidgets->setWidgetEventMessage(Context,widget,D2RL::Widgets::EventKind::InputReturn,
                "custom-loot-filter-editor",EditorInlineBonus?"L2":"B4")!=D2RL::Widgets::Result::Success)
            throw std::runtime_error("Cannot connect the search Enter action");
        std::array<char,4096> actual{};std::uint32_t required{};
        if(EditorWidgets->getInputText(Context,widget,actual.data(),static_cast<std::uint32_t>(actual.size()),&required)!=D2RL::Widgets::Result::Success
            || EditorInputs[name]!=actual.data())throw std::runtime_error("Editor input did not retain its full value; filter was not changed");
    }
    if((TallEditorPanel() || EditorRuleSummaryVisible || EditorSoundForm) && EditorNeedsScroll()) {
        const auto range=std::max(0,EditorContentHeight()-EditorViewport().height);
        const auto offset=std::clamp(EditorScrollOffset(),0,range);
        const auto controller=EditorController();
        EditorNativeRestore(range?static_cast<float>(offset)/range:0.0F,controller.width,controller.height);
    }
    if(!EditorWantedFocus.empty()) {if(EditorVisibility[EditorWantedFocus])FocusEditorText(EditorWantedFocus.c_str());EditorWantedFocus.clear();}
    if(!EditorRefreshKeyboard() && !EditorTextEntrySupported) {
        EditorShown=false;
        (void)EditorPanels->closePanel(Context,EditorPanel);
        throw std::runtime_error("Could not capture keyboard input for the loot filter editor; panel closed");
    }
}
