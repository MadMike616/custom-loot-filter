// Combined Excluded Areas editor; runtime TOML keys remain backward compatible.
std::string AreaSelectionSummary(const std::string& value) {
    if(Editor::Trim(value).empty())return EditorText("CLFNoAreaExclusions");
    const auto choices=ReadAreaChoices();std::string names;
    for(const auto& part:SplitValues(value)) {
        const auto id=Editor::Unquote(part);
        const auto found=std::find_if(choices.begin(),choices.end(),[&](const auto& c){return c.value==id;});
        if(!names.empty())names+="\n";
        names+=found==choices.end()?id:found->title;
    }
    return names;
}
std::string AreaRuleSummary(const Editor::Rule& rule) {
    std::string ids;bool towns{};
    for(const auto& field:rule.fields) {
        if(field.key=="exclude_areas")ids=ArrayDisplay(field.value);
        else if(field.key=="exclude_towns")towns=Editor::Trim(field.value)=="true";
    }
    auto names=ids.empty()?std::string{}:AreaSelectionSummary(ids);
    std::replace(names.begin(),names.end(),'\n',',');
    if(towns)names=EditorText("CLFTowns")+(names.empty()?"":", "+names);
    return names.empty()?EditorText("CLFNone"):names;
}
void SaveAreaField(Editor::Document& document,bool remove) {
    auto& fields=document.rules.at(Draft.rule).fields;
    std::erase_if(fields,[](const auto& field){return field.key=="exclude_towns" || field.key=="exclude_areas";});
    if(remove)return;
    if(Draft.excludeAreaTowns)fields.push_back({"exclude_towns","=","true",{}});
    if(!Editor::Trim(EditorInputText("Value")).empty())fields.push_back({"exclude_areas","=",ArrayExpression(EditorInputText("Value"),true),{}});
}
