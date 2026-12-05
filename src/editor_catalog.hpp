// Read-only definition catalogs. No Lua, native hooks, or game data writes.
std::string CatalogText(std::string key,std::string fallback) {
    if(key.empty())return fallback;
    ItemPicker::Item item{key,std::move(fallback),key};return PickerItemName(item);
}
std::string PlainStatDescription(std::string_view text) {
    std::string result;
    for(std::size_t i=0;i<text.size();++i) {
        if(text[i]!='%') {result+=text[i];continue;}
        if(i+1<text.size() && text[i+1]=='%') {++i;continue;}
        auto end=i+1;
        while(end<text.size() && std::string_view("0123456789.+- #hlLzjt").find(text[end])!=std::string_view::npos)++end;
        if(end<text.size() && std::string_view("diuoxXfFeEgGaAcCsSp").find(text[end])!=std::string_view::npos)i=end;
    }
    result=Editor::Trim(result);
    const auto start=result.find_first_not_of("+-% \t");
    return start==result.npos?std::string{}:result.substr(start);
}
std::unordered_map<std::string,std::string> StatDescriptions(const std::unordered_set<std::string>* wanted=nullptr) {
    std::unordered_map<std::string,std::string> result;
    auto file=OpenModTable(L"itemstatcost.txt");std::string line;
    if(!std::getline(file,line))return result;
    if(line.starts_with("\xEF\xBB\xBF"))line.erase(0,3);
    const auto header=TsvColumns(line);const auto nameAt=ColumnIndex(header,"Stat"),descAt=ColumnIndex(header,"descstrpos");
    if(nameAt==header.size())return result;
    while(std::getline(file,line)) {
        const auto row=TsvColumns(line);const std::string name(Cell(row,nameAt));
        if(name.empty() || (wanted && !wanted->contains(name)))continue;
        auto fallback=name;std::replace(fallback.begin(),fallback.end(),'_',' ');
        result.emplace(name,PlainStatDescription(CatalogText(std::string(Cell(row,descAt)),fallback)));
    }
    for(const auto& [stat,key]:{std::pair{"item_addclassskills","ClassSkills"},std::pair{"item_addskill_tab","TabSkills"},
        std::pair{"item_singleskill","SingleSkill"},std::pair{"item_nonclassskill","NonClassSkill"},std::pair{"item_charged_skill","ChargedSkill"}})
        result[stat]=EditorText(("CLFBonus_"+std::string(key)).c_str());
    for(const auto& [stat,key]:{std::pair{"item_skillonattack","CLFProcAttack"},std::pair{"item_skillonhit","CLFProcHit"},
        std::pair{"item_skillongethit","CLFProcGetHit"},std::pair{"item_skillonkill","CLFProcKill"},std::pair{"item_skillondeath","CLFProcDeath"},std::pair{"item_skillonlevelup","CLFProcLevel"}})result[stat]=EditorText(key);
    return result;
}
std::string DefinitionBase(std::string code) {
    const auto dot=code.find('.');return code.substr(0,dot);
}
std::string CanonicalDefinition(std::string_view kind,std::string code) {
    code=DefinitionBase(std::move(code));
    if(kind=="stat") {
        std::int32_t id{};
        if(ParseNumber(code,id))for(const auto& [name,definition]:AvailableStats)if(definition.id==id)return name;
    }
    if(kind=="property")code=CanonicalSpeedProperty(AvailableProperties,code);
    return code;
}
struct PropertyDescription {std::string title,detail,original,raw;};
PropertyDescription DescribeProperty(const std::string& name,const std::vector<PropertyStat>& stats,const std::unordered_map<std::string,std::string>& descriptions) {
        std::string detail,raw;
        std::unordered_set<std::string> seen;
        for(const auto& stat:stats)for(const auto& [statName,definition]:AvailableStats)if(definition.id==stat.stat.id) {
            const auto found=descriptions.find(statName);
            raw+=' '+statName;
            if(stat.stat.encoding==SkillEncoding::Proc)raw+=" chance to cast ctc proc";
            if(stat.stat.encoding==SkillEncoding::Charges)raw+=" charged charges";
            const auto label=found==descriptions.end()?statName:found->second;
            if(seen.insert(label).second) {if(!detail.empty())detail+=" / ";detail+=label;}break;
        }
        const auto originalDetail=detail;
        if(name=="all-stats")detail=EditorText("CLFBonus_AllAttributes");
        else if(name=="res-all")detail=EditorText("CLFBonus_AllResistances");
        else if(name=="res-all-max")detail=EditorText("CLFBonus_MaxAllResist");
        else if(name=="extra-skill-dmg%-rand")detail=EditorText("CLFBonus_SkillWeaponDamage");
        else if(name=="dmg%")detail=EditorText("CLFBonus_EnhancedDamage");
        else if(stats.size()==1 && raw.find("item_addclassskills")!=std::string::npos && !stats[0].usesParameter && stats[0].layer>=0 && stats[0].layer<8) {
            constexpr const char* keys[]{"ModStr3a","ModStr3d","ModStr3c","ModStr3b","ModStr3e","ModStre8a","ModStre8b","ModStrge9"};
            detail=PlainStatDescription(CatalogText(keys[stats[0].layer],EditorText("CLFBonus_ClassSkills")));
        }
        for(const auto& [propertyCode,key]:{std::pair{"fireskill","FireSkills"},std::pair{"coldskill","ColdSkills"},
            std::pair{"lightningskill","LightningSkills"},std::pair{"poisonskill","PoisonSkills"},std::pair{"magicskill","MagicSkills"}})
            if(name==propertyCode)detail=EditorText(("CLFBonus_"+std::string(key)).c_str());
        if(name.ends_with('%') || name=="extra-skill-dmg%-rand")detail+=" (%)";
        std::string title=(detail.empty()?name:detail)+" ("+name+")";
        for(const auto& group:SpeedPropertyGroups)if(name==group.alias && SpeedGroupEquivalent(AvailableProperties,group)) {
            title=EditorText(std::string(group.title).c_str());
            raw+=" "+std::string(group.stem)+"1 "+std::string(group.stem)+"2 "+std::string(group.stem)+"3";
        }
    return {title,detail,originalDetail,raw};
}
std::unordered_map<std::string,std::string> RulePropertyNames(const Editor::Document& document) {
    std::unordered_set<std::string> codes,statNames;
    for(const auto& rule:document.rules)for(const auto& field:rule.fields)if(field.key.starts_with("property."))codes.insert(CanonicalDefinition("property",PropertyName(field.key)));
    for(const auto& code:codes)if(const auto found=AvailableProperties.find(code);found!=AvailableProperties.end())
        for(const auto& stat:found->second)for(const auto& [name,definition]:AvailableStats)if(definition.id==stat.stat.id) {statNames.insert(name);break;}
    if(codes.empty())return {};
    const auto descriptions=StatDescriptions(&statNames);std::unordered_map<std::string,std::string> result;
    for(const auto& code:codes)if(const auto found=AvailableProperties.find(code);found!=AvailableProperties.end() && !found->second.empty()) {
        auto title=DescribeProperty(code,found->second,descriptions).title;const auto suffix=" ("+code+")";
        if(title.ends_with(suffix))title.resize(title.size()-suffix.size());
        if(!title.empty() && title!=code)result.emplace(code,std::move(title));
    }
    return result;
}
void PrepareDefinitionChoices(std::string_view kind,const std::string& code) {
    EditorChoices.clear();EditorValueScroll=0;EditorChoicePage=0;
    const auto selected=CanonicalDefinition(kind,code);
    const auto descriptions=StatDescriptions();
    const auto add=[&](const std::string& value,std::string title,std::string search,ItemPicker::Group group) {
        EditorChoices.push_back({value,std::move(title),value==selected,ItemPicker::Fold(search+" "+value),group});
    };
    if(kind=="stat")for(const auto& [name,stat]:AvailableStats) {
        const auto found=descriptions.find(name);
        const auto description=found==descriptions.end()?name:found->second;
        const auto title=description+" ("+std::to_string(stat.id)+")";
        add(name,title,title+" "+name,ItemPicker::Group::Stats);
        auto& choice=EditorChoices.back();choice.catalogRank=DefinitionGroup(name);choice.catalogGroup="CLFDefGroup_"+std::string(DefinitionGroups[choice.catalogRank]);
    } else for(const auto& [name,stats]:AvailableProperties)if(!stats.empty()) {
        if(CanonicalSpeedProperty(AvailableProperties,name)!=name)continue;
        const auto description=DescribeProperty(name,stats,descriptions);
        const auto& title=description.title;const auto& detail=description.detail;const auto& originalDetail=description.original;const auto& raw=description.raw;
        add(name,title,detail+" "+originalDetail+raw,ItemPicker::Group::Properties);
        auto& choice=EditorChoices.back();choice.catalogRank=DefinitionGroup(raw);choice.catalogGroup="CLFDefGroup_"+std::string(DefinitionGroups[choice.catalogRank]);
    }
    EditorItemDataAvailable=!EditorChoices.empty();
    std::sort(EditorChoices.begin(),EditorChoices.end(),[](const auto& a,const auto& b){return a.catalogRank==b.catalogRank?ItemPicker::Fold(a.title)<ItemPicker::Fold(b.title):a.catalogRank<b.catalogRank;});
    if(!selected.empty() && std::none_of(EditorChoices.begin(),EditorChoices.end(),[&](const auto& choice){return choice.value==selected;}))
        add(selected,selected,selected,ItemPicker::Group::Custom);
}
bool RecordQualityAllowed(const Editor::Rule& rule,std::string_view quality) {
    for(const auto& field:rule.fields)if(field.key=="qualities") {
        auto expression=std::string_view(field.value);
        if(expression.starts_with('[') && expression.ends_with(']'))expression=expression.substr(1,expression.size()-2);
        for(const auto& value:SplitValues(expression)) {
            const auto name=Editor::Unquote(value);std::int32_t id{};
            if(name==quality || (ParseNumber(name,id) && id>0 && id<static_cast<std::int32_t>(QualityNames.size()) && QualityNames[id]==quality))return true;
        }
        return false;
    }
    return true;
}
bool RecordQualityAllowed(std::string_view quality) {
    return Draft.rule>=Draft.document.rules.size() || RecordQualityAllowed(Draft.document.rules[Draft.rule],quality);
}
template<class Visitor>
void VisitIndexRecords(const wchar_t* filename,ItemPicker::Group group,Visitor visitor) {
    auto file=OpenModTable(filename);std::string line;
    if(!std::getline(file,line))return;
    if(line.starts_with("\xEF\xBB\xBF"))line.erase(0,3);
    const auto header=TsvColumns(line);
    const auto nameAt=group==ItemPicker::Group::InferiorRecords?ColumnIndex(header,"Name"):ColumnIndex(header,"index");
    const auto idAt=std::min(ColumnIndex(header,"*ID"),ColumnIndex(header,"*Id"));
    const auto baseAt=group==ItemPicker::Group::UniqueRecords?ColumnIndex(header,"code"):ColumnIndex(header,"item");
    const auto tintAt=ColumnIndex(header,"invtransform");
    if(nameAt==header.size())return;
    std::int32_t ordinal{};
    while(std::getline(file,line)) {
        const auto row=TsvColumns(line);const std::string name(Cell(row,nameAt));
        if(name.empty() || name=="Expansion")continue;
        std::int32_t id=ordinal++;
        if(idAt<header.size() && (!ParseNumber(Cell(row,idAt),id) || id<0))continue;
        visitor(std::to_string(id),name,std::string(Cell(row,baseAt)),std::string(Cell(row,tintAt)));
    }
}
struct IndexDisplayName {std::string name,quality;};
using IndexDisplayNames=std::unordered_map<std::string,std::vector<IndexDisplayName>>;
bool IndexChoiceRepresents(const EditorChoice& choice,std::string_view value) {
    RecordIndexSelector selected,record;
    return ParseRecordIndexSelector(value,selected) && ParseRecordIndexSelector(choice.value,record)
        && selected.id==record.id && (selected.quality==Quality::Unknown || selected.quality==record.quality);
}
IndexDisplayNames ReadRuleIndexNames(const Editor::Document& document) {
    std::unordered_set<std::string> wanted;
    for(const auto& rule:document.rules)for(const auto& field:rule.fields)if(field.key=="index")
        for(const auto& value:SplitValues(ArrayDisplay(field.value))) {
            RecordIndexSelector selector;if(ParseRecordIndexSelector(value,selector))wanted.insert(std::to_string(selector.id));
        }
    IndexDisplayNames result;
    if(wanted.empty())return result;
    const auto read=[&](const wchar_t* filename,ItemPicker::Group group,const char* quality) {
        VisitIndexRecords(filename,group,[&](const std::string& id,const std::string& name,const std::string&,const std::string&) {
            if(wanted.contains(id))result[id].push_back({CatalogText(name,name),quality});
        });
    };
    // One bounded metadata scan per rule-list render, with localization only for
    // the selected IDs. This never builds or changes the native Index picker.
    read(L"uniqueitems.txt",ItemPicker::Group::UniqueRecords,"unique");
    read(L"setitems.txt",ItemPicker::Group::SetRecords,"set");
    read(L"lowqualityitems.txt",ItemPicker::Group::InferiorRecords,"inferior");
    return result;
}
std::string IndexFieldDisplay(const Editor::Field& field,const Editor::Rule& rule,const IndexDisplayNames& names) {
    std::string result;
    for(const auto& value:SplitValues(ArrayDisplay(field.value))) {
        RecordIndexSelector selector;std::string display;
        const auto found=ParseRecordIndexSelector(value,selector)?names.find(std::to_string(selector.id)):names.end();
        std::unordered_set<std::string> shown;
        if(found!=names.end())for(const auto& entry:found->second)if(RecordQualityAllowed(rule,entry.quality)
            && (selector.quality==Quality::Unknown || selector.quality==ParseQuality(entry.quality)) && shown.insert(entry.name).second) {
            if(!display.empty())display+=" / ";
            display+=entry.name;
        }
        if(!result.empty())result+=", ";
        result+=display.empty()?value:display;
    }
    return result;
}
bool ReadTintLayout(ItemPicker::TintCatalog& catalog,std::string layout,std::unordered_set<std::string>& visiting,unsigned depth=0) {
    layout=TypeNameKey(layout);std::replace(layout.begin(),layout.end(),'\\','/');
    for(const auto prefix:{"data/global/ui/layouts/","global/ui/layouts/"})if(layout.starts_with(prefix)) {layout.erase(0,std::strlen(prefix));break;}
    if(depth>8 || layout.empty() || layout.size()>256 || layout.find("..")!=layout.npos
        || layout.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789/_-. ")!=layout.npos || !layout.ends_with(".json") || layout.starts_with('/'))return false;
    if(!visiting.insert(layout).second)return false;
    const auto fileName=L"global/ui/layouts/"+std::wstring(layout.begin(),layout.end());
    auto file=OpenModData(fileName);
    if(!file.is_open()) {visiting.erase(layout);return layout=="globaldatahd.json" || layout=="globaldata.json";}
    const std::string source{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
    const auto root=ItemPicker::TintJson::Reader(source).Parse();if(!root || root->kind!=ItemPicker::TintJson::Value::Object)return false;
    if(const auto base=root->Get("basedOn");base && (base->kind!=ItemPicker::TintJson::Value::String
        || !ReadTintLayout(catalog,TypeNameKey(base->text),visiting,depth+1)))return false;
    if(const auto fields=ItemPicker::TintJson::HelperFields(*root))catalog.Apply(*fields);
    visiting.erase(layout);return true;
}
bool EditorTintWarning{};
ItemPicker::TintCatalog ReadPreviewTints() {
    ItemPicker::TintCatalog catalog(EditorTintDefaults);std::unordered_set<std::string> visiting;
    if(!ReadTintLayout(catalog,"globaldatahd.json",visiting))catalog.valid=false;
    auto codes=OpenModTable(L"colors.txt");if(codes.is_open() && !catalog.SetColorCodes(codes))catalog.valid=false;
    if(!catalog.valid && !EditorTintWarning) {
        if(Context)Context->LogWarn("Custom Loot Filter could not read preview color definitions. Item previews will remain untinted; check globaldatahd.json and colors.txt.");EditorTintWarning=true;
    }
    return catalog;
}
struct RecordArtwork {
    std::unordered_map<std::string,ItemPicker::Item> bases;
    std::unordered_map<std::string,std::string> items,uniques,sets,defaults;
    std::unordered_set<std::string> knownImages;
    mutable std::unordered_map<std::string,bool> checkedImages;
    ItemPicker::TintCatalog tints{ReadPreviewTints()};
    static auto Load(const wchar_t* file,const char* field="asset",bool codes=true) {
        auto input=OpenModData(file);const std::string text{std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>()};
        return ItemPicker::ArtReader(text,field,codes).Read();
    }
    RecordArtwork():items(Load(L"hd/items/items.json")),uniques(Load(L"hd/items/uniques.json","normal",false)),
        sets(Load(L"hd/items/sets.json","normal",false)),defaults(ItemPicker::ArtReader(EditorIndexArt,"asset",false).Read()) {
        for(auto& item:ReadPickerItems()) {const auto code=item.code;bases.try_emplace(code,std::move(item));}
        for(const auto& [key,path]:defaults)knownImages.insert(path);
        for(const auto& [code,item]:bases)if(const auto image=items.find(code);image!=items.end())
            knownImages.insert("items/"+PickerImageCategory(item)+"/"+image->second);
    }
    bool Available(const std::string& image) const {
        if(knownImages.contains(image))return true;
        if(const auto found=checkedImages.find(image);found!=checkedImages.end())return found->second;
        const auto path=L"hd/global/ui/"+std::wstring(image.begin(),image.end())+L".sprite";
        const bool available=OpenModData(path).is_open();checkedImages.emplace(image,available);return available;
    }
    void Apply(EditorChoice& choice,const std::string& code,const std::string& name,ItemPicker::Group group,std::string_view color={}) const {
        choice.image.clear();choice.imageVariants.clear();choice.tint.reset();choice.variantTints.clear();
        const auto prefix=group==ItemPicker::Group::UniqueRecords?"unique":group==ItemPicker::Group::SetRecords?"set":"inferior";
        RecordIndexSelector selector;
        choice.previewKey=std::string(prefix)+":"+(ParseRecordIndexSelector(choice.value,selector)?std::to_string(selector.id):choice.value);
        const auto found=bases.find(code);if(found==bases.end())return;
        const auto& item=found->second;std::string image;
        if(const auto base=items.find(code);base!=items.end())image="items/"+PickerImageCategory(item)+"/"+base->second;
        const auto slug=ItemPicker::RecordArtKey(name);
        if(const auto base=defaults.find(std::string(prefix)+"_"+slug);base!=defaults.end())image=base->second;
        const auto& custom=group==ItemPicker::Group::SetRecords?sets:uniques;
        if(const auto override=custom.find(slug);override!=custom.end()) {
            const auto candidate="items/"+PickerImageCategory(item)+"/"+override->second;
            if(Available(candidate))image=candidate;
        }
        if(!image.empty()) {
            ApplyPickerImage(choice,item,std::move(image));
            choice.tint=tints.Resolve(choice.image,item.inventoryTransform,color);
            for(const auto& variant:choice.imageVariants)choice.variantTints.push_back(tints.Resolve(variant,item.inventoryTransform,color));
        }
    }
};
void AddRecordChoices(const wchar_t* filename,ItemPicker::Group group,const std::vector<std::string>& selected,const RecordArtwork& artwork) {
    VisitIndexRecords(filename,group,[&](const std::string& value,const std::string& name,const std::string& base,const std::string& color) {
        const auto displayName=CatalogText(name,name);
        const auto title=displayName+(base.empty()?"":" ["+base+"]")+" ("+value+")";
        const auto quality=group==ItemPicker::Group::UniqueRecords?Quality::Unique:group==ItemPicker::Group::SetRecords?Quality::Set:Quality::Inferior;
        EditorChoices.push_back({RecordIndexSelectorText({std::stoi(value),quality}),title,false,
            ItemPicker::Fold(title+" "+name+" "+PickerGroupTitle(group)),group});
        auto& choice=EditorChoices.back();choice.checked=std::any_of(selected.begin(),selected.end(),[&](const auto& entry){return IndexChoiceRepresents(choice,entry);});
        choice.name=displayName;artwork.Apply(choice,base,name,group,color);
    });
}
void PrepareIndexChoices(const std::vector<std::string>& selected) {
    const RecordArtwork artwork;
    if(RecordQualityAllowed("unique"))AddRecordChoices(L"uniqueitems.txt",ItemPicker::Group::UniqueRecords,selected,artwork);
    if(RecordQualityAllowed("set"))AddRecordChoices(L"setitems.txt",ItemPicker::Group::SetRecords,selected,artwork);
    if(RecordQualityAllowed("inferior"))AddRecordChoices(L"lowqualityitems.txt",ItemPicker::Group::InferiorRecords,selected,artwork);
    EditorItemDataAvailable=!EditorChoices.empty();
    std::sort(EditorChoices.begin(),EditorChoices.end(),[](const auto& a,const auto& b){return a.group==b.group?a.search<b.search:a.group<b.group;});
}
