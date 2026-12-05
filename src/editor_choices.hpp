// Included after the editor's field parsing helpers.
bool HasChoices(std::string_view kind) noexcept {
    return kind=="exclude_areas" || kind=="codes" || kind=="exclude_codes" || kind=="index" || kind=="itype" || kind=="qualities" || kind=="sockets" || kind=="rarity" || kind=="item_color" || kind=="border";
}
bool IsCodeField(std::string_view kind) noexcept {return kind=="codes" || kind=="exclude_codes";}
bool IsSearchChoiceField(std::string_view kind) noexcept {return IsCodeField(kind) || kind=="index";}
bool MultipleChoices(std::string_view kind) noexcept {return kind!="item_color" && kind!="border";}
std::vector<ItemPicker::Item> ReadPickerItems() {
    std::vector<ItemPicker::Item> items;
    for(const auto& [filename,group]:{std::pair{L"weapons.txt",ItemPicker::Group::Weapons},
        std::pair{L"armor.txt",ItemPicker::Group::BodyArmor},std::pair{L"misc.txt",ItemPicker::Group::Other}}) {
        auto file=OpenModTable(filename);ItemPicker::ReadTable(file,items,group);
    }
    return items;
}
std::string PickerGroupTitle(ItemPicker::Group group) {
    if(group>=ItemPicker::Group::QuestAct1 && group<=ItemPicker::Group::QuestAct5)
        return EditorText("CLFGroup_Quest")+" - "+EditorText("CLFAct")+" "+std::to_string(static_cast<int>(group)-static_cast<int>(ItemPicker::Group::QuestAct1)+1);
    return EditorText(("CLFGroup_"+std::string(ItemPicker::GroupKeys[static_cast<std::size_t>(group)])).c_str());
}
std::string PickerItemName(const ItemPicker::Item& item) {
    std::string result=item.name;
    if(item.code=="cjw")result=EditorText("CLFColossalJewel");if(item.code=="je1")result=EditorText("CLFCraftingJewel");
    if(item.code=="aq1")result=EditorText("CLFMagicArrows");if(item.code=="bq1")result=EditorText("CLFMagicBolts");
    if(Localization)for(const auto& key:{item.nameKey,item.code}) {
        const auto lookup="d2r:"+key;std::array<char,512> text{};std::uint32_t required{};
        const auto own=ModLocalizationKey(key);
        auto status=Localization->getStringByKey(Context,own.data(),text.data(),static_cast<std::uint32_t>(text.size()),&required);
        if(status!=D2RL::Localization::Result::Success)status=Localization->getStringByKey(Context,lookup.c_str(),text.data(),static_cast<std::uint32_t>(text.size()),&required);
        if(status
            ==D2RL::Localization::Result::Success && required>1 && required<=text.size() && !text[required-1]) {
            PrepareNoticeName(text.data(),required-1);
            if(text[0] && text.data()!=lookup && text.data()!=own.data()) {result=text.data();break;}
        }
    }
    for(auto& c:result)if(c=='\n'||c=='\r'||c=='\t')c=' ';
    if(result.size()>1024) {std::size_t end=1024;while(end && (static_cast<unsigned char>(result[end])&0xc0)==0x80)--end;result.resize(end);}
    if(result.empty() || !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,result.data(),static_cast<int>(result.size()),nullptr,0))return item.code;
    return result;
}
#include "editor_catalog_groups.hpp"
bool EditorItemDataAvailable{};
std::string PickerImageCategory(const ItemPicker::Item& item) {
    return item.fallback==ItemPicker::Group::Weapons?"weapon":item.fallback==ItemPicker::Group::BodyArmor?"armor":"misc";
}
void ApplyPickerImage(EditorChoice& choice,const ItemPicker::Item& item,std::string image) {
    choice.image=std::move(image);choice.imageWidth=item.width;choice.imageHeight=item.height;choice.imageVariants.clear();
    choice.tint.reset();choice.variantTints.clear();
    // The numbered companions are jewel appearances; the unnumbered image is a diamond.
    if((item.code=="jew" || item.code=="cjw") && choice.image=="items/misc/gem/perfect_diamond")
        for(int variant=1;variant<=6;++variant)choice.imageVariants.push_back(choice.image+std::to_string(variant));
}
void AddPickerItems(const std::vector<std::string>& selected) {
    const auto items=ReadPickerItems();EditorItemDataAvailable=!items.empty();
    auto artFile=OpenModData(L"hd/items/items.json");
    const std::string artText{std::istreambuf_iterator<char>(artFile),std::istreambuf_iterator<char>()};
    const auto assets=ItemPicker::ArtReader(artText).Read();
    std::unordered_map<std::string,const ItemPicker::Item*> byCode;
    for(const auto& item:items)byCode.try_emplace(item.code,&item);
    std::unordered_map<std::string,std::size_t> seen;
    for(const auto& item:items) {
        if(ItemPicker::Hidden(item.code))continue;
        const auto [existing,inserted]=seen.emplace(item.code,EditorChoices.size());
        if(!inserted) {EditorChoices[existing->second].search+=' '+ItemPicker::Fold(item.name);continue;}
        const auto name=PickerItemName(item);
        const auto group=ItemPicker::Classify(item,&AvailableTypes);
        EditorChoices.push_back({item.code,name+" ("+item.code+")",
            std::find(selected.begin(),selected.end(),item.code)!=selected.end(),
            ItemPicker::Fold(name+" "+item.code+" "+item.name+" "+PickerGroupTitle(group)),group});
        auto& choice=EditorChoices.back();choice.name=name;choice.sortFamily=ItemPicker::Fold(name);
        choice.imageWidth=item.width;choice.imageHeight=item.height;
        if(const auto art=assets.find(item.code);art!=assets.end()) {
            ApplyPickerImage(choice,item,"items/"+PickerImageCategory(item)+"/"+art->second);
        }
        if(const auto order=ItemPicker::Logical(item.code))choice.logicalRank=order->rank;
        if(group==ItemPicker::Group::CollectorStatues && item.code.starts_with('s')) {
            std::int32_t rank{};if(ParseNumber(std::string_view(item.code).substr(1),rank))choice.logicalRank=rank;
        }
        if(!item.normal.empty())if(const auto normal=byCode.find(item.normal);normal!=byCode.end()) {
            choice.sortFamily=ItemPicker::Fold(PickerItemName(*normal->second));
            choice.tier=item.code==item.normal?0:item.code==item.exceptional?1:item.code==item.elite?2:3;
            if((item.fallback==ItemPicker::Group::Weapons || item.fallback==ItemPicker::Group::BodyArmor) && choice.tier<3
                && ((!item.exceptional.empty() && item.exceptional!=item.normal && byCode.contains(item.exceptional))
                    || (!item.elite.empty() && item.elite!=item.normal && byCode.contains(item.elite))))
                choice.tierFamily=item.normal;
        }
        if(group==ItemPicker::Group::Gems) {
            choice.sortFamily=item.type; // gem color is independent of the grade prefix/localization
            if(item.type2.size()==4 && item.type2.starts_with("gem") && item.type2[3]>='0'&&item.type2[3]<='9')choice.tier=item.type2[3]-'0';
        }
        if(group==ItemPicker::Group::Potions) {
            const auto [column,rank]=ItemPicker::PotionPosition(item);choice.potionColumn=column;choice.potionRank=rank;
        }
    }
    std::sort(EditorChoices.begin(),EditorChoices.end(),[](const auto& a,const auto& b){
        if(a.group!=b.group)return a.group<b.group;
        if(a.logicalRank!=b.logicalRank)return a.logicalRank<b.logicalRank;
        if(a.group==ItemPicker::Group::Runes) {
            const auto x=ItemPicker::RuneOrder(a.value),y=ItemPicker::RuneOrder(b.value);
            if(x!=y)return x<y;
            return a.value<b.value;
        }
        if(a.group==ItemPicker::Group::Potions) {
            if((a.potionColumn>=0)!=(b.potionColumn>=0))return a.potionColumn>=0;
            if(a.potionColumn>=0) {
                if(a.potionRank!=b.potionRank)return a.potionRank<b.potionRank;
                return a.potionColumn<b.potionColumn;
            }
        }
        if(a.sortFamily!=b.sortFamily)return a.sortFamily<b.sortFamily;
        if(a.tierFamily!=b.tierFamily)return a.tierFamily<b.tierFamily;
        if(a.tier!=b.tier)return a.tier<b.tier;
        return a.value<b.value;
    });
}
#include "editor_catalog.hpp"
std::string ComparisonTitle(std::string_view comparison) {
    if(comparison=="between")return EditorText("CLFBetween");
    const auto found=std::find(Comparisons.begin(),Comparisons.end(),comparison);
    const auto index=found==Comparisons.end()?0:static_cast<int>(found-Comparisons.begin());
    return EditorText(("CLFCompare"+std::to_string(index)).c_str());
}
void ReadChoiceValues(std::string_view kind) {
    std::string value;
    std::unordered_set<std::string> written;
    const auto add=[&](const std::string& entry) {
        if(!written.insert(entry).second)return;
        if(!value.empty())value+=", ";
        value+=kind=="itype" || entry.find_first_of(",\"' \t\r\n")!=std::string::npos?Editor::Quote(entry):entry;
    };
    for(const auto& choice:EditorChoices)if(choice.checked)add(choice.value);
    if(IsCodeField(kind))for(const auto& code:EditorRetainedCodes)add(code);
    EditorSetInput("Value",value);
}
#include "editor_area_strings.hpp"
std::vector<EditorChoice> ReadAreaChoices() {
    std::vector<EditorChoice> choices;
        auto file=OpenModTable(L"levels.txt");std::string line;
        if(std::getline(file,line)) {
            const auto header=TsvColumns(line);const auto idColumn=ColumnIndex(header,"Id"),actColumn=ColumnIndex(header,"Act");
            const auto keyColumn=ColumnIndex(header,"LevelName");
            std::unordered_set<std::int32_t> seen;
            while(std::getline(file,line)) {
                const auto row=TsvColumns(line);std::int32_t id{},act{};
                if(!ParseNumber(Cell(row,idColumn),id) || id<1 || id>65535 || IsTownArea(id) || !seen.insert(id).second)continue;
                ParseNumber(Cell(row,actColumn),act);
                const std::string key(Cell(row,keyColumn));
                const auto ownKey="CLFAreaName_"+std::to_string(id);
                auto name=EditorText(ownKey.c_str());
                const bool localName=name!=ownKey;
                if(!localName)name=EditorText("CLFArea")+" "+std::to_string(id);
                if(!localName && Localization && !key.empty()) {
                    char localized[512]{};std::uint32_t required{};const auto lookup="d2r:"+key;
                    if(Localization->getStringByKey(Context,lookup.c_str(),localized,sizeof(localized),&required)==D2RL::Localization::Result::Success
                        && required>1 && required<=sizeof(localized) && !localized[required-1] && localized!=lookup)name=localized;
                }
                const auto value=std::to_string(id);choices.push_back({value,name+" ("+value+")",false});auto& choice=choices.back();
                choice.name=name;choice.catalogRank=act;choice.catalogGroup=EditorText("CLFAct")+" "+std::to_string(act+1);
                choice.search=ItemPicker::Fold(choice.title+" "+key+" "+std::string(Cell(row,ColumnIndex(header,"Name")))+" "+choice.catalogGroup);
            }
        }
        std::sort(choices.begin(),choices.end(),[](const auto& a,const auto& b){return std::stoi(a.value)<std::stoi(b.value);});
    return choices;
}
#include "editor_type_names.hpp"
void PrepareChoices(std::string_view kind,std::string_view expression) {
    EditorChoices.clear();EditorRetainedCodes.clear();EditorValueScroll=0;EditorChoicePage=0;
    if(!HasChoices(kind))return;
    if(expression.starts_with('[') && expression.ends_with(']'))expression=expression.substr(1,expression.size()-2);
    std::vector<std::string> selected;
    for(const auto& part:SplitValues(expression)) {
        auto value=Editor::Unquote(part);
        if(kind=="itype" && AvailableTypes.ready) {
            if(const auto id=AvailableTypes.Resolve(value);id && *id<AvailableTypes.choices.size()
                && !AvailableTypes.choices[*id].code.empty())value=AvailableTypes.choices[*id].code;
        } else if(kind=="rarity") {
            for(std::size_t i=0;i<BaseTierNames.size();++i)if(value==std::to_string(i))value=BaseTierNames[i];
        } else if(kind=="index") {
            RecordIndexSelector selector;if(ParseRecordIndexSelector(value,selector))value=RecordIndexSelectorText(selector);
        }
        if(!value.empty()) {
            if(IsCodeField(kind) && ItemPicker::Hidden(value))EditorRetainedCodes.push_back(value);
            else selected.push_back(std::move(value));
        }
    }
    const auto add=[&](std::string value,std::string title) {
        EditorChoices.push_back({value,std::move(title),std::find(selected.begin(),selected.end(),value)!=selected.end()});
    };
    if(IsCodeField(kind))AddPickerItems(selected);
    else if(kind=="index")PrepareIndexChoices(selected);
    else if(kind=="itype") {
        const auto groups=TypeGroups();
        if(AvailableTypes.ready)for(const auto& choice:AvailableTypes.choices)if(!choice.code.empty())
        {
            add(choice.code,LocalizedItemType(choice.code,choice.name)+" ("+choice.code+")");
            auto& entry=EditorChoices.back();const auto found=groups.find(choice.code);entry.catalogRank=found==groups.end()?9:found->second;
            entry.catalogGroup="CLFTypeGroup_"+std::string(TypeGroupKeys[entry.catalogRank]);
        }
        std::sort(EditorChoices.begin(),EditorChoices.end(),[](const auto& a,const auto& b){return a.catalogRank==b.catalogRank?TypeNameKey(a.title)<TypeNameKey(b.title):a.catalogRank<b.catalogRank;});
    } else if(kind=="exclude_areas") {
        EditorChoices=ReadAreaChoices();EditorItemDataAvailable=!EditorChoices.empty();
        for(auto& choice:EditorChoices)choice.checked=std::find(selected.begin(),selected.end(),choice.value)!=selected.end();
    } else if(kind=="qualities") {
        for(std::size_t i=1;i<QualityNames.size();++i) {
            const std::string name(QualityNames[i]);add(name,EditorText(("CLFChoice_"+name).c_str()));
        }
    } else if(kind=="rarity") {
        for(const auto name:BaseTierNames)add(std::string(name),EditorText(("CLFTier_"+std::string(name)).c_str()));
    } else if(kind=="sockets") {
        int maximum=6;
        // Include socket counts configured by this mod, rather than just the
        // vanilla choices. Bound the UI workload; existing larger values stay.
        for(const auto file:{L"weapons.txt",L"armor.txt",L"misc.txt"}) {
            auto table=OpenModTable(file);std::string line;
            if(!std::getline(table,line))continue;
            const auto header=TsvColumns(line);const auto index=ColumnIndex(header,"gemsockets");
            if(index==header.size())continue;
            while(std::getline(table,line)) {
                const auto fields=TsvColumns(line);std::int32_t count{};
                if(ParseNumber(Cell(fields,index),count) && count>maximum && count<=4096)maximum=count;
            }
        }
        for(int i=0;i<=maximum;++i)add(std::to_string(i),std::to_string(i));
    } else {
        for(const auto& color:NamedColors)add(std::string(color.name),EditorText(("CLFColor_"+std::string(color.name)).c_str()));
    }
    // Keep previously selected custom/numeric values visible and editable.
    // Merely opening a field must never silently drop one of its conditions.
    for(const auto& value:selected)if(std::none_of(EditorChoices.begin(),EditorChoices.end(),[&](const auto& c){return kind=="index"?IndexChoiceRepresents(c,value):c.value==value;})) {
        add(value,value);EditorChoices.back().search=ItemPicker::Fold(value);
        if(IsSearchChoiceField(kind)) {
            EditorChoices.back().group=ItemPicker::Group::Custom;
            EditorChoices.back().search+=' '+ItemPicker::Fold(PickerGroupTitle(ItemPicker::Group::Custom));
            if(kind=="index")EditorChoices.back().previewKey="custom:"+value;
        }
    }
    ReadChoiceValues(kind);
}
void ToggleChoice(std::string_view kind,std::size_t index) {
    if(index>=EditorChoices.size())return;
    if(MultipleChoices(kind))EditorChoices[index].checked=!EditorChoices[index].checked;
    else for(std::size_t i=0;i<EditorChoices.size();++i)EditorChoices[i].checked=i==index;
    if(kind=="index" && EditorSelectedOnlyAutomatic && std::none_of(EditorChoices.begin(),EditorChoices.end(),[](const auto& c){return c.checked;})) {
        EditorSelectedOnly=EditorSelectedOnlyAutomatic=false;
    }
    ReadChoiceValues(kind);
}
