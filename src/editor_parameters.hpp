// Named property parameters come only from the active mod's loose tables.
struct ParameterSpec {ParameterKind kind{};int classId{-1};std::string tabProperty;};
std::string StatName(int id) {
    for(const auto& [name,stat]:AvailableStats)if(stat.id==id)return name;
    return {};
}
ParameterSpec BonusParameters(std::string_view kind,const std::string& rawCode) {
    const auto code=CanonicalDefinition(kind,rawCode);
    std::string name;int layer=-1;bool parameter=true;
    if(kind=="stat")name=code;
    else {
        const auto found=AvailableProperties.find(code);
        if(found==AvailableProperties.end() || found->second.size()!=1)return {};
        const auto& stat=found->second[0];
        if(stat.stat.encoding!=SkillEncoding::Plain)return {ParameterKind::Skills};
        name=StatName(stat.stat.id);layer=stat.layer;parameter=stat.usesParameter;
    }
    if(parameter) {
        if(name=="item_nonclassskill" || name=="item_singleskill" || name=="item_aura")return {ParameterKind::Skills};
        if(name=="item_addskill_tab")return {ParameterKind::Trees};
        if(name=="item_addclassskills")return {ParameterKind::Classes};
    } else if(name=="item_addclassskills" && layer>=0 && layer<16) {
        for(const auto& [property,stats]:AvailableProperties)if(stats.size()==1 && stats[0].usesParameter && StatName(stats[0].stat.id)=="item_addskill_tab")
            return {ParameterKind::ClassScope,layer,property};
    }
    return {};
}
SkillEncoding PropertySkillEncoding(const std::string& rawCode) {
    const auto found=AvailableProperties.find(CanonicalDefinition("property",rawCode));
    return found!=AvailableProperties.end() && found->second.size()==1?found->second[0].stat.encoding:SkillEncoding::Plain;
}
bool PresenceSkillProperty() {return Draft.kind=="property" && PropertySkillEncoding(EditorInputText("Code"))!=SkillEncoding::Plain;}
bool SeparateBonusPicker() {
    if(Draft.kind!="property")return false;
    const auto code=CanonicalDefinition("property",EditorInputText("Code"));
    return code=="oskill" || code=="skill" || (code=="skilltab" && !Draft.classBonusScope) || PresenceSkillProperty();
}
ParameterSpec PropertyParameters() {return BonusParameters(Draft.kind,EditorInputText("Code"));}
struct ParameterClass {int id{};std::string code,name,all;std::array<std::string,3> trees;};
std::vector<ParameterClass> ParameterClasses() {
    std::vector<ParameterClass> result;auto file=OpenModTable(L"charstats.txt");std::string line;
    if(!std::getline(file,line))return result;
    if(line.starts_with("\xEF\xBB\xBF"))line.erase(0,3);
    const auto header=TsvColumns(line);const auto nameAt=ColumnIndex(header,"class"),allAt=ColumnIndex(header,"StrAllSkills");
    const std::array treeAt{ColumnIndex(header,"StrSkillTab1"),ColumnIndex(header,"StrSkillTab2"),ColumnIndex(header,"StrSkillTab3")};
    if(nameAt==header.size())return result;
    while(result.size()<16 && std::getline(file,line)) {
        const auto row=TsvColumns(line);const std::string name(Cell(row,nameAt));
        if(name.empty() || name=="Expansion")continue;
        ParameterClass entry;entry.id=static_cast<int>(result.size());entry.code=TypeNameKey(name).substr(0,3);
        entry.name=CatalogText(name,name);entry.all=PlainStatDescription(CatalogText(std::string(Cell(row,allAt)),entry.name+" - "+EditorText("CLFBonus_ClassSkills")));
        for(int i=0;i<3;++i) {
            const auto key=Cell(row,treeAt[i]);
            if(!key.empty())entry.trees[i]=PlainStatDescription(CatalogText(std::string(key),std::string(key)));
        }
        result.push_back(std::move(entry));
    }
    return result;
}
const char* ParameterTitle(ParameterKind kind) {
    return kind==ParameterKind::Skills?"CLFChooseSkills":kind==ParameterKind::Trees?"CLFChooseTrees":kind==ParameterKind::Classes?"CLFChooseClasses":"CLFChooseBonus";
}
std::vector<EditorChoice> BuildParameterChoices(ParameterSpec spec,const std::string& code,const std::string& params,bool chargedPicker=false) {
    std::vector<EditorChoice> choices;
    auto selected=SplitValues(params);
    std::erase_if(selected,[](const auto& value){return value.empty();});
    const auto dot=code.find('.');
    if(selected.empty() && dot!=code.npos)selected.push_back(code.substr(dot+1));
    const auto classes=ParameterClasses();
    const auto add=[&](std::string value,std::string title,int group,std::string groupName) {
        EditorChoice choice{value,title,std::find(selected.begin(),selected.end(),value)!=selected.end(),ItemPicker::Fold(title+" "+value+" "+groupName)};
        choice.catalogRank=group;choice.catalogGroup=std::move(groupName);choices.push_back(std::move(choice));
    };
    if(spec.kind==ParameterKind::Skills) {
        std::unordered_map<std::string,std::string> names;auto desc=OpenModTable(L"skilldesc.txt");std::string line;
        if(std::getline(desc,line)) {
            if(line.starts_with("\xEF\xBB\xBF"))line.erase(0,3);
            const auto header=TsvColumns(line);const auto key=ColumnIndex(header,"skilldesc"),name=ColumnIndex(header,"str name");
            while(names.size()<8192 && std::getline(desc,line)) {const auto row=TsvColumns(line);if(!Cell(row,key).empty())names.emplace(std::string(Cell(row,key)),std::string(Cell(row,name)));}
        }
        auto skills=OpenModTable(L"skills.txt");
        if(std::getline(skills,line)) {
            if(line.starts_with("\xEF\xBB\xBF"))line.erase(0,3);
            const auto header=TsvColumns(line);const auto idAt=std::min(ColumnIndex(header,"*Id"),ColumnIndex(header,"Id"));
            const auto nameAt=ColumnIndex(header,"skill"),descAt=ColumnIndex(header,"skilldesc"),classAt=ColumnIndex(header,"charclass");
            const auto passiveAt=ColumnIndex(header,"passive"),auraAt=ColumnIndex(header,"aura");
            if(chargedPicker && (passiveAt==header.size() || auraAt==header.size()))return choices;
            std::unordered_set<int> ids;
            while(choices.size()<8192 && std::getline(skills,line)) {
                const auto row=TsvColumns(line);int id{};
                if(!ParseNumber(Cell(row,idAt),id) || id<0 || id>65535 || !ids.insert(id).second || Cell(row,nameAt).empty())continue;
                if(chargedPicker && (Cell(row,passiveAt)=="1" || Cell(row,auraAt)=="1"))continue;
                const auto found=names.find(std::string(Cell(row,descAt)));
                auto name=CatalogText(found==names.end()?"":found->second,std::string(Cell(row,nameAt)));
                auto group=std::find_if(classes.begin(),classes.end(),[&](const auto& c){return c.code==Cell(row,classAt);});
                add(std::to_string(id),name,group==classes.end()?99:group->id,group==classes.end()?EditorText("CLFOtherSkills"):group->name);
                choices.back().search+=' '+ItemPicker::Fold(Cell(row,nameAt));
            }
        }
    } else for(const auto& c:classes) {
        if(spec.kind==ParameterKind::ClassScope && c.id!=spec.classId)continue;
        if(spec.kind==ParameterKind::Classes)add(std::to_string(c.id),c.name,c.id,c.name);
        else {
            if(spec.kind==ParameterKind::ClassScope) {add("all",c.all,c.id,c.name);choices.back().checked=selected.empty();}
            for(int i=0;i<3;++i)if(!c.trees[i].empty())add(std::to_string(c.id*8+i),c.trees[i],c.id,c.name);
        }
    }
    for(const auto& value:selected)if(!chargedPicker && std::none_of(choices.begin(),choices.end(),[&](const auto& c){return c.value==value;}))
        add(value,value,100,PickerGroupTitle(ItemPicker::Group::Custom));
    std::sort(choices.begin(),choices.end(),[kind=spec.kind](const auto& a,const auto& b) {
        // Class scope is a four-cell grid: the class-wide option owns the
        // upper-left cell regardless of localized alphabetical order.
        if(kind==ParameterKind::ClassScope && (a.value=="all")!=(b.value=="all"))return a.value=="all";
        return a.catalogRank==b.catalogRank?ItemPicker::Fold(a.title)<ItemPicker::Fold(b.title):a.catalogRank<b.catalogRank;
    });
    return choices;
}
void PrepareParameterChoices(ParameterSpec spec) {
    EditorChoices=BuildParameterChoices(spec,EditorInputText("Code"),EditorInputText("Params"),Draft.kind=="property" && PropertySkillEncoding(EditorInputText("Code"))==SkillEncoding::Charges);
    if(PresenceSkillProperty())std::erase_if(EditorChoices,[](const auto& c){std::int32_t id{};return !ParseNumber(c.value,id) || id>1023;});
    EditorValueScroll=0;EditorChoicePage=0;EditorItemDataAvailable=!EditorChoices.empty();
}
std::string ParameterSummary(ParameterSpec spec) {
    const auto choices=EditorChoices;const auto scroll=EditorValueScroll;const auto page=EditorChoicePage;
    const bool available=EditorItemDataAvailable;
    EditorChoices=BuildParameterChoices(spec,EditorInputText("Code"),EditorInputText("Params"));std::string result;int count{};
    for(const auto& c:EditorChoices)if(c.checked) {if(count++<3) {if(!result.empty())result+=", ";result+=c.title;}}
    if(count>3)result+="...";
    if(count)result=EditorText("CLFSelected")+": "+std::to_string(count)+"\n"+result;
    EditorChoices=choices;EditorValueScroll=scroll;EditorChoicePage=page;
    EditorItemDataAvailable=available;
    return result.empty()?EditorText("CLFNoParametersChosen"):result;
}
void OpenParameterPicker() {
    EditorWantedFocus="Search";
    const auto spec=PropertyParameters();if(spec.kind==ParameterKind::None)return;
    Draft.parameterKind=spec.kind;Draft.parameterTabProperty=spec.tabProperty;
    Draft.manualParameters=false;
    PrepareParameterChoices(spec);EditorAppliedSearch.clear();EditorSelectedOnly=EditorSelectedOnlyAutomatic=false;EditorSetInput("Search","");
    Draft.page=EditorPage::Parameters;
}

