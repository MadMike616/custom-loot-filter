std::string EditorNumberMessage(const char* key,std::size_t count) {
    auto text=EditorText(key);if(const auto at=text.find("{count}");at!=text.npos)text.replace(at,7,std::to_string(count));return text;
}
void ValidateEditorField() {
    Draft.fieldErrors.clear();
    const auto error=[&](const char* field,const char* key) {Draft.fieldErrors.try_emplace(field,EditorText(key));};
    const auto integer=[&](const char* field,std::int32_t& number) {
        if(ParseNumber(Editor::Trim(EditorInputText(field)),number))return true;
        error(field,"CLFErrInteger");return false;
    };
    if(Draft.kind=="sound" && !DropSounds::ValidSpec(EditorInputText("Value")))error("Value","CLFSoundFailed");
    if(PresenceSkillProperty()) {Draft.comparison=">=";EditorSetInput("Value","1");EditorSetInput("Max","");}
    if(Draft.kind=="property" || Draft.kind=="stat" || Draft.kind=="player_level") {
        const bool bonus=Draft.kind!="player_level";const bool property=Draft.kind=="property";
        const auto code=Editor::Trim(EditorInputText("Code"));const auto base=DefinitionBase(code);const bool fixed=code.find('.')!=code.npos;
        const auto found=AvailableProperties.find(base);
        if(bonus) {
            if(code.empty())error("Code",property?"CLFErrChooseProperty":"CLFErrChooseStat");
            else if(property && (found==AvailableProperties.end() || found->second.empty()))error("Code","CLFErrProperty");
            else if(!property) {
                Config check;const auto test="[[custom-loot-filter.rules]]\nstat."+code+" = \">= 0\"\n";
                if(code.find_first_of(" \t\r\n")!=code.npos || ConfigReader(test,&AvailableStats,&AvailableProperties).Read(check))error("Code","CLFErrStat");
            }
            if(fixed) {std::int32_t layer{};if(!ParseNumber(std::string_view(code).substr(code.find('.')+1),layer) || layer<0 || layer>65535)error("Code","CLFErrLayer");}
        }
        std::int32_t value{},maximum{};const bool valid=integer("Value",value);
        if(bonus && Draft.comparison=="between") {
            const bool upper=integer("Max",maximum);if(valid && upper && value>maximum)error("Max","CLFErrRange");
        }
        if(bonus) {
            const auto params=Editor::Trim(EditorInputText("Params"));std::unordered_set<std::int32_t> distinct;
            const bool required=property && found!=AvailableProperties.end() && std::any_of(found->second.begin(),found->second.end(),[](const auto& stat){return stat.usesParameter;});
            if(required && !fixed && params.empty()) {
                const auto kind=PropertyParameters().kind;
                error("Params",kind==ParameterKind::Skills?"CLFErrSkills":kind==ParameterKind::Trees?"CLFErrTrees":kind==ParameterKind::Classes?"CLFErrClasses":"CLFErrBonuses");
            }
            if(fixed && !params.empty())error("Params","CLFErrLayerOrList");
            for(const auto& part:SplitValues(params)) {std::int32_t parameter{};if(!ParseNumber(part,parameter) || parameter<0 || parameter>(PresenceSkillProperty()?1023:65535))error("Params","CLFErrParameters");else distinct.insert(parameter);}
            if(!params.empty() && distinct.empty())error("Params","CLFErrParameters");
            if(distinct.size()>1 && (Draft.newField || code!=Draft.originalBonusCode || params!=Draft.originalBonusParams || EditorInputText("Count")!=Draft.originalBonusCount))error("Params","CLFErrSingleBonus");
            if(distinct.size()<=1 || Draft.newField || code!=Draft.originalBonusCode || params!=Draft.originalBonusParams)EditorSetInput("Count","1");
            else if(!distinct.empty()) {std::int32_t count{};if(!ParseNumber(Editor::Trim(EditorInputText("Count")),count) || count<1 || static_cast<std::size_t>(count)>distinct.size())Draft.fieldErrors["Count"]=EditorNumberMessage("CLFErrCount",distinct.size());}
        }
    }
    if(Draft.combinedAction || Draft.kind=="comment") {
        const auto text=EditorInputText("Value");const bool label=Draft.kind=="label",comment=Draft.kind=="comment";
        if(Draft.kind=="notify" && text.empty())error("Value","CLFErrNotification");
        if(label && text.empty() && Draft.actionColor.empty() && Draft.actionBackground.empty() && Draft.actionAnimation.empty() && Draft.actionBackgroundAnimation.empty())error("Value","CLFErrLabel");
        const auto limit=comment?512:label?127:240;
        if(text.size()>static_cast<std::size_t>(limit))Draft.fieldErrors["Value"]=EditorNumberMessage("CLFErrTextLength",limit);
        const auto item=text.find(ItemPlaceholder);
        if((comment && text.find("{item:")!=text.npos) || (item!=text.npos && (comment || text.find(ItemPlaceholder,item+ItemPlaceholder.size())!=text.npos)))error("Value",comment?"CLFErrCommentItem":"CLFErrOneItem");
        std::string formatted;if(const auto* failure=ConfigReader::ExpandText(text,formatted,label)) {
            if(std::string_view(failure).find("exceeds")!=std::string_view::npos)Draft.fieldErrors["Value"]=EditorNumberMessage("CLFErrTextLength",limit);
            else error("Value","CLFErrColorTags");
        }
    }
    if(!Draft.fieldErrors.empty()) {
        for(const auto field:{"Code","Value","Max","Params","Count"})if(const auto found=Draft.fieldErrors.find(field);found!=Draft.fieldErrors.end())throw std::runtime_error(found->second);
    }
}
// Drafts may be assembled a field at a time. Incomplete rules are never applied
// or saved, and every field in them must still pass the real strict parser.
void ValidateEditorDocument(const Editor::Document& document,bool allowIncomplete) {
    auto complete=document;
    for(std::size_t i=document.rules.size();i--;) {
        try {(void)ParseFilter(document.rules[i].Text(),true);}
        catch(const std::exception& failure) {
            if(!std::string_view(failure.what()).ends_with("each rule needs at least one condition"))throw;
            if(!allowIncomplete)throw std::runtime_error(EditorNumberMessage("CLFErrRuleCondition",i+1));
            complete.rules.erase(complete.rules.begin()+i);
        }
    }
    if(complete.rules.empty() && Editor::Trim(Editor::CodeOnly(complete.preamble)).empty())return;
    (void)ParseFilter(complete.Text(),true);
}
