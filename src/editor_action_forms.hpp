// Combined editor controls retain the existing independent TOML/runtime keys.
const Editor::Field* RuleField(std::string_view key) {
    if(Draft.rule>=Draft.document.rules.size())return nullptr;
    for(const auto& field:Draft.document.rules[Draft.rule].fields)if(field.key==key)return &field;
    return nullptr;
}
std::string RuleString(std::string_view key) {
    const auto* field=RuleField(key);return field?Editor::Unquote(field->value):std::string{};
}
bool HasGoldCode(std::string_view expression) {
    for(const auto& part:SplitValues(expression))if(Editor::Unquote(part)=="gld")return true;
    return false;
}
struct InlineNotice {std::string text;bool converted{};};
InlineNotice InlineNotificationColor(const std::string& text,const std::string& color) {
    if(color.empty() || text.empty())return {text,false};
    const auto item=text.find(ItemPlaceholder);if(item==text.npos)return {text,true};
    Config parsed;const auto source="[[custom-loot-filter.rules]]\ncodes=[\"rin\"]\nnotify="+Editor::Quote(text)+"\n";
    if(ConfigReader(source).Read(parsed))return {text,false};
    const auto& format=parsed.rules[0].notifyFormat;bool explicitColor=false;
    for(std::size_t i=0;i<format.size() && std::string_view(format).substr(i).find(ItemPlaceholder)!=0;++i) {
        if(std::string_view(format).substr(i).starts_with("\xEE\x81\xBE")) {explicitColor=true;i+=3;}
        else if(format[i]==RestoreLabelColor)explicitColor=false;
    }
    if(explicitColor)return {text,true};
    const auto changed=text.substr(0,item)+"{"+color+"}{item}{default}"+text.substr(item+ItemPlaceholder.size());
    return changed.size()<=MaxNoticeTemplateBytes?InlineNotice{changed,true}:InlineNotice{text,false};
}
std::string ExampleResult(const std::string& source,bool chat,const std::string& sample={},char sampleColor='3') {
    Config parsed;const auto config="[[custom-loot-filter.rules]]\ncodes=[\"rin\"]\n"+std::string(chat?"notify=":"label=")+Editor::Quote(source)+"\n";
    if(ConfigReader(config).Read(parsed))return {};
    const auto& format=chat?parsed.rules[0].notifyFormat:*parsed.rules[0].label;
    const std::string marker="\xEE\x81\xBE";const char base=DefaultTextColor;char current=base;bool explicitColor=false;
    std::string result=marker+base;
    for(std::size_t i=0;i<format.size();) {
        const auto rest=std::string_view(format).substr(i);
        if(rest.starts_with(ItemPlaceholder)) {
            const char item=!explicitColor?sampleColor:current;
            result+=marker+item+(sample.empty()?EditorText("CLFSampleItem"):sample)+marker+current;i+=ItemPlaceholder.size();
        } else if(const auto token=ReadItemTextToken(rest);token.length && token.code) {
            char referenced[224]{};result+=marker+current;result+=ItemReferenceName(token.code,referenced,sizeof(referenced));i+=token.length;
        } else if(rest.starts_with(marker) && rest.size()>3) {
            current=rest[3];explicitColor=true;result+=marker+current;i+=4;
        } else if(format[i]==RestoreLabelColor) {current=base;explicitColor=false;result+=marker+current;++i;}
        else result+=format[i++];
    }
    return result;
}
void SetActionField(std::vector<Editor::Field>& fields,std::string_view key,const std::string& value) {
    const auto found=std::find_if(fields.begin(),fields.end(),[&](const auto& field){return field.key==key;});
    if(value.empty()) {if(found!=fields.end())fields.erase(found);return;}
    if(found==fields.end())fields.push_back({std::string(key),"=",Editor::Quote(value),{}});
    else if(found->op!="=" || Editor::Unquote(found->value)!=value) {found->op="=";found->value=Editor::Quote(value);found->raw.clear();}
}
void SaveCombinedAction(Editor::Document& document,bool remove) {
    auto& fields=document.rules.at(Draft.rule).fields;
    const auto companion=Draft.kind=="notify"?"item_color":"border";
    const auto text=remove?std::string{}:EditorInputText("Value");
    const auto color=remove?std::string{}:Draft.actionColor;
    if(!remove && text.empty() && color.empty() && (Draft.kind!="label" || (Draft.actionBackground.empty() && Draft.actionAnimation.empty() && Draft.actionBackgroundAnimation.empty())))throw std::runtime_error(EditorText("CLFActionRequired"));
    SetActionField(fields,Draft.kind,text);SetActionField(fields,companion,color);
    if(Draft.kind=="label") {SetActionField(fields,"background",remove?"":Draft.actionBackground);SetActionField(fields,"label_animation",remove?"":Draft.actionAnimation);SetActionField(fields,"background_animation",remove?"":Draft.actionBackgroundAnimation);}
}
void SaveGoldCompanion(Editor::Document& document,bool remove) {
    auto& fields=document.rules.at(Draft.rule).fields;
    if(!remove && HasGoldCode(EditorInputText("Value"))) {
        const auto value=Editor::Trim(EditorInputText("Gold"));
        SetActionField(fields,"gold_amount",value.empty()?std::string{}:Draft.goldComparison+" "+value);
    } else if(Draft.codeHadGold)SetActionField(fields,"gold_amount","");
}