// Inline choices retain their class scope while the selected tree changes the
// underlying property code. A new field or catalog choice starts a new scope.
ParameterSpec InlineBonusSpec;
std::string InlineBonusCode,InlineClassProperty;
void ResetInlineBonus() {Draft.classBonusScope=false;InlineBonusSpec={};InlineBonusCode.clear();InlineClassProperty.clear();EditorInlinePage=0;EditorAppliedSearch.clear();EditorSetInput("Search","");}
void PrepareInlineBonus(ParameterSpec spec) {
    const auto code=EditorInputText("Code");
    const bool newScope=code!=InlineBonusCode;
    if(newScope) {InlineBonusSpec=spec;InlineBonusCode=code;InlineClassProperty=code;EditorInlinePage=0;}
    spec=InlineBonusSpec;InlineBonusNeedsClass=spec.kind==ParameterKind::Trees || spec.kind==ParameterKind::Skills;
    auto params=EditorInputText("Params");
    if(Draft.kind=="stat" && params.empty() && code.find('.')==code.npos)params="0";
    EditorInlineChoices=BuildParameterChoices(spec,code,params);
    if(newScope && EditorAppliedSearch.empty())if(const auto selected=std::find_if(EditorInlineChoices.begin(),EditorInlineChoices.end(),[](const auto& c){return c.checked;});selected!=EditorInlineChoices.end())EditorInlinePage=(selected-EditorInlineChoices.begin())/6;
    EditorInlineVisible.clear();
    for(std::size_t i=0;i<EditorInlineChoices.size();++i)if((spec.kind==ParameterKind::ClassScope && EditorInlineChoices[i].value=="all") || ItemPicker::Matches(EditorInlineChoices[i].search,EditorAppliedSearch))EditorInlineVisible.push_back(i);
    EditorInlinePages=std::max<std::size_t>(1,(EditorInlineVisible.size()+5)/6);
    EditorInlinePage=std::min(EditorInlinePage,EditorInlinePages-1);
}
bool SelectInlineBonus(std::size_t index) {
    if(index>=EditorInlineChoices.size())return false;
    const auto value=EditorInlineChoices[index].value;
    auto code=CanonicalDefinition(Draft.kind,EditorInputText("Code"));
    if(InlineBonusSpec.kind==ParameterKind::ClassScope) {
        Draft.classBonusScope=true;code=value=="all"?InlineClassProperty:InlineBonusSpec.tabProperty;
    }
    EditorSetInput("Code",code);InlineBonusCode=code;
    EditorSetInput("Params",value=="all"?"":value);EditorSetInput("Count","1");
    Draft.fieldErrors.erase("Params");Draft.fieldErrors.erase("Count");
    return true;
}
struct FriendlyBonusNames {
    std::unordered_map<int,std::vector<EditorChoice>> catalogs;
    std::pair<std::string,std::string> Describe(const Editor::Field& field) {
        const auto kind=field.key.starts_with("property.")?"property":"stat";
        const auto code=PropertyName(field.key);auto spec=BonusParameters(kind,code);
        if(spec.kind==ParameterKind::None || spec.kind==ParameterKind::ClassScope)return {};
        std::string params,expression=Editor::Unquote(field.value),minimum="1";
        if(field.value.starts_with('{') && field.value.ends_with('}'))for(const auto& part:SplitValues(std::string_view(field.value).substr(1,field.value.size()-2))) {
            const auto entry=Editor::ReadField(part);
            if(entry.key=="params")params=ArrayDisplay(entry.value);
            else if(entry.key=="value")expression=Editor::Unquote(entry.value);
            else if(entry.key=="min_matches")minimum=entry.value;
        }
        if(params.empty())if(const auto dot=code.find('.');dot!=code.npos)params=code.substr(dot+1);
        if(params.empty() && std::string_view(kind)=="stat")params="0";
        const auto selected=SplitValues(params);if(selected.empty())return {};
        const auto cacheKey=static_cast<int>(spec.kind);
        if(!catalogs.contains(cacheKey))catalogs.emplace(cacheKey,BuildParameterChoices(spec,"",""));
        const auto& choices=catalogs.at(cacheKey);std::string title;
        for(const auto& id:selected) {
            if(!title.empty())title+=", ";
            const auto found=std::find_if(choices.begin(),choices.end(),[&](const auto& c){return c.value==id;});
            if(found==choices.end())title+=EditorText("Parameters")+": "+id;
            else {title+=found->title;if(spec.kind==ParameterKind::Trees || spec.kind==ParameterKind::Skills)title+=" ("+found->catalogGroup+")";}
        }
        if(selected.size()>1) {
            auto match=EditorText(minimum=="1"?"CLFAnySelected":minimum==std::to_string(selected.size())?"CLFAllSelected":"CLFSelectedCustom");
            if(const auto at=match.find("{count}");at!=match.npos)match.replace(at,7,minimum);
            title=match+": "+title;
        }
        if(std::string_view(kind)=="property" && PropertySkillEncoding(code)!=SkillEncoding::Plain) {
            const auto names=StatDescriptions();const auto found=AvailableProperties.find(CanonicalDefinition("property",code));
            if(found!=AvailableProperties.end())if(const auto description=names.find(StatName(found->second[0].stat.id));description!=names.end())title=description->second+": "+title;
            return {title,EditorText("CLFPresent")};
        }
        return {title,field.op=="="?expression:field.op+" "+expression};
    }
};
