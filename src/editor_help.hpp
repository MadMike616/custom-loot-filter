// Contextual help reads the same resolved definitions used by the matcher.
std::string DefinitionHelp() {
    const bool property=Draft.kind=="property";
    if(PresenceSkillProperty())return EditorText("CLFPresenceSkillHelp");
    const auto code=Editor::Trim(EditorInputText("Code"));
    const auto base=CanonicalDefinition(Draft.kind,code);
    std::string stats=base;
    bool required=false,known=!property;
    if(property) {
        const auto found=AvailableProperties.find(base);
        known=found!=AvailableProperties.end() && !found->second.empty();stats.clear();
        if(known)for(const auto& entry:found->second) {
            required=required || entry.usesParameter;
            for(const auto& [name,definition]:AvailableStats)if(definition.id==entry.stat.id) {stats+=' '+name;break;}
        }
    }
    if(property) {
        if(!known)return EditorText("CLFHelpChooseDefinition");
        std::string result=EditorText("PropertyCode")+": "+EditorGeometry::FitLine(code,300,20)+"\n\n"+EditorText("CLFPropertyValueHelp");
        if(PropertyParameters().kind!=ParameterKind::None)result+="\n\n"+EditorText(SeparateBonusPicker()?"CLFSelectSkillHelp":"CLFNamedParameterHelp");
        else result+="\n\n"+EditorText(required?"CLFHelpParamsRequired":"CLFHelpNoParams");
        return result;
    }
    if(PropertyParameters().kind!=ParameterKind::None)return EditorText("CLFPropertyValueHelp")+"\n\n"+EditorText("CLFNamedParameterHelp");
    std::string result=EditorText("CLFStatAdvanced");
    result+="\n\n"+EditorText("CLFHelpRequiredFields");
    if(!code.empty())result+="\n"+EditorText("PropertyCode")+": "+EditorGeometry::FitLine(code,300,20);
    const bool fixed=code.find('.')!=code.npos;
    result+="\n\n"+EditorText(!known?"CLFHelpChooseDefinition":property?(required && !fixed?"CLFHelpParamsRequired":"CLFHelpNoParams"):"CLFHelpStatLayers");
    if((required || !property) && known) {
        const auto kind=stats.find("item_addclassskills")!=stats.npos?"CLFHelpClassIds":stats.find("item_addskill_tab")!=stats.npos?"CLFHelpTabIds":
            stats.find("item_singleskill")!=stats.npos || stats.find("item_nonclassskill")!=stats.npos || stats.find("item_aura")!=stats.npos?"CLFHelpSkillIds":"CLFHelpLayerIds";
        result+="\n\n"+EditorText(kind);
        result+="\n\n"+EditorText("CLFHelpCsvMatches");
    }
    if(fixed)result+="\n\n"+EditorText("CLFHelpFixedLayer");
    return result;
}
