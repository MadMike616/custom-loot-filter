// Included inside the plugin's private namespace after its runtime services.
#ifndef CLF_ENABLE_TEST_ITEM
#define CLF_ENABLE_TEST_ITEM 0
#endif
#include "editor_resources.hpp"
#include "editor_geometry.hpp"
#include "editor_sprites.hpp"

const D2RL::PanelService* EditorPanels{};
const D2RL::WidgetService* EditorWidgets{};
const D2RL::SharedEventService* EditorEvents{};
const D2RL::InputService* EditorInput{};
D2RL::Panels::RegistrationHandle EditorPanel{};
D2RL::SharedEvents::ListenerHandle EditorListener{};
D2RL::Input::ActionHandle EditorAction{},RevealHiddenAction{};
D2RL::Input::KeyListenerHandle RevealModifierListener{};
D2RL::Widgets::WidgetHandle EditorRoot{};
bool EditorAvailable() noexcept { return EditorPanel!=0; }
#include "editor_native.hpp"
#include "editor_keyboard.hpp"
bool EditorTextEntrySupported{};
bool (*EditorRefreshKeyboard)() noexcept=EditorKeyboard::Refresh;
std::string EditorWantedFocus;
bool FocusEditorText(const char* name) {
    D2RL::Widgets::WidgetHandle widget{};
    if(EditorWidgets->findWidget(Context,EditorRoot,name,&widget)!=D2RL::Widgets::Result::Success)return false;
    if(D2RL::HasWidgetServiceField(EditorWidgets,D2RL::WidgetServiceFocusWidgetFieldEnd) && EditorWidgets->focusWidget)
        return EditorWidgets->focusWidget(Context,widget)==D2RL::Widgets::Result::Success;
    return EditorNative::Focus(name);
}
bool SingleLineEditorText(std::uintptr_t widget) noexcept;
void SyncTextPreview(bool wanted);
void StopTextPreview() noexcept;
void ShutdownTextPreview() noexcept;
bool RegisterTextPreview();
namespace EditorTextPreview {bool ActivePage() noexcept;}
void CaptureEditorMetadata();
#include "editor_layout.hpp"
void SyncItemPreview(bool wanted);
void StopItemPreview() noexcept;
void ShutdownItemPreview() noexcept;
bool RegisterItemPreview() noexcept;

enum class EditorPage { Home, Profiles, Rules, Kinds, Form, Options, ConfirmSwitch, ConfirmOverwrite, ConfirmDelete, Catalog, Parameters, Areas, Appearance, TestItems, TestResult, SoundSettings, RevealSettings };
enum class ParameterKind { None, Skills, Trees, Classes, ClassScope };
struct EditorDraft {
    Editor::Document document;
    std::string name, loadedName, loadedSource, pendingName,ruleSearch,appearanceKind,actionBackground,actionAnimation,actionBackgroundAnimation;
    std::string error;
    std::string deleteName,deleteSource;
    EditorPage page{EditorPage::Home};
    EditorPage formReturn{EditorPage::Rules};
    EditorPage audioReturn{EditorPage::Home};
    std::string audioPreviewCue{"chime"};
    unsigned revealChoice{};
    std::vector<std::string> profiles;
    std::size_t rule{}, field{}, offset{};
    bool initialized{}, dirty{}, newField{},manualCodes{};
    std::unordered_map<std::string,std::string> fieldErrors;
    std::string kind{"codes"}, comparison{">="};
    std::string catalogOriginalChoice,originalBonusCode,originalBonusParams,originalBonusCount;
    bool combinedAction{},codeHadGold{},helpOpen{},classBonusScope{},excludeAreaTowns{};std::string originalAreas;std::string actionColor,goldComparison{">="};
    ParameterKind parameterKind{};std::string parameterTabProperty;bool manualParameters{},parameterAll{};
} Draft;
void CaptureEditorMetadata() {
    if(Draft.page!=EditorPage::Home || !EditorVisibility["Description"])return;
    const auto& description=EditorInputs["Description"];
    if(description!=Draft.document.Description()) {Draft.document.SetDescription(description);Draft.dirty=true;}
}
constexpr std::array<std::string_view,21> FieldKinds{
    "codes","exclude_codes","itype","qualities","sockets","ethereal","runeword","rarity","index",
    "player_level","gold_amount","exclude_areas","property","stat","hide","notify","item_color","label","border","comment","sound"};
constexpr std::array<std::string_view,6> Comparisons{">=","==","<=",">","<","!="};
bool IsAction(std::string_view key) noexcept {
    return key=="sound" || key=="notify" || key=="label" || key=="item_color" || key=="border" || key=="background" || key=="label_animation" || key=="background_animation" || key=="hide";
}
bool IsBoolean(std::string_view key) noexcept {
    return key=="ethereal" || key=="runeword" || key=="hide";
}

std::string EditorText(const char* key) {
    std::array<char,2048> text{}; std::uint32_t required{};
    if(Localization && Localization->getStringByKey(Context,key,text.data(),static_cast<std::uint32_t>(text.size()),&required)
        ==D2RL::Localization::Result::Success) return text.data();
    // A resource/service failure remains usable in English.
    for(const auto& entry:EditorEnglish) if(entry.key==std::string_view(key)) return entry.value;
    return key;
}
std::string DisplayFilterName(std::string name) {
    if(name.size()>=5) {
        auto extension=name.substr(name.size()-5);
        for(auto& c:extension)if(c>='A'&&c<='Z')c+=32;
        if(extension==".toml")name.resize(name.size()-5);
    }
    return name;
}
std::string FieldTitle(std::string_view key) {
    const bool property=key.starts_with("property."),stat=key.starts_with("stat.");
    const std::string kind(property?"property":stat?"stat":key=="exclude_towns"?"exclude_areas":key);
    auto text=EditorText(("Field_"+kind).c_str());
    if(property || stat)text+=": "+std::string(key.substr(property?9:5));
    return text;
}
D2RL::Widgets::WidgetHandle EditorWidget(const std::string& name) {
    D2RL::Widgets::WidgetHandle found{};
    if(EditorWidgets->findWidget(Context,EditorRoot,name.c_str(),&found)!=D2RL::Widgets::Result::Success)
        throw std::runtime_error("Editor widget missing: "+name);
    return found;
}
void EditorLabel(const std::string& name,const std::string& text) {EditorTexts[name]=text;}
void EditorVisible(const std::string& name,bool visible) {EditorVisibility[name]=visible;}
std::string EditorInputText(const char* name) {return EditorInputs[name];}
void EditorSetInput(const char* name,const std::string& text) {EditorInputs[name]=text;}
void EditorButton(const std::string& name,const std::string& text) {
    EditorVisible(name,!text.empty());
    EditorGeometry::ButtonTitles[name]=text;
    if(!text.empty())EditorLabel(name+"Text",EditorGeometry::FitLine(text,(name.starts_with('B')?EditorGeometry::ButtonWidth:EditorGeometry::ListWidth)-40));
}
std::vector<std::string> SplitValues(std::string_view text) {
    std::vector<std::string> result; std::size_t start{}; int depth{}; char quote{}; bool escape{};
    for(std::size_t i=0;i<=text.size();++i) {
        const char c=i<text.size()?text[i]:',';
        if(quote) { if(escape)escape=false; else if(c=='\\' && quote=='"')escape=true; else if(c==quote)quote=0; }
        else if(c=='"'||c=='\'')quote=c;
        else if(c=='['||c=='{')++depth;
        else if(c==']'||c=='}')--depth;
        else if(c==',' && depth==0) { auto value=Editor::Trim(text.substr(start,i-start)); if(!value.empty())result.push_back(value); start=i+1; }
    }
    return result;
}
std::string ArrayDisplay(std::string text) {
    text=Editor::Trim(text);
    if(text.starts_with('[') && text.ends_with(']'))text=text.substr(1,text.size()-2);
    std::string result;
    for(const auto& part:SplitValues(text)) { if(!result.empty())result+=", "; result+=Editor::Unquote(part); }
    return result;
}
std::string ArrayExpression(std::string_view text,bool numeric,bool mixed=false) {
    std::string result="[";
    for(const auto& part:SplitValues(text)) {
        if(result.size()>1)result+=", ";
        const auto value=Editor::Unquote(part);
        const bool integer=!value.empty() && value.find_first_not_of("0123456789")==value.npos;
        if(numeric && !integer)throw std::runtime_error("Expected nonnegative numbers separated by commas");
        result+=(numeric || (mixed && integer))?value:Editor::Quote(value);
    }
    return result+"]";
}
std::string IndexExpression(std::string_view text) {
    std::string result="[";
    for(const auto& part:SplitValues(text)) {
        RecordIndexSelector selector;
        if(!ParseRecordIndexSelector(Editor::Unquote(part),selector))throw std::runtime_error("Expected a record ID or unique:ID, set:ID or inferior:ID");
        if(result.size()>1)result+=", ";
        const auto value=RecordIndexSelectorText(selector);
        result+=selector.quality==Quality::Unknown?value:Editor::Quote(value);
    }
    return result+"]";
}
std::string PropertyKey(std::string name,bool property) {
    if(!property)return "stat."+name;
    const auto dot=name.find('.');
    const auto code=name.substr(0,dot);
    const bool bare=!code.empty() && code.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==code.npos;
    return "property."+(bare?code:Editor::Quote(code))+(dot==name.npos?"":name.substr(dot));
}
std::string PropertyName(std::string_view key) {
    key.remove_prefix(key.starts_with("property.")?9:5);
    if(!key.empty() && (key.front()=='"'||key.front()=='\'')) {
        const auto end=key.find(key.front(),1);
        if(end!=key.npos)return Editor::Unquote(key.substr(0,end+1))+std::string(key.substr(end+1));
    }
    return std::string(key);
}
#include "editor_mod_strings.hpp"
#include "editor_choices.hpp"
#include "editor_action_forms.hpp"
#include "editor_parameters.hpp"
#include "editor_areas.hpp"
#include "editor_bonus_groups.hpp"
#include "editor_help.hpp"
#include "editor_validation.hpp"
void RenderEditor();
#include "editor_test_items.hpp"
void OpenDefinitionCatalog() {
    EditorWantedFocus="Search";
    Draft.catalogOriginalChoice=CanonicalDefinition(Draft.kind,EditorInputText("Code"));
    PrepareDefinitionChoices(Draft.kind,EditorInputText("Code"));
    EditorAppliedSearch.clear();EditorSelectedOnly=EditorSelectedOnlyAutomatic=false;EditorSetInput("Search","");
    Draft.page=EditorPage::Catalog;
}
void RefreshSoundChoices();
void OpenField(const Editor::Field& field,bool fresh) {
    DropSounds::Stop(false);
    EditorWantedFocus=(IsSearchChoiceField(field.key) || field.key=="sound")?"Search":"";
    Draft.fieldErrors.clear();
    Draft.helpOpen=false;
    Draft.manualParameters=false;ResetInlineBonus();
    Draft.formReturn=Draft.page==EditorPage::Kinds?EditorPage::Kinds:EditorPage::Rules;
    Draft.newField=fresh;
    Draft.combinedAction=field.key=="notify" || field.key=="label";
    Draft.actionBackgroundAnimation=RuleString("background_animation");if(Draft.actionBackgroundAnimation=="none")Draft.actionBackgroundAnimation.clear();
    Draft.actionBackground=RuleString("background");Draft.actionAnimation=RuleString("label_animation");if(Draft.actionAnimation=="none")Draft.actionAnimation.clear();
    Draft.actionColor=Draft.combinedAction?RuleString(field.key=="notify"?"item_color":"border"):std::string{};
    if(field.key=="codes") {
        Draft.codeHadGold=HasGoldCode(ArrayDisplay(field.value));Draft.goldComparison=">=";
        auto gold=RuleString("gold_amount");
        for(const auto op:Comparisons)if(gold.starts_with(op)) {Draft.goldComparison=op;gold=Editor::Trim(std::string_view(gold).substr(op.size()));break;}
        EditorSetInput("Gold",gold);
    }
    Draft.manualCodes=false;EditorAppliedSearch.clear();EditorSelectedOnly=EditorSelectedOnlyAutomatic=false;EditorSetInput("Search","");
    Draft.kind=field.key.starts_with("property.")?"property":field.key.starts_with("stat.")?"stat":field.key;
    if(Draft.kind=="exclude_towns")Draft.kind="exclude_areas";
    Draft.excludeAreaTowns=Draft.kind=="exclude_areas" && RuleString("exclude_towns")=="true";
    Draft.comparison=">=";
    std::string name, value=field.value, params, count="1",maximum;
    const bool stat=Draft.kind=="property"||Draft.kind=="stat";
    if(stat)name=PropertyName(field.key);
    if(stat || Draft.kind=="player_level" || Draft.kind=="gold_amount") {
        if(value.starts_with('{') && value.ends_with('}')) {
            for(const auto& part:SplitValues(std::string_view(value).substr(1,value.size()-2))) {
                const auto entry=Editor::ReadField(part);
                if(entry.key=="params")params=ArrayDisplay(entry.value);
                else if(entry.key=="min_matches")count=entry.value;
                else if(entry.key=="value")value=entry.value;
            }
        }
        if(field.op!="=")Draft.comparison=field.op;
        else {
            value=Editor::Unquote(value);
            const auto range=value.find("..");
            if(stat && range!=value.npos) {maximum=Editor::Trim(std::string_view(value).substr(range+2));value=Editor::Trim(std::string_view(value).substr(0,range));Draft.comparison="between";}
            else for(const auto op:Comparisons)if(value.starts_with(op)) { Draft.comparison=op; value=Editor::Trim(std::string_view(value).substr(op.size())); break; }
        }
    } else if(value.starts_with('['))value=ArrayDisplay(value);
    else value=Editor::Unquote(value);
    if(Draft.kind=="exclude_areas")value=ArrayDisplay(RuleString("exclude_areas"));
    if(Draft.kind=="notify") {auto inlineColor=InlineNotificationColor(value,Draft.actionColor);value=std::move(inlineColor.text);if(inlineColor.converted)Draft.actionColor.clear();}
    EditorSetInput("Code",name); EditorSetInput("Value",value);
    EditorSetInput("Params",params); EditorSetInput("Count",count);
    Draft.originalBonusCode=name;Draft.originalBonusParams=params;Draft.originalBonusCount=count;
    EditorSetInput("Max",maximum);Draft.parameterAll=SplitValues(params).size()>1 && count==std::to_string(SplitValues(params).size());
    PrepareChoices(Draft.kind,Draft.kind=="exclude_areas"?ArrayExpression(value,true):field.value);
    if(Draft.kind=="index" && !fresh)EditorSelectedOnly=EditorSelectedOnlyAutomatic=std::any_of(EditorChoices.begin(),EditorChoices.end(),[](const auto& choice){return choice.checked;});
    Draft.page=EditorPage::Form;
    if(Draft.kind=="sound")RefreshSoundChoices();
}
void LoadDraft(std::string name) {
    const auto source=Editor::ReadFile(FilterStore.folder/Editor::Utf8Path(Editor::FileName(name)));
    (void)ParseFilter(source,false);
    Draft.document=Editor::Document::Parse(source); Draft.loadedSource=source;
    Draft.name=Draft.loadedName=std::move(name); Draft.dirty=false; Draft.offset=0; Draft.page=EditorPage::Home;
    Draft.initialized=true;
    EditorRuleScroll=EditorKindScroll=EditorProfileScroll=0;
}
bool SavedDraftCanBeDeleted() noexcept {
    try {
        if(Draft.loadedName.empty() || Editor::FileName(Draft.loadedName)!=Draft.loadedName)return false;
        const auto attributes=GetFileAttributesW((FilterStore.folder/Editor::Utf8Path(Draft.loadedName)).c_str());
        return attributes!=INVALID_FILE_ATTRIBUTES && !(attributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
    } catch(...) {return false;}
}
std::string ComparisonDisplay(std::string value) {
    value=Editor::Trim(value);
    const auto range=value.find("..");if(range!=value.npos)return EditorText("CLFBetween")+" "+value.substr(0,range)+" "+EditorText("CLFAnd")+" "+value.substr(range+2);
    for(const auto comparison:Comparisons)if(value.starts_with(comparison))
        return ComparisonTitle(comparison)+" "+Editor::Trim(std::string_view(value).substr(comparison.size()));
    return value;
}
std::string SoundTitle(const std::string& id) {
    if(id.empty())return EditorText("CLFNone");
    for(const auto& item:DropSounds::Builtins)if(item.id==id)return EditorText(std::string(item.key).c_str());
    return id.starts_with("file:")?id.substr(5):id;
}
void RefreshSoundChoices() {
    DropSounds::Refresh();EditorSoundChoices={{"",EditorText("CLFNone")}};
    for(const auto& item:DropSounds::Builtins)EditorSoundChoices.push_back({std::string(item.id),SoundTitle(std::string(item.id))});
    const auto files=DropSounds::CustomChoices();EditorSoundChoices.insert(EditorSoundChoices.end(),files.begin(),files.end());
    const auto id=EditorInputText("Value");
    if(std::none_of(EditorSoundChoices.begin(),EditorSoundChoices.end(),[&](const auto& choice){return choice.id==id;}))
        EditorSoundChoices.push_back({id,SoundTitle(id)+" ("+EditorText("CLFSoundUnavailable")+")",false});
}
std::string FieldDisplay(const Editor::Field& field) {
    if(field.key=="sound")return SoundTitle(Editor::Unquote(field.value));
    const bool comparison=field.key.starts_with("property.") || field.key.starts_with("stat.")
        || field.key=="player_level" || field.key=="gold_amount";
    auto value=field.value;
    if(value.starts_with('['))value=ArrayDisplay(value);
    else if(value.starts_with('{') && value.ends_with('}')) {
        std::string result;
        std::size_t selectedCount{};std::string required="1";
        if(field.key.starts_with("property."))for(const auto& part:SplitValues(std::string_view(value).substr(1,value.size()-2))) {
            const auto entry=Editor::ReadField(part);if(entry.key=="params")selectedCount=SplitValues(ArrayDisplay(entry.value)).size();
            else if(entry.key=="min_matches")required=entry.value;
        }
        for(const auto& part:SplitValues(std::string_view(value).substr(1,value.size()-2))) {
            const auto entry=Editor::ReadField(part);
            if(field.key.starts_with("property.") && entry.key=="min_matches")continue;
            if(!result.empty())result+=" | ";
            if(entry.key=="value")result+=comparison?ComparisonDisplay(Editor::Unquote(entry.value)):Editor::Unquote(entry.value);
            else result+=(entry.key=="params"?EditorText("Parameters"):entry.key=="min_matches"?EditorText("MinMatches"):entry.key)+": "
                +(entry.value.starts_with('[')?ArrayDisplay(entry.value):Editor::Unquote(entry.value));
        }
        if(field.key.starts_with("property.") && selectedCount>1) {
            auto title=EditorText(required=="1"?"CLFAnySelected":required==std::to_string(selectedCount)?"CLFAllSelected":"CLFSelectedCustom");
            if(const auto at=title.find("{count}");at!=title.npos)title.replace(at,7,required);result+=" | "+title;
        }
        value=std::move(result);
    } else {value=Editor::Unquote(value);if(comparison && field.op=="=")value=ComparisonDisplay(std::move(value));}
    if(field.op!="=")value=(comparison?ComparisonTitle(field.op):field.op)+" "+value;
    // Values can contain line breaks; a row stays one line and the form keeps
    // the complete original value for editing.
    std::replace(value.begin(),value.end(),'\n',' ');std::replace(value.begin(),value.end(),'\r',' ');
    return value;
}
void BuildRuleRows(std::optional<std::size_t> onlyRule={},bool expanded=false) {
    EditorLabel("MoveUp",EditorText("MoveUp"));EditorLabel("MoveDown",EditorText("MoveDown"));
    EditorLabel("RuleEnabledHint",EditorText("CLFRuleEnabledHint"));
    const auto indexNames=ReadRuleIndexNames(Draft.document);
    const auto propertyNames=RulePropertyNames(Draft.document);FriendlyBonusNames friendlyBonuses;const auto statDescriptions=StatDescriptions();
    EditorLabel("CollapseRule",EditorText("CLFCollapseRule"));EditorLabel("ExpandRule",EditorText("CLFExpandRule"));
    EditorLabel("MoveBonusUp",EditorText("CLFMoveBonusUp"));EditorLabel("MoveBonusDown",EditorText("CLFMoveBonusDown"));
    for(std::size_t i=0;i<Draft.document.rules.size();++i) {
        if(onlyRule && i!=*onlyRule)continue;
        const auto& rule=Draft.document.rules[i];const auto prefix=std::to_string(i);
        const auto firstRow=EditorRows.size();
        const auto groups=ReadEditorBonusGroups(rule);
        std::vector<std::size_t> orderedBonuses;
        for(const auto& group:groups)orderedBonuses.insert(orderedBonuses.end(),group.begin(),group.end());
        const auto find=[&](std::string_view key)->const Editor::Field* {for(const auto& field:rule.fields)if(field.key==key)return &field;return nullptr;};
        const auto* codes=find("codes");const bool goldCodes=codes && HasGoldCode(ArrayDisplay(codes->value));
        const auto* enabled=find("enabled");const bool ruleEnabled=!enabled || Editor::Trim(enabled->value)!="false";
        const auto* folded=find("collapsed");const bool collapsed=folded && Editor::Trim(folded->value)=="true";
        const auto* comment=find("comment");const auto note=comment?CommentText(Editor::Unquote(comment->value)):std::string{};
        const auto title=EditorText("Rule")+" "+std::to_string(i+1)+(ruleEnabled?"":" ("+EditorText("CLFDisabled")+")");
        EditorRows.push_back({"O:"+prefix,title,EditorText("RuleOptions"),title+" - "+EditorText("RuleOptions"),true});
        EditorRows.back().ruleIndex=i;EditorRows.back().canMoveUp=i>0;EditorRows.back().canMoveDown=i+1<Draft.document.rules.size();
        EditorRows.back().ruleEnabled=ruleEnabled;
        EditorRows.back().ruleCollapsed=collapsed;
        if(comment) {
            const auto index=static_cast<std::size_t>(comment-rule.fields.data());
            EditorRows.push_back({"F:"+prefix+":"+std::to_string(index),FieldTitle("comment"),note,note,false});
            EditorRows.back().comment=Editor::Unquote(comment->value);
        }
        if(!collapsed || expanded) {
        for(const bool action:{false,true}) {
            bool heading=!action && comment;
            for(int stage=0;stage<(action?1:2);++stage) {
            const auto indices=!action && stage==1?orderedBonuses:rule.Editable();
            for(const auto index:indices) {
                const auto& field=rule.fields[index];
                const bool bonus=field.key.starts_with("property.") || field.key.starts_with("stat.");
                if(!action && bonus!=(stage==1))continue;
                if(field.key=="exclude_towns" && find("exclude_areas"))continue;
                if((field.key=="background" || field.key=="label_animation" || field.key=="background_animation") && (find("label") || find("border")))continue;
                if((field.key=="item_color" && find("notify")) || (field.key=="border" && find("label")) || (field.key=="gold_amount" && goldCodes))continue;
                if(IsAction(field.key)!=action)continue;
                if(!heading) {EditorRows.push_back({"",EditorText(action?"Actions":"Conditions"),"","",true});heading=true;}
                auto value=field.key=="index"?IndexFieldDisplay(field,rule,indexNames):field.key=="exclude_areas" || field.key=="exclude_towns"?AreaRuleSummary(rule):FieldDisplay(field);
                const auto companion=field.key=="notify"?"item_color":field.key=="label"?"border":field.key=="codes" && goldCodes?"gold_amount":"";
                if(*companion)if(const auto* extra=find(companion))value+=" | "+FieldTitle(companion)+": "+FieldDisplay(*extra);
                if(field.key=="label" || field.key=="border")for(const auto key:{"background","label_animation","background_animation"})if(const auto* extra=find(key))value+=" | "+FieldTitle(key)+": "+FieldDisplay(*extra);
                std::replace(value.begin(),value.end(),'\n',' ');std::replace(value.begin(),value.end(),'\r',' ');
                auto key=FieldTitle(field.key);auto tooltip=key+": "+value;
                if(field.key.starts_with("property."))if(const auto found=propertyNames.find(CanonicalDefinition("property",PropertyName(field.key)));found!=propertyNames.end()) {
                    key=found->second;tooltip=key+" ("+PropertyName(field.key)+"): "+value;
                }
                if(bonus) {
                    if(field.key.starts_with("stat.")) {
                        const auto name=CanonicalDefinition("stat",PropertyName(field.key));
                        if(const auto found=statDescriptions.find(name);found!=statDescriptions.end() && !found->second.empty())key=found->second;
                    }
                    const auto friendly=friendlyBonuses.Describe(field);
                    if(!friendly.first.empty()) {key=friendly.first;value=ComparisonDisplay(friendly.second);}
                    tooltip=key+" ("+PropertyName(field.key)+"): "+value;
                }
                EditorRows.push_back({"F:"+prefix+":"+std::to_string(index),key,value,tooltip,false,
                    IsBoolean(field.key)?std::optional<bool>(Editor::Trim(field.value)=="true"):std::nullopt});
                if(bonus) {
                    auto& row=EditorRows.back();row.bonus=true;
                    const auto position=std::find(orderedBonuses.begin(),orderedBonuses.end(),index);
                    if(position!=orderedBonuses.begin())row.bonusUp="u:"+prefix+":"+std::to_string(index);
                    if(position+1!=orderedBonuses.end())row.bonusDown="d:"+prefix+":"+std::to_string(index);
                    for(const auto& group:groups)if(const auto found=std::find(group.begin(),group.end(),index);found!=group.end()) {
                        row.bonusLinked=found!=group.begin();row.bonusGrouped=group.size()>1;
                        row.bonusTop=index==group.front();row.bonusBottom=index==group.back();break;
                    }
                    if(index!=orderedBonuses.front())row.groupCommand="G:"+prefix+":"+std::to_string(index);
                }
            }
            }
        }
        EditorRows.push_back({"A:"+prefix,EditorText("AddField"),"",EditorText("AddField"),false});
        }
        for(auto row=firstRow;row<EditorRows.size();++row)EditorRows[row].ruleEnabled=ruleEnabled;
        if(!onlyRule && !Draft.ruleSearch.empty()) {
            std::string content=rule.Text();for(auto p=firstRow;p<EditorRows.size();++p)content+=' '+EditorRows[p].title+' '+EditorRows[p].value+' '+EditorRows[p].tooltip;
            if(!ItemPicker::Matches(ItemPicker::Fold(content),ItemPicker::Fold(Draft.ruleSearch))) {EditorRows.resize(firstRow);continue;}
        }
        if(!onlyRule && i+1<Draft.document.rules.size())EditorRows.push_back({"","","","",false});
    }
}
void RenderEditor() {
    const bool wasInlineBonus=EditorInlineBonus;
    EditorSoundForm=Draft.page==EditorPage::Form && Draft.kind=="sound";
    EditorAudioSettings=Draft.page==EditorPage::SoundSettings;
    EditorRevealSettings=Draft.page==EditorPage::RevealSettings;
    EditorRevealChoice=Draft.revealChoice;
    EditorRevealTitles={EditorText("CLFRevealControlsOnly"),EditorText("CLFRevealShift"),EditorText("CLFRevealCtrl")};
    EditorAudioShortcut=Draft.page==EditorPage::Home || EditorSoundForm;
    if(!EditorSoundForm && !EditorAudioSettings){DropSounds::Stop(false);}
#if !CLF_ENABLE_TEST_ITEM
    if(Draft.page==EditorPage::TestItems || Draft.page==EditorPage::TestResult)Draft.page=EditorPage::Rules;
#endif
    EditorPagedChoices=false;EditorChoicePageCount=1;EditorLeftButtonPointSize=Draft.page==EditorPage::Form?24:20;
    EditorFieldErrors=Draft.page==EditorPage::Form?Draft.fieldErrors:std::unordered_map<std::string,std::string>{};
    EditorRows.clear();EditorRulesVisible=Draft.page==EditorPage::Rules;EditorKindsVisible=Draft.page==EditorPage::Kinds;EditorProfilesVisible=Draft.page==EditorPage::Profiles;
    EditorRuleSummaryVisible=Draft.page==EditorPage::Options;
    EditorDeleteConfirm=Draft.page==EditorPage::ConfirmDelete;
    EditorTestVisible=CLF_ENABLE_TEST_ITEM && (Draft.page==EditorPage::TestItems || Draft.page==EditorPage::TestResult);
    EditorTestButtonVisible=CLF_ENABLE_TEST_ITEM && EditorRulesVisible;
    EditorAppearanceForm=Draft.page==EditorPage::Appearance;
    EditorAreasForm=Draft.page==EditorPage::Form && Draft.kind=="exclude_areas";
    EditorAreaTowns=Draft.excludeAreaTowns;
    EditorBooleanForm=Draft.page==EditorPage::Form && IsBoolean(Draft.kind);
    EditorSearchPicker=Draft.page==EditorPage::Areas || Draft.page==EditorPage::Catalog || Draft.page==EditorPage::Parameters || (Draft.page==EditorPage::Form && IsSearchChoiceField(Draft.kind) && !Draft.manualCodes);
    EditorItemPicker=EditorSearchPicker && IsSearchChoiceField(Draft.kind);
    EditorChoiceForm=Draft.page==EditorPage::Areas || Draft.page==EditorPage::Catalog || Draft.page==EditorPage::Parameters || (Draft.page==EditorPage::Form && HasChoices(Draft.kind) && Draft.kind!="exclude_areas" && !(IsSearchChoiceField(Draft.kind) && Draft.manualCodes));
    EditorTwoColumns=EditorSoundForm || EditorSearchPicker || (EditorChoiceForm && Draft.kind=="itype");
    EditorCombinedAction=Draft.page==EditorPage::Form && Draft.combinedAction;
    EditorCommentForm=Draft.page==EditorPage::Form && Draft.kind=="comment";
    EditorActionColorsVisible=EditorCombinedAction && Draft.kind=="label";
    EditorExamples.clear();EditorNamedParameters=false;EditorInlineBonus=false;EditorSeparateBonus=EditorPresenceSkill=false;
    EditorBonusRange=Draft.page==EditorPage::Form && (Draft.kind=="property" || Draft.kind=="stat") && Draft.comparison=="between";
    EditorParameterMatch=false;
    EditorHelpAvailable=Draft.page==EditorPage::Form && (Draft.combinedAction || Draft.kind=="property" || Draft.kind=="stat" || EditorCommentForm);
    EditorHelpOpen=EditorHelpAvailable && Draft.helpOpen;
    EditorActionColor=Draft.actionColor;
    EditorGoldControls=Draft.page==EditorPage::Form && Draft.kind=="codes" && EditorSearchPicker && HasGoldCode(EditorInputText("Value"));
    EditorChoiceScroll=EditorSoundForm || EditorChoiceForm && (EditorSearchPicker || EditorChoices.size()>10);
    EditorBooleanTitles={EditorText("False"),EditorText("True")};
    EditorLargeValue=Draft.page==EditorPage::Form && !EditorBooleanForm && !EditorChoiceForm
        && (Draft.kind=="codes" || Draft.kind=="exclude_codes" || Draft.kind=="index" || Draft.kind=="label" || Draft.kind=="notify" || Draft.kind=="comment");
    for(const auto name:EditorInputNames) {EditorVisible(name,false);EditorVisible(std::string(name)+"Label",false);}
    for(int i=0;i<4;++i)EditorButton("L"+std::to_string(i),"");
    for(int i=0;i<6;++i)EditorButton("B"+std::to_string(i),"");
    EditorButton("P0","");
    for(int i=0;i<4;++i) {
        const auto rect=EditorGeometry::List(i,Draft.page==EditorPage::Profiles);
        EditorRects["L"+std::to_string(i)]=rect;
    }
    for(int i=0;i<6;++i) {
        auto rect=EditorGeometry::Footer(i,TallEditorPanel(),EditorSearchPicker);
        if(EditorExpandedPanel())rect.y+=220;
        EditorRects["B"+std::to_string(i)]=rect;
    }
    EditorLabel("Heading",EditorText("Title")+(Draft.page==EditorPage::Form?" - "+EditorText(Draft.kind=="comment"?"CLFNotes":IsAction(Draft.kind)?"Actions":"Conditions"):std::string{}));
    EditorLabel("Status",Draft.error.empty()?EditorText("Active")+": "+DisplayFilterName(FilterStore.active):Draft.error);
    EditorLabel("Editing",EditorText("Editing")+": "+DisplayFilterName(Draft.name)+(Draft.dirty?" *":""));
    EditorLabel("AudioSettings",EditorText("CLFAudioSettings"));
    EditorLabel("Preview","");
    EditorLabel("PickerHelp","");
    EditorLabel("ConditionHint","");
    EditorLabel("GroupHint",EditorText("CLFGroupHint"));
    EditorLabel("GroupJoin",EditorText("CLFGroupJoin"));EditorLabel("GroupSplit",EditorText("CLFGroupSplit"));
    EditorLabel("GroupAnd",EditorText("CLFGroupAnd"));EditorLabel("GroupOr",EditorText("CLFGroupOr"));
    EditorLabel("TestItems",EditorText("CLFTestItem"));
    const auto button=[](int i,const char* key){EditorButton("B"+std::to_string(i),EditorText(key));};
    const auto list=[](int i,const std::string& label){EditorButton("L"+std::to_string(i),label);};
    const auto label=[](const char* widget,const char* key){EditorVisible(widget,true); EditorLabel(widget,EditorText(key));};
    switch(Draft.page) {
    case EditorPage::RevealSettings:
        EditorLabel("Heading",EditorText("Title")+" - "+EditorText("CLFRevealKey"));
        EditorLabel("Preview",EditorText(RevealHidden::ModifierAvailable.load()?"CLFRevealHelp":"CLFRevealUnavailable"));
        button(0,"CLFRevealSave");button(2,"Cancel");break;
    case EditorPage::SoundSettings:
        EditorLabel("Heading",EditorText("Title")+" - "+EditorText("CLFAudioSettings"));
        list(0,EditorText("CLFVolumeDown"));list(1,EditorText("CLFVolumeUp"));list(2,EditorText("CLFSoundPlay"));
        label("VolumeLabel","CLFMasterVolume");EditorVisible("Volume",true);
        EditorLabel("Preview",EditorText("CLFVolumeHelp"));
        button(0,"CLFSaveVolume");button(2,"Cancel");break;
    case EditorPage::Home:
        EditorButton("P0",EditorText("SelectFilter"));
        list(1,EditorText("Rules")+" ("+std::to_string(Draft.document.rules.size())+")");
        if(SavedDraftCanBeDeleted())list(2,EditorText("CLFDeleteFilter"));
        EditorVisible("Name",true); label("NameLabel","FilterName"); EditorSetInput("Name",DisplayFilterName(Draft.name));
        EditorVisible("Description",true);label("DescriptionLabel","CLFFilterDescription");EditorSetInput("Description",Draft.document.Description());
        EditorLabel("Preview",EditorText("HomeHelp"));
        button(0,"NewFilter"); button(1,"SaveApply"); button(2,"Close");button(3,"CLFRevealKey");break;
    case EditorPage::Profiles:
        for(std::size_t i=0;i<Draft.profiles.size();++i) {
            const auto shown=DisplayFilterName(Draft.profiles[i]);
            EditorRows.push_back({"G:"+std::to_string(i),shown,"",shown,false});
        }
        button(2,"Back");break;
    case EditorPage::Rules:
        EditorVisible("Search",true);label("SearchLabel","CLFSearchRules");EditorSetInput("Search",Draft.ruleSearch);
        button(4,"CLFSearch");button(5,"CLFClearSearch");EditorRects["B4"]={624,196,416,64};EditorRects["B5"]={1064,196,416,64};
        BuildRuleRows();button(0,"AddRule");button(1,"SaveApply");button(2,"Back");break;
    case EditorPage::TestItems:case EditorPage::TestResult:
#if CLF_ENABLE_TEST_ITEM
        BuildTestItemRows();button(0,"CLFTestRefresh");button(2,"Back");
        if(Draft.page==EditorPage::TestResult)button(1,"CLFTestItemList");
#endif
        break;
    case EditorPage::Kinds:
        EditorLabel("ConditionHint",EditorText("CLFPropertyStatHint"));
        EditorRows.push_back({"",EditorText("CLFNotes"),"","",true});
        EditorRows.push_back({"K:19",FieldTitle("comment"),"",EditorText("CLFCommentHelp"),false});
        for(const bool action:{false,true}) {
            EditorRows.push_back({"",EditorText(action?"Actions":"Conditions"),"","",true});
            for(std::size_t i=0;i<FieldKinds.size();++i)if(IsAction(FieldKinds[i])==action && FieldKinds[i]!="comment" && FieldKinds[i]!="item_color" && FieldKinds[i]!="border" && FieldKinds[i]!="gold_amount") {
                const auto title=FieldKinds[i]=="index"?EditorText("CLFIndexSpecific"):FieldTitle(FieldKinds[i]);
                EditorRows.push_back({"K:"+std::to_string(i),title,"",title,false});
            }
        }
        button(2,"Back");break;
    case EditorPage::Catalog:
    case EditorPage::Areas:
    case EditorPage::Parameters:
    case EditorPage::Form: {
        if(EditorSoundForm) {
            list(0,FieldTitle("sound"));list(1,EditorText("CLFSoundRefresh"));
            list(2,EditorText("CLFSoundPlay"));list(3,EditorText("CLFClearSearch"));
            label("SearchLabel","CLFSearch");EditorVisible("Search",true);
            button(4,"CLFSearch");EditorRects["B4"]={1064,196,416,64};
            button(0,"KeepField");button(1,"Cancel");button(2,"RemoveField");
            EditorLabel("Preview",EditorText("CLFSelected")+": "+SoundTitle(EditorInputText("Value"))+"\n"+EditorText("CLFSoundCompactHelp"));
            for(const bool custom:{false,true}) {
                bool heading=false;
                for(std::size_t i=0;i<EditorSoundChoices.size();++i) {
                    const auto& choice=EditorSoundChoices[i];
                    if(choice.id.starts_with("file:")!=custom || !ItemPicker::Matches(ItemPicker::Fold(choice.title+" "+choice.id),EditorAppliedSearch))continue;
                    if(!heading) {EditorRows.push_back({"",EditorText(custom?"CLFSoundCustom":"CLFSoundBuiltin"),"","",true});heading=true;}
                    EditorRows.push_back({"SoundChoice:"+std::to_string(i),choice.title,"",choice.title,false,choice.id==EditorInputText("Value"),true});
                }
            }
            if(EditorRows.empty())EditorRows.push_back({"",EditorText("CLFNoItems"),"","",true});
            break;
        }
        const bool areaPicker=Draft.page==EditorPage::Areas;
        const bool parameterPicker=Draft.page==EditorPage::Parameters;
        const bool catalog=Draft.page==EditorPage::Catalog || parameterPicker || areaPicker;
        std::size_t itemResultCount{};
        const bool indexPicker=Draft.kind=="index" && EditorSearchPicker;
        const bool pagedCatalog=indexPicker || parameterPicker;
        const bool indexPrompt=indexPicker && EditorAppliedSearch.empty() && !EditorSelectedOnly;
        const bool stat=Draft.kind=="property"||Draft.kind=="stat";
        EditorPresenceSkill=stat && !catalog && PresenceSkillProperty();
        if(EditorPresenceSkill) {Draft.comparison=">=";EditorSetInput("Value","1");EditorSetInput("Max","");EditorBonusRange=false;}
        const bool comparison=(stat && !EditorPresenceSkill)||Draft.kind=="player_level"||Draft.kind=="gold_amount";
        list(0,FieldTitle(Draft.kind));
        if(comparison && !catalog)list(1,ComparisonTitle(Draft.comparison));
        if(stat && !catalog) {
            list(3,EditorText("CLFBrowse"));
            const auto spec=PropertyParameters();
            if(spec.kind!=ParameterKind::None)list(2,EditorText(SeparateBonusPicker()?ParameterTitle(spec.kind):"CLFSearch"));
            else if(Draft.kind=="stat")list(2,EditorText("ClearParameters"));
        }
        label("ValueLabel",EditorChoiceForm?(MultipleChoices(Draft.kind)?"CLFChooseMany":"CLFChooseOne"):"Value");
        if(Draft.kind=="comment") {label("ValueLabel","Field_comment");EditorLabel("Preview",EditorText("CLFCommentHelp"));}
        if(EditorCommentForm) {
            EditorLabel("HelpToggle",EditorText("CLFExamples"));EditorLabel("HelpHeading",EditorText("CLFExamples"));
            EditorLabel("ExamplesIntro",EditorText("CLFCommentHelp"));EditorLabel("ExamplesColorsHeading",EditorText("CLFColorTags"));
            for(const auto& source:{"{gold}"+EditorText("Rule")+" 1{default}","{blue}"+FieldTitle("comment")+"{default}","[{red}"+EditorText("Conditions")+"] {green}"+EditorText("Actions")})
                EditorExamples.push_back({source,CommentFormat(source)});
        }
        EditorVisible("Value",!EditorAreasForm && !EditorBooleanForm && !EditorChoiceForm && !EditorPresenceSkill && !EditorSoundForm);
        if(EditorAreasForm) {
            EditorVisible("ValueLabel",false);list(2,EditorText("CLFChooseAreas"));
            EditorLabel("AreaTowns",EditorText("CLFTowns"));EditorLabel("AreaSummary",AreaSelectionSummary(EditorInputText("Value")));
            EditorLabel("Preview",EditorText("CLFAreasHelp"));
        }
        if(EditorPresenceSkill)EditorVisible("ValueLabel",false);
        if(EditorChoiceForm)EditorLabel("Heading",EditorText("Title")+" - "+FieldTitle(Draft.kind));
        if(parameterPicker)EditorLabel("Heading",EditorText("Title")+" - "+EditorText(ParameterTitle(Draft.parameterKind)));
        if(EditorChoiceScroll) {
            EditorButton("L0","");EditorVisible("ValueLabel",false);
            std::string previousGroup;
            std::array<std::optional<std::size_t>,2> potionPair{};
            std::array<std::optional<std::size_t>,3> tierFamily{};
            std::string previousFamily;
            bool potionGrid=false;
            const auto addChoice=[&](std::size_t i,int columns=2) {const auto& choice=EditorChoices[i];
                EditorRows.push_back({"V:"+std::to_string(i),choice.title,"",choice.title,false,choice.checked,true,false,columns});};
            const auto flushTierFamily=[&] {
                if(std::none_of(tierFamily.begin(),tierFamily.end(),[](const auto& cell){return cell.has_value();}))return;
                // Empty/filtered variants reserve an inert cell so a tier never
                // moves to another column during Search or Selected Only.
                for(const auto& cell:tierFamily)if(cell)addChoice(*cell,3);else EditorRows.push_back({"","","","",false,{},true,false,3});
                tierFamily={};previousFamily.clear();
            };
            const auto flushPotionPair=[&] {
                if(!potionPair[0] && !potionPair[1])return;
                for(const auto& cell:potionPair)if(cell)addChoice(*cell);else EditorRows.push_back({"","","","",false,{},true});
                potionPair={};
            };
            int potionRank=-1;
            std::vector<std::size_t> matches;
            for(std::size_t i=0;i<EditorChoices.size();++i) {
                const auto& choice=EditorChoices[i];
                if(EditorSearchPicker && ((!choice.checked && EditorSelectedOnly) || !ItemPicker::Matches(choice.search,EditorAppliedSearch)))continue;
                if(!indexPrompt)matches.push_back(i);
            }
            itemResultCount=matches.size();
            if(pagedCatalog)EditorChoicePageCount=std::max<std::size_t>(1,(matches.size()+EditorIndexPageSize-1)/EditorIndexPageSize);
            EditorChoicePage=std::min(EditorChoicePage,EditorChoicePageCount-1);
            EditorPagedChoices=EditorChoicePageCount>1;
            const auto first=pagedCatalog?EditorChoicePage*EditorIndexPageSize:0;
            const auto end=pagedCatalog?std::min(matches.size(),first+EditorIndexPageSize):matches.size();
            const bool tierColumns=IsCodeField(Draft.kind) && EditorSearchPicker
                && std::any_of(matches.begin(),matches.end(),[](const auto i){return !EditorChoices[i].tierFamily.empty();});
            if(tierColumns)EditorRows.push_back({"",EditorText("CLFTier_normal"),EditorText("CLFTier_exceptional"),EditorText("CLFTier_elite"),true,{},false,false,3,true});
            for(auto position=first;position<end;++position) {
                const auto i=matches[position];const auto& choice=EditorChoices[i];
                if(EditorTwoColumns) {
                    const auto group=ChoiceGroupTitle(choice);
                    if(previousGroup!=group) {
                        flushTierFamily();flushPotionPair();potionGrid=false;potionRank=-1;
                        EditorRows.push_back({"",group,"","",true});previousGroup=group;
                    }
                }
                if(tierColumns && !choice.tierFamily.empty()) {
                    if(previousFamily!=choice.tierFamily || tierFamily[choice.tier].has_value())flushTierFamily();
                    previousFamily=choice.tierFamily;tierFamily[choice.tier]=i;continue;
                }
                flushTierFamily();
                if(EditorSearchPicker && choice.group==ItemPicker::Group::Potions) {
                    if(choice.potionColumn>=0) {
                        if(potionRank!=choice.potionRank)flushPotionPair();
                        potionRank=choice.potionRank;potionPair[choice.potionColumn]=i;potionGrid=true;continue;
                    }
                    if(potionGrid) {flushPotionPair();EditorRows.push_back({"","","","",false,{},false,true});potionGrid=false;}
                }
                addChoice(i);
            }
            flushTierFamily();flushPotionPair();
        }
        if(IsSearchChoiceField(Draft.kind))button(3,EditorSearchPicker?"CLFManualEntry":Draft.kind=="index"?"CLFValuePicker":"CLFItemPicker");
        if(catalog)button(3,"CLFManualEntry");
        if(EditorSearchPicker) {
            if(Draft.kind=="index")EditorLabel("PickerHelp",EditorText("CLFIndexHelp"));
            label("SearchLabel","CLFSearch");EditorVisible("Search",true);
            button(4,"CLFSearch");button(5,"CLFClearSearch");
            EditorRects["B4"]={1000,196,416,64};EditorRects["B5"]={1440,196,416,64};
            std::unordered_set<std::string> selected;
            for(const auto& choice:EditorChoices)if(choice.checked)selected.insert(choice.value);
            EditorLabel("SelectedOnly",EditorText("CLFSelectedOnly"));
            EditorLabel("SearchResults",EditorText("CLFResults")+": "+std::to_string(itemResultCount)+" / "+std::to_string(EditorChoices.size())
                +"    "+EditorText("CLFSelected")+": "+std::to_string(selected.size())
                +(EditorPagedChoices?"    "+EditorText("CLFPage")+" "+std::to_string(EditorChoicePage+1)+" / "+std::to_string(EditorChoicePageCount):std::string{}));
            EditorLabel("PreviousPage",EditorText("CLFPreviousPage"));EditorLabel("NextPage",EditorText("CLFNextPage"));
            if(!EditorItemDataAvailable)EditorLabel("SearchResults",EditorText("CLFCatalogMissing"));
            if(EditorRows.empty())EditorRows.push_back({"",EditorText(indexPrompt?"CLFIndexSearchPrompt":"CLFNoItems"),"","",true});
        }
        if(stat && !catalog) {
            label("CodeLabel","PropertyCode");EditorVisible("Code",true);
            if(EditorBonusRange) {label("ValueLabel","CLFRangeMin");label("MaxLabel","CLFRangeMax");EditorVisible("Max",true);}
            const auto spec=PropertyParameters();
            const bool named=spec.kind!=ParameterKind::None && !Draft.manualParameters;
            const auto prop=AvailableProperties.find(CanonicalDefinition("property",EditorInputText("Code")));
            const bool takesParams=Draft.kind=="stat" || (prop!=AvailableProperties.end() && std::any_of(prop->second.begin(),prop->second.end(),[](const auto& entry){return entry.usesParameter;}));
            if(!takesParams && prop!=AvailableProperties.end() && !prop->second.empty()) {EditorSetInput("Params","");EditorSetInput("Count","1");}
            if(named && SeparateBonusPicker()) {
                EditorNamedParameters=EditorSeparateBonus=true;
                EditorLabel("ParameterNames",ParameterSummary(spec));EditorLabel("ParameterNamesLabel",EditorText(ParameterTitle(spec.kind)));
                EditorLabel("Preview",EditorText(EditorPresenceSkill?"CLFPresenceSkillHelp":"CLFSelectSkillHelp"));
            } else if(named) {
                EditorNamedParameters=EditorInlineBonus=true;PrepareInlineBonus(spec);
                label("SearchLabel",ParameterTitle(InlineBonusSpec.kind));EditorVisible("Search",true);
                EditorLabel("ParameterNamesLabel",EditorText(ParameterTitle(InlineBonusSpec.kind)));
                EditorLabel("InlineResults",EditorText("CLFResults")+": "+std::to_string(EditorInlineVisible.size())+
                    "    "+EditorText("CLFPage")+" "+std::to_string(EditorInlinePage+1)+" / "+std::to_string(EditorInlinePages));
                if(EditorInlineVisible.empty())EditorLabel("InlineResults",EditorText("CLFNoItems"));
                if(EditorInlinePage)button(3,"CLFPreviousPage");
                button(4,"CLFClearSearch");
                if(EditorInlinePage+1<EditorInlinePages)button(5,"CLFNextPage");
                EditorLabel("Preview",EditorText(SplitValues(EditorInputText("Params")).size()>1?"CLFLegacyBonusHelp":"CLFNamedParameterHelp"));
            } else if(takesParams) {label("ParamsLabel","Parameters");EditorVisible("Params",true);}
            // Legacy multiple parameters remain untouched until an explicit
            // single choice is selected. New fields accept one parameter only.
            EditorLabel("HelpToggle",EditorText("CLFFieldHelp"));
            EditorLabel("HelpHeading",EditorText("CLFFieldHelp"));
            EditorLabel("HelpBody",DefinitionHelp());
            if(Draft.kind=="stat" && !named)EditorLabel("Preview",EditorText("CLFStatAdvanced"));
        }
        if(EditorCombinedAction && Draft.kind=="label") {
            list(1,EditorText("CLFBackground"));list(2,EditorText("CLFTextAnimation"));list(3,EditorText("CLFBackgroundAnimation"));
        }
        if(EditorCombinedAction) {
            EditorLabel("AudioSettings",EditorText("CLFAudioSettings"));
    EditorLabel("Preview","");
            EditorLabel("HelpToggle",EditorText("CLFExamples"));
            EditorLabel("HelpHeading",EditorText("CLFExamples"));
            EditorLabel("HelpBody",EditorText(Draft.kind=="notify"?"CLFChatExamples":"CLFLabelExamples"));
            for(int i=1;i<=3;++i) {
                const auto source=EditorText(((Draft.kind=="notify"?"CLFChatExample":"CLFLabelExample")+std::to_string(i)).c_str());
                EditorExamples.push_back({source,ExampleResult(source,Draft.kind=="notify")});
            }
            EditorLabel("ExamplesIntro",EditorText("CLFTextAffixes"));EditorLabel("ExamplesColors",EditorText("CLFExamplesColors"));
            EditorLabel("ExamplesColorsHeading",EditorText("CLFColorTags"));
            EditorLabel("ActionColorLabel",EditorText(Draft.kind=="notify"?"CLFChatItemColor":"CLFBorderColor"));
            EditorLabel("ActionDefaultColor",EditorText(Draft.kind=="notify"?"CLFDefaultColor":"CLFNone"));
            for(std::size_t color=0;color<NamedColors.size();++color)EditorLabel("ActionColor"+std::to_string(color+1),EditorText(("CLFColor_"+std::string(NamedColors[color].name)).c_str()));
        }
        if(EditorGoldControls) {
            EditorVisible("Gold",true);label("GoldLabel","CLFOptionalGold");EditorLabel("GoldComparison",ComparisonTitle(Draft.goldComparison));
        }
        button(0,"KeepField");button(1,"Cancel");button(2,"RemoveField");
        if(catalog) {button(0,"CLFSelect");EditorButton("B2","");}
        if(parameterPicker || areaPicker)EditorButton("B3","");
        break;
    }
    case EditorPage::Appearance:
        EditorChoiceForm=true;EditorChoiceScroll=false;EditorTwoColumns=false;
        EditorLabel("Heading",EditorText(Draft.appearanceKind=="background"?"CLFBackground":Draft.appearanceKind=="background_animation"?"CLFBackgroundAnimation":"CLFTextAnimation"));
        label("ValueLabel","CLFChooseOne");button(0,"CLFSelect");button(1,"Cancel");break;
    case EditorPage::Options:
        BuildRuleRows(Draft.rule,true);
        if(!EditorRows.empty())EditorLabel("SummaryHeading",EditorRows.front().title);
        EditorRows.erase(std::remove_if(EditorRows.begin(),EditorRows.end(),[](const auto& row){return row.ruleIndex || row.command.starts_with("A:");}),EditorRows.end());
        if(EditorRows.empty())EditorRows.push_back({"",EditorText("CLFSummaryEmpty"),"","",true});
        EditorLabel("SummaryHint",EditorText("CLFSummaryHint"));
        list(0,EditorText("DuplicateRule"));list(1,EditorText("DeleteRule"));button(2,"Back");break;
    case EditorPage::ConfirmSwitch:
        EditorLabel("Preview",EditorText("DiscardHelp"));button(0,"Discard");button(1,"Cancel");break;
    case EditorPage::ConfirmOverwrite:
        EditorLabel("Preview",EditorText("OverwriteHelp"));button(0,"Overwrite");button(1,"Cancel");break;
    case EditorPage::ConfirmDelete:
        EditorLabel("Preview",EditorText("CLFDeletePrompt")+"\n\n"+Draft.deleteName+"\n\n"+EditorText("CLFDeleteHelp"));
        button(0,"CLFDeleteFilter");button(1,"Cancel");break;
    }
    if(EditorInlineBonus && !wasInlineBonus)EditorWantedFocus="Search";
    if(EditorShown)PresentEditorLayout();
    SyncTextPreview(EditorShown && EditorTextPreview::ActivePage());
    SyncItemPreview(EditorShown && Draft.page==EditorPage::Form && (IsCodeField(Draft.kind) || Draft.kind=="index") && EditorSearchPicker);
}
void SaveDraft(bool overwrite) {
    CaptureEditorMetadata();
    auto name=Editor::FileName(Draft.page==EditorPage::Home?EditorInputText("Name"):Draft.name);
    auto source=Draft.document.Text();
    if(source.size()>64*1024)throw std::runtime_error("Filter exceeds the 64 KiB limit");
    ValidateEditorDocument(Draft.document,false);
    auto parsed=ParseFilter(source,true);
    const auto path=FilterStore.folder/Editor::Utf8Path(name);
    if(std::filesystem::exists(path)) {
        const auto current=Editor::ReadFile(path);
        if(!overwrite && (name!=Draft.loadedName || current!=Draft.loadedSource)) {
            Draft.pendingName=name;Draft.page=EditorPage::ConfirmOverwrite;return;
        }
    }
    // All writes succeed before the live rules change.
    FilterStore.Save(name,source);
    ApplyFilter(std::move(parsed));ActiveSource=source;
    Draft.name=Draft.loadedName=name;Draft.loadedSource=std::move(source);Draft.dirty=false;Draft.page=EditorPage::Home;
}
void BeginDeleteFilter() {
    if(!SavedDraftCanBeDeleted())throw std::runtime_error(EditorText("CLFDeleteUnavailable"));
    if(Editor::ReadFile(FilterStore.folder/Editor::Utf8Path(Draft.loadedName))!=Draft.loadedSource)
        throw std::runtime_error(EditorText("CLFDeleteChanged"));
    Draft.deleteName=Draft.loadedName;Draft.deleteSource=Draft.loadedSource;
    Draft.page=EditorPage::ConfirmDelete;
}
void DeleteConfirmedFilter() {
    if(Draft.deleteName.empty())throw std::runtime_error(EditorText("CLFDeleteUnavailable"));
    const auto same=[](std::string_view a,std::string_view b){return TypeNameKey(a)==TypeNameKey(b);};
    auto names=FilterStore.List();
    const auto current=std::find_if(names.begin(),names.end(),[&](const auto& name){return same(name,Draft.deleteName);});
    if(current!=names.end())std::rotate(names.begin(),std::next(current),names.end());
    const bool active=same(FilterStore.active,Draft.deleteName);
    // When deleting an inactive draft, prefer returning to the active filter.
    if(!active) {
        const auto selected=std::find_if(names.begin(),names.end(),[&](const auto& name){return same(name,FilterStore.active);});
        if(selected!=names.end())std::rotate(names.begin(),selected,names.end());
    }
    std::optional<Config> parsed;
    EditorDraft next;
    for(const auto& name:names) {
        if(same(name,Draft.deleteName))continue;
        try {
            auto source=Editor::ReadFile(FilterStore.folder/Editor::Utf8Path(name));
            auto config=ParseFilter(source,true);auto document=Editor::Document::Parse(source);
            next.document=std::move(document);next.name=next.loadedName=name;
            next.loadedSource=std::move(source);next.initialized=true;
            parsed.emplace(std::move(config));break;
        } catch(const std::exception&) { /* Skip unusable replacement files. */ }
    }
    if(!parsed)throw std::runtime_error(EditorText("CLFDeleteLast"));
    // Prepare allocations and the replacement rule set before touching files.
    auto activeSource=next.loadedSource;
    try {FilterStore.Delete(Draft.deleteName,Draft.deleteSource,next.loadedName,next.loadedSource);}
    catch(const Editor::DeleteFailure& error) {
        D2RL::LogErrorF(Context,"Custom Loot Filter deletion failed: %s",error.what());
        throw std::runtime_error(EditorText(error.key.c_str()));
    }
    if(active) {ApplyFilter(std::move(*parsed));ActiveSource=std::move(activeSource);}
    Draft=std::move(next);EditorRuleScroll=EditorKindScroll=EditorProfileScroll=EditorSummaryScroll=0;
}
void KeepField(bool remove) {
    if(Draft.kind=="sound" && EditorInputText("Value").empty())remove=true;
    if(!remove)ValidateEditorField();else Draft.fieldErrors.clear();
    auto document=Draft.document;
    if(Draft.kind=="exclude_areas") {SaveAreaField(document,remove);ValidateEditorDocument(document,true);Draft.document=std::move(document);Draft.dirty=true;Draft.page=EditorPage::Rules;return;}
    if(Draft.combinedAction) {
        SaveCombinedAction(document,remove);ValidateEditorDocument(document,true);
        Draft.document=std::move(document);Draft.dirty=true;Draft.offset=0;Draft.page=EditorPage::Rules;return;
    }
    Editor::Field replacement;
    replacement.key=Draft.kind; replacement.op="=";
    if(!remove) {
        const auto value=EditorInputText("Value");
        if(HasChoices(Draft.kind) && value.empty())throw std::runtime_error(EditorText("CLFChoiceRequired"));
        const bool stat=Draft.kind=="property"||Draft.kind=="stat";
        if(stat || Draft.kind=="player_level" || Draft.kind=="gold_amount") {
            if(stat)replacement.key=PropertyKey(Editor::Trim(EditorInputText("Code")),Draft.kind=="property");
            const auto params=stat?Editor::Trim(EditorInputText("Params")):std::string{};
            const bool range=stat && Draft.comparison=="between";
            const auto expression=range?value+".."+EditorInputText("Max"):Draft.comparison+" "+value;
            if(!params.empty())replacement.value="{ params = "+ArrayExpression(params,true)+", value = "+Editor::Quote(expression)+", min_matches = "+EditorInputText("Count")+" }";
            else if(range)replacement.value=Editor::Quote(expression);
            else if(stat && Draft.comparison!=">=") {replacement.op=Draft.comparison;replacement.value=value;}
            else replacement.value=Editor::Quote(Draft.comparison+" "+value);
        } else if(Draft.kind=="codes"||Draft.kind=="exclude_codes"||Draft.kind=="qualities")
            replacement.value=ArrayExpression(value,false);
        else if(Draft.kind=="sockets")replacement.value=ArrayExpression(value,true);
        else if(Draft.kind=="index")replacement.value=IndexExpression(value);
        else if(Draft.kind=="itype"||Draft.kind=="rarity")replacement.value=ArrayExpression(value,false,true);
        else if(Draft.kind=="ethereal"||Draft.kind=="runeword"||Draft.kind=="hide"||Draft.kind=="exclude_towns")replacement.value=Editor::Trim(value);
        else replacement.value=Editor::Quote(value);
    }
        auto& targetRule=document.rules.at(Draft.rule);
        auto groups=ReadEditorBonusGroups(targetRule);
        std::vector<std::size_t> oldBonuses;
        for(std::size_t i=0;i<targetRule.fields.size();++i)if(IsBonusField(targetRule.fields[i]))oldBonuses.push_back(i);
        // Track membership by bonus ordinal while a field is replaced/deleted.
        for(auto& group:groups)for(auto& index:group)index=std::find(oldBonuses.begin(),oldBonuses.end(),index)-oldBonuses.begin();
        const bool oldBonus=!Draft.newField && IsBonusField(targetRule.fields.at(Draft.field));
        const bool newBonus=!remove && IsBonusField(replacement);
        const auto bonusPosition=Draft.newField?oldBonuses.size():static_cast<std::size_t>(std::lower_bound(oldBonuses.begin(),oldBonuses.end(),Draft.field)-oldBonuses.begin());
        if(oldBonus && !newBonus)for(auto& group:groups) {
            std::erase(group,bonusPosition);for(auto& index:group)if(index>bonusPosition)--index;
        }
        else if(!oldBonus && newBonus)for(auto& group:groups)for(auto& index:group)if(index>=bonusPosition)++index;
        auto& fields=targetRule.fields;
        if(Draft.newField) {if(!remove)fields.push_back(std::move(replacement));}
        else if(remove)fields.erase(fields.begin()+Draft.field);
        else fields.at(Draft.field)=std::move(replacement);
        if(oldBonus || newBonus) {
            std::vector<std::size_t> bonuses;
            for(std::size_t i=0;i<fields.size();++i)if(IsBonusField(fields[i]))bonuses.push_back(i);
            for(auto& group:groups)for(auto& index:group)index=bonuses.at(index);
            WriteEditorBonusGroups(targetRule,groups);
        }
    if(Draft.kind=="codes")SaveGoldCompanion(document,remove);
    ValidateEditorDocument(document,true);
    Draft.document=std::move(document);Draft.dirty=true;Draft.offset=0;Draft.page=EditorPage::Rules;
    Draft.fieldErrors.clear();
}
unsigned ReadEditorVolume() {
    unsigned value{};const auto text=Editor::Trim(EditorInputText("Volume"));const auto parsed=std::from_chars(text.data(),text.data()+text.size(),value);
    if(parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size() || value>100)throw std::runtime_error(EditorText("CLFVolumeInvalid"));
    return value;
}
void EditorCommand(std::string_view command) {
    CaptureEditorMetadata();
    if(Draft.page==EditorPage::Home && command=="B3") {
        Draft.name=Editor::FileName(EditorInputText("Name"));
        const auto key=RevealHidden::ModifierKey.load();Draft.revealChoice=key==VK_SHIFT?1:key==VK_CONTROL?2:0;
        Draft.page=EditorPage::RevealSettings;return;
    }
    if(Draft.page==EditorPage::RevealSettings) {
        if(command=="RevealModifier:0")Draft.revealChoice=0;
        else if(command=="RevealModifier:1")Draft.revealChoice=1;
        else if(command=="RevealModifier:2")Draft.revealChoice=2;
        else if(command=="B0") {
            if(Draft.revealChoice && !RevealHidden::ModifierAvailable.load())throw std::runtime_error(EditorText("CLFRevealUnavailable"));
            const auto key=Draft.revealChoice==1?VK_SHIFT:Draft.revealChoice==2?VK_CONTROL:0;
            FilterStore.SaveRevealModifier(key==VK_SHIFT?"shift":key==VK_CONTROL?"ctrl":"none");
            RevealHidden::SetModifier(key);Draft.page=EditorPage::Home;
        } else if(command=="B2")Draft.page=EditorPage::Home;
        return;
    }
    if(command=="AudioSettings" && (Draft.page==EditorPage::Home || (Draft.page==EditorPage::Form && Draft.kind=="sound"))) {
        if(Draft.page==EditorPage::Home)Draft.name=Editor::FileName(EditorInputText("Name"));
        Draft.audioReturn=Draft.page;Draft.audioPreviewCue=Draft.page==EditorPage::Form && !EditorInputText("Value").empty()?EditorInputText("Value"):"chime";
        DropSounds::Stop(false);EditorSetInput("Volume",std::to_string(DropSounds::Volume()));Draft.page=EditorPage::SoundSettings;EditorWantedFocus="Volume";return;
    }
    if(Draft.page==EditorPage::SoundSettings) {
        if(command=="L0" || command=="L1") {
            const auto value=ReadEditorVolume();EditorSetInput("Volume",std::to_string(command=="L0"?(value>10?value-10:0):std::min(value+10,100u)));
        } else if(command=="L2") {
            if(!DropSounds::Play(Draft.audioPreviewCue,0,true,ReadEditorVolume()))throw std::runtime_error(EditorText("CLFSoundFailed"));
        } else if(command=="B0") {
            const auto value=ReadEditorVolume();FilterStore.SaveSoundVolume(value);DropSounds::SetVolume(value);DropSounds::Stop(false);Draft.page=Draft.audioReturn;
        } else if(command=="B2") {DropSounds::Stop(false);Draft.page=Draft.audioReturn;}
        return;
    }
    if(Draft.page==EditorPage::Form && Draft.kind=="sound") {
        if(command=="SoundToggle")return; // Old dropdown messages cannot reopen a popup.
        if(command=="L1") {RefreshSoundChoices();EditorValueScroll=0;return;}
        if(command=="B4" || command=="L3") {
            if(command=="L3")EditorSetInput("Search","");
            EditorAppliedSearch=ItemPicker::Fold(EditorInputText("Search"));EditorValueScroll=0;return;
        }
        if(command.starts_with("SoundChoice:")) {
            const auto part=command.substr(12);std::size_t index{};const auto parsed=std::from_chars(part.data(),part.data()+part.size(),index);
            if(parsed.ec==std::errc{} && parsed.ptr==part.data()+part.size() && index<EditorSoundChoices.size()) {
                DropSounds::Stop(false);EditorSetInput("Value",EditorSoundChoices[index].id);
            }return;
        }
        if(command=="SoundPreview" || command=="L2") {
            const auto id=EditorInputText("Value");if(id.empty())DropSounds::Stop(false);
            else if(!DropSounds::Play(id,0,true))throw std::runtime_error(EditorText("CLFSoundFailed"));
            return;
        }
    }
    if(Draft.page==EditorPage::Rules && (command=="B4" || command=="B5")) {Draft.ruleSearch=command=="B4"?EditorInputText("Search"):"";EditorRuleScroll=0;return;}
    if(command.starts_with("Starter:"))return;
#if !CLF_ENABLE_TEST_ITEM
    if(command=="TestItems" || command.starts_with("J:"))return;
    if(Draft.page==EditorPage::TestItems || Draft.page==EditorPage::TestResult) {Draft.page=EditorPage::Rules;return;}
#endif
    if(command=="ParameterMatch")return;
    if(Draft.page==EditorPage::Appearance) {
        if(command.starts_with("V:")) {int i{};if(ParseNumber(command.substr(2),i) && i>=0 && static_cast<std::size_t>(i)<EditorChoices.size())for(std::size_t p=0;p<EditorChoices.size();++p)EditorChoices[p].checked=p==i;}
        else if(command=="B0") {for(const auto& choice:EditorChoices)if(choice.checked) {if(Draft.appearanceKind=="background")Draft.actionBackground=choice.value;else if(Draft.appearanceKind=="background_animation")Draft.actionBackgroundAnimation=choice.value;else Draft.actionAnimation=choice.value;break;}Draft.page=EditorPage::Form;}
        else if(command=="B1")Draft.page=EditorPage::Form;
        return;
    }
    if(Draft.page==EditorPage::Form && Draft.kind=="label" && (command=="L1" || command=="L2" || command=="L3")) {
        Draft.appearanceKind=command=="L1"?"background":command=="L3"?"background_animation":"animation";EditorChoices.clear();
        const auto selected=command=="L1"?Draft.actionBackground:command=="L3"?Draft.actionBackgroundAnimation:Draft.actionAnimation;
        const auto add=[&](std::string value,std::string title){EditorChoices.push_back({value,title,value==selected});};
        add("",EditorText("CLFNone"));
        if(command=="L1") {add("black",EditorText("CLFBlack"));for(const auto& c:NamedColors)add(std::string(c.name),EditorText(("CLFColor_"+std::string(c.name)).c_str()));}
        else for(const auto name:{"rainbow","pulse","flash","rainbow_pulse","rainbow_sweep"})add(name,EditorText(("CLFAnimation_"+std::string(name)).c_str()));
        Draft.page=EditorPage::Appearance;return;
    }
    if(Draft.page==EditorPage::Form && Draft.kind=="exclude_areas") {
        if(command=="AreaTowns") {Draft.excludeAreaTowns=!Draft.excludeAreaTowns;return;}
        if(command=="L2") {
            Draft.originalAreas=EditorInputText("Value");PrepareChoices("exclude_areas",ArrayExpression(Draft.originalAreas,true));
            EditorAppliedSearch.clear();EditorSetInput("Search","");EditorSelectedOnly=EditorSelectedOnlyAutomatic=false;
            Draft.page=EditorPage::Areas;EditorWantedFocus="Search";return;
        }
    }
    if(Draft.page==EditorPage::Form && EditorInlineBonus) {
        if(command=="L2" || command=="B4") {
            if(command=="B4")EditorSetInput("Search","");
            EditorAppliedSearch=ItemPicker::Fold(EditorInputText("Search"));EditorInlinePage=0;return;
        }
        if(command=="B3" || command=="B5") {
            if(command=="B3" && EditorInlinePage)--EditorInlinePage;
            if(command=="B5" && EditorInlinePage+1<EditorInlinePages)++EditorInlinePage;return;
        }
        if(command.starts_with("V:")) {
            std::size_t index{};const auto value=command.substr(2);const auto parsed=std::from_chars(value.data(),value.data()+value.size(),index);
            if(parsed.ec==std::errc{} && parsed.ptr==value.data()+value.size() &&
                std::find(EditorInlineVisible.begin()+std::min(EditorInlinePage*6,EditorInlineVisible.size()),
                    EditorInlineVisible.begin()+std::min((EditorInlinePage+1)*6,EditorInlineVisible.size()),index)!=EditorInlineVisible.begin()+std::min((EditorInlinePage+1)*6,EditorInlineVisible.size()))SelectInlineBonus(index);
            return;
        }
    }
#if CLF_ENABLE_TEST_ITEM
    if(Draft.page==EditorPage::Rules && command=="TestItems") {RequestEditorTest();return;}
    if(Draft.page==EditorPage::TestItems || Draft.page==EditorPage::TestResult) {
        if(command=="B0")RequestEditorTest();
        else if(command=="B1" && Draft.page==EditorPage::TestResult) {CancelEditorTest();EditorTestReport.reset();Draft.page=EditorPage::TestItems;}
        else if(command=="B2") {CancelEditorTest();Draft.page=EditorPage::Rules;}
        else if(command.starts_with("J:")) {
            const auto value=command.substr(2);std::size_t index{};
            const auto parsed=std::from_chars(value.data(),value.data()+value.size(),index);
            if(parsed.ec==std::errc{} && parsed.ptr==value.data()+value.size() && index<EditorTestItems.size())RequestEditorTest(EditorTestItems[index]);
        }
        return;
    }
#endif
    if(command=="Help" && Draft.page==EditorPage::Form && (Draft.combinedAction || Draft.kind=="property" || Draft.kind=="stat" || Draft.kind=="comment")) {Draft.helpOpen=!Draft.helpOpen;return;}
    if(Draft.page==EditorPage::Form && Draft.combinedAction && Draft.kind=="label" && command.starts_with("C:")) {
        std::size_t index{};const auto value=command.substr(2);const auto parsed=std::from_chars(value.data(),value.data()+value.size(),index);
        if(parsed.ec==std::errc{} && parsed.ptr==value.data()+value.size() && index<=NamedColors.size())Draft.actionColor=index?std::string(NamedColors[index-1].name):std::string{};
        return;
    }
    if(Draft.page==EditorPage::Form && Draft.kind=="codes" && command=="GoldCompare") {
        const auto found=std::find(Comparisons.begin(),Comparisons.end(),Draft.goldComparison);Draft.goldComparison=Comparisons[(found-Comparisons.begin()+1)%Comparisons.size()];return;
    }
    if(EditorPagedChoices && (command=="PagePrevious" || command=="PageNext")) {
        if(command=="PagePrevious" && EditorChoicePage)--EditorChoicePage;
        if(command=="PageNext" && EditorChoicePage+1<EditorChoicePageCount)++EditorChoicePage;
        EditorValueScroll=0;return;
    }
    if(EditorSearchPicker && (command=="B4" || command=="B5" || command=="S")) {
        if(command=="B4") {
            EditorAppliedSearch=ItemPicker::Fold(EditorInputText("Search"));
            if(EditorSelectedOnlyAutomatic)EditorSelectedOnly=EditorSelectedOnlyAutomatic=false;
        }
        else if(command=="B5") {EditorAppliedSearch.clear();EditorSetInput("Search","");}
        else {EditorSelectedOnly=!EditorSelectedOnly;EditorSelectedOnlyAutomatic=false;}
        EditorValueScroll=0;EditorChoicePage=0;return;
    }
    if(Draft.page==EditorPage::Areas) {
        if(command.starts_with("V:")) {
            std::size_t index{};const auto text=command.substr(2);const auto parsed=std::from_chars(text.data(),text.data()+text.size(),index);
            if(parsed.ec==std::errc{} && parsed.ptr==text.data()+text.size())ToggleChoice("exclude_areas",index);
        } else if(command=="B0")Draft.page=EditorPage::Form;
        else if(command=="B1") {EditorSetInput("Value",Draft.originalAreas);Draft.page=EditorPage::Form;}
        return;
    }
    if(Draft.page==EditorPage::Parameters) {
        if(command.starts_with("V:")) {
            std::size_t index{};const auto value=command.substr(2);const auto parsed=std::from_chars(value.data(),value.data()+value.size(),index);
            if(parsed.ec==std::errc{} && parsed.ptr==value.data()+value.size() && index<EditorChoices.size())for(std::size_t i=0;i<EditorChoices.size();++i)EditorChoices[i].checked=i==index;
        } else if(command=="B0") {
            const auto selected=std::find_if(EditorChoices.begin(),EditorChoices.end(),[](const auto& c){return c.checked;});
            if(selected==EditorChoices.end() || std::count_if(EditorChoices.begin(),EditorChoices.end(),[](const auto& c){return c.checked;})!=1)throw std::runtime_error(EditorText("CLFErrSingleBonus"));
            const auto value=selected->value;
            EditorSetInput("Code",CanonicalDefinition(Draft.kind,EditorInputText("Code")));EditorSetInput("Params",value);EditorSetInput("Count","1");
            Draft.fieldErrors.erase("Params");Draft.page=EditorPage::Form;
        } else if(command=="B1" || command=="B3")Draft.page=EditorPage::Form;
        return;
    }
    if(Draft.page==EditorPage::Catalog) {
        if(command.starts_with("V:")) {
            std::size_t index{};const auto text=command.substr(2);const auto parsed=std::from_chars(text.data(),text.data()+text.size(),index);
            if(parsed.ec==std::errc{} && parsed.ptr==text.data()+text.size() && index<EditorChoices.size())
                for(std::size_t i=0;i<EditorChoices.size();++i)EditorChoices[i].checked=i==index;
        } else if(command=="B0") {
            const auto selected=std::find_if(EditorChoices.begin(),EditorChoices.end(),[](const auto& c){return c.checked;});
            if(selected==EditorChoices.end())throw std::runtime_error(EditorText("CLFChoiceRequired"));
            if(selected->value!=Draft.catalogOriginalChoice) {
                EditorSetInput("Code",selected->value);EditorSetInput("Params","");EditorSetInput("Count","1");ResetInlineBonus();
            }
            Draft.page=EditorPage::Form;
            if(SeparateBonusPicker() && EditorInputText("Params").empty() && EditorInputText("Code").find('.')==std::string::npos)OpenParameterPicker();
        } else if(command=="B1" || command=="B3")Draft.page=EditorPage::Form;
        return;
    }
    if(Draft.page==EditorPage::Form && IsSearchChoiceField(Draft.kind)) {
        if(command=="B3") {
            if(Draft.manualCodes) {
                PrepareChoices(Draft.kind,Draft.kind=="index"?IndexExpression(EditorInputText("Value")):ArrayExpression(EditorInputText("Value"),false));
                EditorAppliedSearch.clear();EditorSelectedOnly=EditorSelectedOnlyAutomatic=false;EditorSetInput("Search","");
            }
            Draft.manualCodes=!Draft.manualCodes;return;
        }
    }
    if(Draft.page==EditorPage::Form && HasChoices(Draft.kind) && command.starts_with("V:")) {
        const auto text=command.substr(2);std::size_t index{};
        const auto parsed=std::from_chars(text.data(),text.data()+text.size(),index);
        if(parsed.ec==std::errc{} && parsed.ptr==text.data()+text.size())ToggleChoice(Draft.kind,index);
        return;
    }
    if(Draft.page==EditorPage::Form && IsBoolean(Draft.kind) && (command=="T:1" || command=="T:0")) {
        EditorSetInput("Value",command=="T:1"?"true":"false");return;
    }
    if(Draft.page==EditorPage::Profiles && command.starts_with("G:")) {
        const auto value=command.substr(2);std::size_t index{};
        const auto parsed=std::from_chars(value.data(),value.data()+value.size(),index);
        if(parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || index>=Draft.profiles.size())return;
        const auto name=Draft.profiles[index];
        if(Draft.dirty || Draft.name!=Draft.loadedName) {Draft.pendingName=name;Draft.page=EditorPage::ConfirmSwitch;}
        else LoadDraft(name);
        return;
    }

    if(Draft.page==EditorPage::Kinds && command.starts_with("K:")) {
        std::size_t index{};const auto value=command.substr(2);
        const auto parsed=std::from_chars(value.data(),value.data()+value.size(),index);
        if(parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || index>=FieldKinds.size())return;
        const std::string kind(FieldKinds[index]);
        if(kind!="property" && kind!="stat") {
            const auto& fields=Draft.document.rules.at(Draft.rule).fields;
            for(std::size_t i=0;i<fields.size();++i)if(fields[i].key==kind || (kind=="exclude_areas" && fields[i].key=="exclude_towns")) {
                Draft.field=i;OpenField(fields[i],false);return;
            }
        }
        Editor::Field field{kind,"=",kind=="property"||kind=="stat"?Editor::Quote(">= 1"):kind=="sound"?Editor::Quote("chime"):kind=="label"?Editor::Quote("{item}"):kind=="notify"?Editor::Quote("Drop: {item}"):kind=="border"||kind=="item_color"?Editor::Quote("gold"):kind=="ethereal"||kind=="runeword"||kind=="hide"||kind=="exclude_towns"?"false":kind=="player_level"||kind=="gold_amount"?Editor::Quote(">= 1"):"[]",{}};
        if(kind=="property")field.key="property.";
        if(kind=="stat")field.key="stat.";
        if(kind=="comment")field.value=Editor::Quote("");
        OpenField(field,true);
        if(kind=="property" || kind=="stat")OpenDefinitionCatalog();
        return;
    }
    if(Draft.page==EditorPage::Rules && command.size()>2 && command[1]==':') {
        const auto parts=command.substr(2);const auto colon=parts.find(':');
        const auto number=[](std::string_view value) {
            std::size_t result{};const auto parsed=std::from_chars(value.data(),value.data()+value.size(),result);
            if(parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size())throw std::runtime_error("Invalid editor row");
            return result;
        };
        const auto rule=number(parts.substr(0,colon));
        if(rule>=Draft.document.rules.size())return;
        Draft.rule=rule;Draft.offset=0;
        if(command[0]=='G' && colon!=parts.npos) {
            auto document=Draft.document;
            if(ToggleEditorBonusGroup(document.rules[rule],number(parts.substr(colon+1)))) {
                (void)ParseFilter(document.Text(),true);Draft.document=std::move(document);Draft.dirty=true;
            }
        } else if((command[0]=='u' || command[0]=='d') && colon!=parts.npos) {
            auto document=Draft.document;
            if(const auto target=MoveEditorBonus(document.rules[rule],number(parts.substr(colon+1)),command[0]=='u')) {
                ValidateEditorDocument(document,true);Draft.document=std::move(document);Draft.field=*target;Draft.dirty=true;
            }
        } else if(command[0]=='C' && colon==parts.npos) {
            auto& fields=Draft.document.rules[rule].fields;
            const auto collapsed=std::find_if(fields.begin(),fields.end(),[](const auto& field){return field.key=="collapsed";});
            if(collapsed==fields.end())fields.push_back({"collapsed","=","true",{}});
            else {collapsed->value=Editor::Trim(collapsed->value)=="true"?"false":"true";collapsed->raw.clear();}
            Draft.dirty=true;
        } else if(command[0]=='E' && colon==parts.npos) {
            auto& fields=Draft.document.rules[rule].fields;
            const auto enabled=std::find_if(fields.begin(),fields.end(),[](const auto& field){return field.key=="enabled";});
            if(enabled==fields.end())fields.insert(fields.begin(),{"enabled","=","false",{}});
            else {enabled->value=Editor::Trim(enabled->value)=="false"?"true":"false";enabled->raw.clear();}
            Draft.dirty=true;
        } else if((command[0]=='U' || command[0]=='D') && colon==parts.npos) {
            auto& rules=Draft.document.rules;
            if(command[0]=='U' && rule) {std::swap(rules[rule],rules[rule-1]);Draft.rule=rule-1;Draft.dirty=true;}
            else if(command[0]=='D' && rule+1<rules.size()) {std::swap(rules[rule],rules[rule+1]);Draft.rule=rule+1;Draft.dirty=true;}
        } else if(command[0]=='T' && colon!=parts.npos) {
            const auto tail=parts.substr(colon+1);const auto separator=tail.find(':');
            if(separator==tail.npos)return;
            const auto field=number(tail.substr(0,separator));const auto choice=tail.substr(separator+1);
            if((choice!="0" && choice!="1") || field>=Draft.document.rules[rule].fields.size()
                || !IsBoolean(Draft.document.rules[rule].fields[field].key))return;
            auto document=Draft.document;auto& target=document.rules[rule].fields[field];
            const std::string value=choice=="1"?"true":"false";
            if(target.value==value)return;
            target.value=value;target.raw.clear();
            (void)ParseFilter(document.Text(),true);
            Draft.document=std::move(document);Draft.dirty=true;
        } else if(command[0]=='F' && colon!=parts.npos) {
            const auto field=number(parts.substr(colon+1));
            if(field>=Draft.document.rules[rule].fields.size() || Draft.document.rules[rule].fields[field].key.empty())return;
            Draft.field=field;
            const auto& selected=Draft.document.rules[rule].fields[field];
            if(selected.key=="item_color" || selected.key=="border" || selected.key=="background" || selected.key=="label_animation" || selected.key=="background_animation") {
                const auto main=selected.key=="item_color"?"notify":"label";
                const auto* existing=RuleField(main);OpenField(existing?*existing:Editor::Field{main,"=",Editor::Quote(""),{}},false);
            } else OpenField(selected,false);
        } else if(command[0]=='O') {EditorSummaryScroll=0;Draft.page=EditorPage::Options;}
        else if(command[0]=='A') {EditorKindScroll=0;Draft.page=EditorPage::Kinds;}
        return;
    }
    if(command.size()!=2)return;
    const int slot=command[1]-'0';if(slot<0||slot>5)return;
    const bool list=command[0]=='L';
    if(command=="P0") {
        if(Draft.page==EditorPage::Home) {Draft.name=Editor::FileName(EditorInputText("Name"));Draft.profiles=FilterStore.List();Draft.offset=0;EditorProfileScroll=0;Draft.page=EditorPage::Profiles;}
        else if(Draft.page==EditorPage::Profiles)Draft.page=EditorPage::Home;
        return;
    }
    if(Draft.page==EditorPage::Home) {
        Draft.name=Editor::FileName(EditorInputText("Name"));
        if(list && slot==0) {Draft.profiles=FilterStore.List();Draft.offset=0;EditorProfileScroll=0;Draft.page=EditorPage::Profiles;}
        else if(list && slot==1) {Draft.offset=0;Draft.page=EditorPage::Rules;}
        else if(list && slot==2)BeginDeleteFilter();
        else if(!list && slot==0) {
            Draft.pendingName.clear();Draft.page=EditorPage::ConfirmSwitch;
            if(!Draft.dirty && Draft.name==Draft.loadedName) { Draft.document=Editor::Document::Parse("[custom-loot-filter]\n");Draft.name="New Filter.toml";Draft.loadedName.clear();Draft.loadedSource.clear();Draft.dirty=true;Draft.page=EditorPage::Home; }
        } else if(!list && slot==1)SaveDraft(false);
        else if(!list && slot==2)CloseEditor(Context,nullptr);
    } else if(Draft.page==EditorPage::Profiles) {
        if(!list && slot==2)Draft.page=EditorPage::Home;
    } else if(Draft.page==EditorPage::Rules) {
        if(!list && slot==0) {
            Draft.ruleSearch.clear();Draft.document.rules.emplace_back();Draft.rule=Draft.document.rules.size()-1;
            Draft.dirty=true;Draft.offset=0;Draft.fieldErrors.clear();
            EditorRuleScroll=INT32_MAX;EditorKindScroll=0;Draft.page=EditorPage::Kinds;
        } else if(!list && slot==1)SaveDraft(false);
        else if(!list && slot==2)Draft.page=EditorPage::Home;
    } else if(Draft.page==EditorPage::Kinds) {
        if(!list && slot==2) {Draft.page=EditorPage::Rules;Draft.offset=0;}
    } else if(Draft.page==EditorPage::Form) {
        if(list && slot==3 && (Draft.kind=="property" || Draft.kind=="stat")) {OpenDefinitionCatalog();return;}
        if(list && slot==2) {if(SeparateBonusPicker())OpenParameterPicker();else EditorSetInput("Params","");return;}
        if(list && slot==1) {
            if(Draft.comparison=="between")Draft.comparison=">=";
            else if((Draft.kind=="property" || Draft.kind=="stat") && Draft.comparison=="!=")Draft.comparison="between";
            else {const auto current=std::find(Comparisons.begin(),Comparisons.end(),Draft.comparison);Draft.comparison=Comparisons[(current-Comparisons.begin()+1)%Comparisons.size()];}
        }
        else if(!list && slot==0)KeepField(false);
        else if(!list && slot==1) {Draft.page=Draft.formReturn;Draft.offset=0;}
        else if(!list && slot==2)KeepField(true);
    } else if(Draft.page==EditorPage::Options) {
        auto& rules=Draft.document.rules;
        if(list && slot==0) {auto copy=rules.at(Draft.rule);rules.insert(rules.begin()+Draft.rule+1,std::move(copy));++Draft.rule;Draft.dirty=true;}
        else if(list && slot==1) {rules.erase(rules.begin()+Draft.rule);Draft.page=EditorPage::Rules;Draft.offset=0;Draft.dirty=true;}
        else if(!list && slot==2)Draft.page=EditorPage::Rules;
    } else if(Draft.page==EditorPage::ConfirmSwitch) {
        if(!list && slot==0) {
            if(Draft.pendingName.empty()) {Draft.document=Editor::Document::Parse("[custom-loot-filter]\n");Draft.name="New Filter.toml";Draft.loadedName.clear();Draft.loadedSource.clear();Draft.dirty=true;Draft.page=EditorPage::Home;}
            else LoadDraft(Draft.pendingName);
        } else if(!list && slot==1)Draft.page=EditorPage::Home;
    } else if(Draft.page==EditorPage::ConfirmOverwrite) {
        if(!list && slot==0) {EditorSetInput("Name",Draft.pendingName);SaveDraft(true);}
        else if(!list && slot==1)Draft.page=EditorPage::Home;
    } else if(Draft.page==EditorPage::ConfirmDelete) {
        if(!list && slot==0)DeleteConfirmedFilter();
        else if(!list && slot==1) {Draft.deleteName.clear();Draft.deleteSource.clear();Draft.page=EditorPage::Home;}
    }
}
std::string QueuedEditorCommand;
std::uint64_t QueuedEditorSession{};
bool EditorCommandQueued{};
void RunEditorCommand(const std::string& command) noexcept {
    try {Draft.error.clear();EditorCommand(command);RenderEditor();}
    catch(const std::exception& error) {
        Draft.error=error.what();
        try {if(!Draft.fieldErrors.empty() && Draft.page==EditorPage::Form)RenderEditor();else {EditorLabel("Status",Draft.error);if(EditorShown)PresentEditorLayout();}}
        catch(...) {Context->LogError("Custom Loot Filter could not refresh the editor after an error.");}
    }
    catch(...) {Context->LogError("Custom Loot Filter editor operation failed.");}
}
void __cdecl RunQueuedEditorCommand(const D2RL::PluginContext*,void*) noexcept {
    EditorCommandQueued=false;
    const auto command=std::move(QueuedEditorCommand);
    if(Active.load() && Session.load()==QueuedEditorSession && Session.load() && OfflineGame())RunEditorCommand(command);
}
void QueueEditorCommand(const std::string& command) {
    if(EditorCommandQueued)return;
    CaptureEditorInputs();QueuedEditorCommand=command;QueuedEditorSession=Session.load();
    EditorCommandQueued=true;
    if(Threads->runOnUiThread(Context,RunQueuedEditorCommand,nullptr)!=D2RL::Threads::Result::Success) {
        EditorCommandQueued=false;throw std::runtime_error("Cannot queue editor action");
    }
}
bool SubmitEditorSearch(std::uintptr_t input) noexcept {
    if(!EditorShown || (!EditorSoundForm && !EditorSearchPicker && !EditorInlineBonus && !EditorRulesVisible) || !EditorNative::Named(input,"Search"))return false;
    try {QueueEditorCommand(EditorInlineBonus?"L2":"B4");}
    catch(const std::exception& error) {Context->LogError(error.what());}
    return true;
}
void __cdecl OpenEditor(const D2RL::PluginContext*,void*) noexcept;
bool PauseEditorQueued{};
std::uintptr_t PauseEditorGeneration{1};
std::uint64_t PauseEditorSession{};
void CancelPauseEditor() noexcept {PauseEditorQueued=false;++PauseEditorGeneration;}
bool ValidPauseEditor(void* data) noexcept {
    return reinterpret_cast<std::uintptr_t>(data)==PauseEditorGeneration && PauseEditorQueued
        && Active.load() && Session.load() && Session.load()==PauseEditorSession && OfflineGame();
}
void __cdecl FinishPauseEditor(const D2RL::PluginContext*,void* data) noexcept {
    if(reinterpret_cast<std::uintptr_t>(data)!=PauseEditorGeneration)return;
    const bool valid=ValidPauseEditor(data);PauseEditorQueued=false;
    if(valid)OpenEditor(Context,nullptr);
}
void __cdecl ResumePauseEditor(const D2RL::PluginContext*,void* data) noexcept {
    if(reinterpret_cast<std::uintptr_t>(data)!=PauseEditorGeneration)return;
    if(!ValidPauseEditor(data)) {PauseEditorQueued=false;return;}
    // This is the stock Return to Game action: it closes the pause panel and
    // resumes the game. Open the editor during the following root update.
    const D2RL::Widgets::UiAction resume{.structSize=D2RL::Widgets::UiActionSize,
        .target="PausePanelMessage",.command="Close"};
    if(EditorWidgets->dispatchUiAction(Context,&resume)!=D2RL::Widgets::Result::Success
        || Threads->runOnUiThread(Context,FinishPauseEditor,data)!=D2RL::Threads::Result::Success) {
        PauseEditorQueued=false;Context->LogError("Custom Loot Filter could not resume the game and open its editor.");
    }
}
void QueuePauseEditor() {
    if(PauseEditorQueued)return;
    PauseEditorQueued=true;PauseEditorSession=Session.load();++PauseEditorGeneration;
    if(Threads->runOnUiThread(Context,ResumePauseEditor,reinterpret_cast<void*>(PauseEditorGeneration))!=D2RL::Threads::Result::Success) {
        PauseEditorQueued=false;throw std::runtime_error("Cannot queue opening the loot filter from the pause menu");
    }
}
D2RL::SharedEvents::UiMessageAction __cdecl OnEditorMessage(const D2RL::PluginContext*,const D2RL::SharedEvents::UiMessageEvent* event,void*) noexcept {
    constexpr auto required=offsetof(D2RL::SharedEvents::UiMessageEvent,text)+sizeof(const char*);
    if(!event || event->structSize<required || !event->target || !event->command)return D2RL::SharedEvents::UiMessageAction::Continue;
    const bool direct=std::strcmp(event->target,"custom-loot-filter-editor")==0;
    constexpr std::string_view prefix="custom-loot-filter-editor/";
    const bool routed= std::strcmp(event->target,"PanelManager")==0 && std::strcmp(event->command,"ClosePanel")==0
        && event->text && std::string_view(event->text).starts_with(prefix);
    if(!direct && !routed)return D2RL::SharedEvents::UiMessageAction::Continue;
    if(!Active.load() || !Session.load() || !OfflineGame())return D2RL::SharedEvents::UiMessageAction::Consume;
    try {
        const std::string command=routed?std::string(std::string_view(event->text).substr(prefix.size())):event->command;
        if(command=="OpenFromPause") {QueuePauseEditor();return D2RL::SharedEvents::UiMessageAction::Consume;}
        {
            // Unload only after native button dispatch has returned. Strings in
            // UiMessageEvent are borrowed, so keep our own command copy.
            QueueEditorCommand(command);
        }
    }catch(const std::exception& error){Context->LogError(error.what());}
    return D2RL::SharedEvents::UiMessageAction::Consume;
}
void __cdecl CloseEditor(const D2RL::PluginContext*,void*) noexcept {
    DropSounds::Stop(false);
    StopTextPreview();
    CancelEditorTest();
    CancelPauseEditor();
    StopItemPreview();
    EditorKeyboard::Stop();
    EditorShown=false;
    if(EditorPanels && EditorPanel)(void)EditorPanels->closePanel(Context,EditorPanel);
}
void __cdecl OpenEditor(const D2RL::PluginContext*,void*) noexcept {
    RevealHidden::Clear();
    if(!Active.load() || !Session.load() || !OfflineGame())return;
    try {
        D2RL::Panels::PanelInfo info{.structSize=D2RL::Panels::PanelInfoSize};
        if(EditorPanels->getPanelInfo(Context,EditorPanel,&info)==D2RL::Panels::Result::Success && info.presentationState==D2RL::Panels::PresentationState::Open) {
            return;
        }
        if(!Draft.initialized)LoadDraft(FilterStore.active);
        EditorShown=true;RenderEditor();
    } catch(const std::exception& error) {Context->LogError(error.what());CloseEditor(Context,nullptr);}
}
void __cdecl ToggleEditor(const D2RL::PluginContext*,void*) noexcept {
    if(!Active.load() || !Session.load() || !OfflineGame())return;
    D2RL::Panels::PanelInfo info{.structSize=D2RL::Panels::PanelInfoSize};
    if(EditorPanels->getPanelInfo(Context,EditorPanel,&info)==D2RL::Panels::Result::Success
        && info.presentationState==D2RL::Panels::PresentationState::Open) {
        try {CaptureEditorInputs();}catch(const std::exception& error){Context->LogError(error.what());}
        CloseEditor(Context,nullptr);return;
    }
    OpenEditor(Context,nullptr);
}
void __cdecl OpenEditorFromIht(void*) noexcept {
    if(!Active.load() || !Session.load() || !OfflineGame())return;
    if(Threads->runOnUiThread(Context,OpenEditor,nullptr)!=D2RL::Threads::Result::Success)
        Context->LogError("Custom Loot Filter could not queue opening its editor from I Hate TOMLs.");
}
 #include "editor_filter_cycle.hpp"
D2RL::Input::ActionResult __cdecl OnEditorAction(const D2RL::PluginContext*,const D2RL::Input::ActionEvent* event,void*) noexcept {
    if(!D2RL::Input::HasActionEventField(event,D2RL::Input::ActionEventRequiredSize) || event->kind!=D2RL::Input::ActionEventKind::Pressed
        || !Active.load() || !Session.load())return D2RL::Input::ActionResult::Ignored;
    return Threads->runOnUiThread(Context,ToggleEditor,nullptr)==D2RL::Threads::Result::Success?D2RL::Input::ActionResult::Handled:D2RL::Input::ActionResult::Ignored;
}
D2RL::Input::ActionResult __cdecl OnRevealHiddenAction(const D2RL::PluginContext*,const D2RL::Input::ActionEvent* event,void*) noexcept {
    (void)RevealHidden::Event(event,!EditorShown && RenderOfflineGame());
    // A held modifier can continue its ordinary gameplay role (e.g. stand still).
    return D2RL::Input::ActionResult::Ignored;
}
bool RevealModifierInputAllowed() noexcept {
    if(EditorShown || !EditorNative::ready || !RenderOfflineGame())return false;
    // Reuse the already audited focus-router and widget-base contract. Read only;
    // typing into chat, console, another plugin or Controls must not start reveal.
    std::uintptr_t router{},manager{},widget{};
    if(!Read(Context->exeBase+0x3440170,router) || !router || !Read(router+0xD0,manager)
        || !manager || !Read(manager+0x190,widget))return false;
    if(!widget)return true;
    bool text=EditorNative::IsType(widget,0x1D77A60);
    for(unsigned depth=0;widget && depth<64;++depth) {
        std::uint8_t active{},visible{};
        if(!Read(widget+0x50,active) || !Read(widget+0x51,visible))return false;
        if(!active || !visible)return true;
        text|=EditorNative::Named(widget,"KeyBindingPanel") || EditorNative::Named(widget,"KeyBindingMenu")
            || EditorNative::Named(widget,"ChatInput") || EditorNative::Named(widget,"Console");
        if(!Read(widget+0x30,widget))return false;
    }
    return !widget && !text;
}
D2RL::Input::KeyEventResult __cdecl OnRevealModifierKey(const D2RL::PluginContext*,const D2RL::Input::KeyEvent* event,void*) noexcept {
    RevealHidden::ModifierEvent(event,!EditorShown && RenderOfflineGame());
    return D2RL::Input::KeyEventResult::Continue;
}
void RegisterRevealModifierListener() noexcept {
    RevealHidden::ModifierAllowed=RevealModifierInputAllowed;
    // The 32-byte input interface in D2RLoader 1.3.1 has no raw listener.
    // Bounded render-time polling is the baseline; optional events reduce delay.
    RevealHidden::ModifierAvailable=EditorNative::ready;
    if(EditorNative::ready && D2RL::HasInputServiceField(EditorInput,D2RL::InputServiceUnregisterKeyListenerFieldEnd)
        && EditorInput->registerKeyListener && EditorInput->unregisterKeyListener) {
        const D2RL::Input::KeyListenerRegistration registration{.structSize=D2RL::Input::KeyListenerRegistrationSize,.callback=OnRevealModifierKey};
        (void)EditorInput->registerKeyListener(Context,&registration,&RevealModifierListener);
    }
    if(!RevealHidden::ModifierAvailable.load())Context->LogWarn("Custom Loot Filter standalone Shift/Ctrl reveal is unavailable; use Show Hidden Items (Hold) in Controls.");
}
bool RegisterRevealHiddenAction() {
    const auto title=EditorText("CLFShowHiddenHold");
    D2RL::Input::ActionRegistration action{.structSize=D2RL::Input::ActionRegistrationSize,
        .logicalId="show-hidden-items",.displayName=title.c_str(),.category="Custom Loot Filter",
        .defaultPrimary={.key=D2RL::Input::Key::None},.defaultSecondary={.key=D2RL::Input::Key::None},
        .callback=OnRevealHiddenAction};
    auto result=EditorInput->registerAction(Context,&action,&RevealHiddenAction);
    if(result!=D2RL::Input::Result::Success || !RevealHiddenAction) {
        Context->LogError("Custom Loot Filter could not register Show Hidden Items (Hold) in Controls.");return false;
    }
    return true;
}

template<class Service>
bool EditorService(const char* name,const Service** service,std::uint32_t required) {
    const auto result=Context->QueryService(service);
    if(result!=D2RL::ServiceQueryResult::Success || !*service || (*service)->serviceVersion!=Service::AbiVersion || (*service)->serviceSize<required) {
        D2RL::LogErrorF(Context,"Custom Loot Filter requires %s service ABI %u and size %u (query=%u, ABI=%u, size=%u).",name,
            Service::AbiVersion,required,static_cast<unsigned>(result),*service?(*service)->serviceVersion:0,*service?(*service)->serviceSize:0);
        return false;
    }
    return true;
}
bool RegisterEditor() {
    EditorKeyboard::Submit=SubmitEditorSearch;
    EditorKeyboard::SingleLine=SingleLineEditorText;
    if(!EditorService("panel",&EditorPanels,D2RL::PanelServiceClosePanelFieldEnd)
        || !EditorService("widget",&EditorWidgets,D2RL::WidgetServiceRequiredSize)
        || !EditorService("shared event",&EditorEvents,D2RL::SharedEventServiceRequiredSize)
        || !EditorService("input",&EditorInput,D2RL::InputServiceRequiredSize)
        || !EditorService("resource",&EditorResources,D2RL::ResourceServiceRequiredSize))return false;
    if(!EditorPanels->registerPanel || !EditorPanels->unregisterPanel || !EditorPanels->getPanelInfo
        || !EditorPanels->openPanel || !EditorPanels->closePanel
        || !EditorWidgets->findPanel || !EditorWidgets->findWidget || !EditorWidgets->setWidgetVisible
        || !EditorWidgets->setWidgetEnabled || !EditorWidgets->dispatchUiAction || !EditorWidgets->getInputText
        || !EditorEvents->registerUiMessageListener || !EditorEvents->unregisterUiMessageListener
        || !EditorInput->registerAction || !EditorInput->unregisterAction
        || !EditorResources->registerResource || !EditorResources->unregisterResource) {
        Context->LogError("Custom Loot Filter editor services are missing required callbacks.");return false;
    }
    EditorHasInputSetter=D2RL::HasWidgetServiceField(EditorWidgets,D2RL::WidgetServiceSetInputTextFieldEnd)
        && EditorWidgets->setInputText;
    (void)EditorNative::Verify();
    const auto* resources=EditorResources;
    if(!RegisterEditorSprites(resources))return false;
    if(!RegisterModStrings(resources) || !RegisterAreaStrings(resources))return false;
    for(const auto& entry:EditorResourceFiles) {
        const D2RL::Resources::ResourceRegistration registration{.structSize=D2RL::Resources::ResourceRegistrationSize,.path=entry.path,.bytes=entry.data,.byteCount=entry.size};
        D2RL::Resources::RegistrationHandle handle{};
        const auto result=resources->registerResource(Context,&registration,&handle);
        if(result!=D2RL::Resources::Result::Success) {D2RL::LogErrorF(Context,"Custom Loot Filter could not register %s (result=%u).",entry.path,static_cast<unsigned>(result));return false;}
        if(entry.data==EditorLayout)EditorLayoutResource=handle;
    }
    D2RL::Panels::PanelRegistration panel{.structSize=D2RL::Panels::PanelRegistrationSize,
        .flags=D2RL::Panels::PanelFlags::CloseOnEscape|D2RL::Panels::PanelFlags::TextEntry,.localId="LootFilterEditor"};
    auto panelResult=EditorPanels->registerPanel(Context,&panel,&EditorPanel);
    EditorTextEntrySupported=panelResult==D2RL::Panels::Result::Success;
    if((panelResult==D2RL::Panels::Result::Unsupported || panelResult==D2RL::Panels::Result::InvalidArgument) && !EditorPanel) {
        panel.flags=D2RL::Panels::PanelFlags::CloseOnEscape;
        panelResult=EditorPanels->registerPanel(Context,&panel,&EditorPanel);
    }
    if(panelResult!=D2RL::Panels::Result::Success) {
        D2RL::LogErrorF(Context,"Custom Loot Filter could not register the editor panel (result=%u).",static_cast<unsigned>(panelResult));return false;
    }
    if(!RegisterTextPreview())Context->LogError("Custom Loot Filter live text preview is unavailable.");
    if(!RegisterItemPreview())Context->LogError("Custom Loot Filter item previews are unavailable; the editor remains available.");
    const D2RL::SharedEvents::UiMessageListener listener{.structSize=D2RL::SharedEvents::UiMessageListenerSize,.callback=OnEditorMessage};
    if(const auto result=EditorEvents->registerUiMessageListener(Context,&listener,&EditorListener);result!=D2RL::SharedEvents::Result::Success) {
        D2RL::LogErrorF(Context,"Custom Loot Filter could not register editor messages (result=%u).",static_cast<unsigned>(result));return false;
    }
    const D2RL::Input::ActionRegistration action{.structSize=D2RL::Input::ActionRegistrationSize,.logicalId="open-loot-filter-editor",
        .displayName="Open Loot Filter Editor",.category="Custom Loot Filter",.defaultPrimary={.key=D2RL::Input::Key::None},
        .defaultSecondary={.key=D2RL::Input::Key::None},.callback=OnEditorAction};
    const auto result=EditorInput->registerAction(Context,&action,&EditorAction);
    if(result!=D2RL::Input::Result::Success || !EditorAction) {
        D2RL::LogErrorF(Context,"Custom Loot Filter could not register its Controls keybind (result=%u).",static_cast<unsigned>(result));return false;
    }
    if(!RegisterFilterCycleActions() || !RegisterRevealHiddenAction())return false;
    RegisterRevealModifierListener();
    Context->LogInfo("Custom Loot Filter ready. Controls: Open Loot Filter Editor.");
    return true;
}
void ShutdownEditor() noexcept {
    RevealHidden::Clear();
    RevealHidden::ModifierAvailable=false;
    if(RevealModifierListener && EditorInput && EditorInput->unregisterKeyListener)(void)EditorInput->unregisterKeyListener(Context,RevealModifierListener);
    RevealModifierListener=0;
    if(EditorInput && RevealHiddenAction)(void)EditorInput->unregisterAction(Context,RevealHiddenAction);
    RevealHiddenAction=0;
    CancelEditorTest();
#if CLF_ENABLE_TEST_ITEM
    EditorTestReport.reset();EditorTestItems.clear();
#endif
    CancelPauseEditor();
    ShutdownTextPreview();
    ShutdownItemPreview();
    EditorKeyboard::Stop();
    // SDK unregisterPanel closes the panel on its owning UI thread.
    if(EditorInput)for(auto& action:FilterCycleActions) {if(action)(void)EditorInput->unregisterAction(Context,action);action=0;}
    if(EditorInput && EditorAction)(void)EditorInput->unregisterAction(Context,EditorAction);
    if(EditorEvents && EditorListener)(void)EditorEvents->unregisterUiMessageListener(Context,EditorListener);
    if(EditorPanels && EditorPanel)(void)EditorPanels->unregisterPanel(Context,EditorPanel);
    EditorAction=EditorListener=EditorPanel=EditorRoot=0;
    EditorPanelLoaded=EditorShown=EditorCommandQueued=false;
    EditorLayoutResource=0;
}

#include "editor_preview.hpp"

#include "editor_text_preview.hpp"
bool SingleLineEditorText(std::uintptr_t widget) noexcept {
    for(const auto name:EditorInputNames)if(EditorVisibility[name] && EditorNative::Named(widget,name)) {
        return std::strcmp(name,"Description")!=0 && std::strcmp(name,"Params")!=0 && !(std::strcmp(name,"Value")==0 && (EditorCombinedAction || EditorCommentForm || EditorLargeValue));
    }
    return false;
}
