// UI taxonomy only. Unknown mod definitions remain selectable in Other.
constexpr std::array<const char*,11> DefinitionGroups{"Skills","Attributes","Resources","Defense","Resistances","Damage","Speed","Rewards","Equipment","Effects","Other"};
int DefinitionGroup(std::string_view text) {
    const auto has=[&](std::string_view word){return text.find(word)!=text.npos;};
    if(has("skill") || has("aura"))return 0;
    if(has("strength") || has("dexterity") || has("energy") || has("vitality") || has("statpoint"))return 1;
    if(has("resist") || has("absorb"))return 4;
    if(has("hitpoint") || has("maxhp") || has("mana") || has("life") || has("regen") || has("stamina"))return 2;
    if(has("faster") || has("velocity") || has("attackrate") || has("blockrate"))return 6;
    if(has("armorclass") || has("block") || has("defense"))return 3;
    if(has("gold") || has("magicbonus") || has("experience") || has("killxp"))return 7;
    if(has("durability") || has("quantity") || has("req") || has("socket") || has("indestruct"))return 8;
    if(has("damage") || has("dmg") || has("tohit") || has("crushing") || has("deadly") || has("openwound"))return 5;
    if(has("freeze") || has("knockback") || has("pierce") || has("howl") || has("thorns") || has("light"))return 9;
    return 10;
}
std::unordered_map<std::string,int> TypeGroups() {
    struct Type {std::array<std::string,2> parents;std::string classCode;};
    std::unordered_map<std::string,Type> rows;
    auto file=OpenModTable(L"itemtypes.txt");std::string line;
    if(!std::getline(file,line))return {};
    if(line.starts_with("\xEF\xBB\xBF"))line.erase(0,3);
    const auto header=TsvColumns(line);
    const auto code=ColumnIndex(header,"Code"),a=ColumnIndex(header,"Equiv1"),b=ColumnIndex(header,"Equiv2"),c=ColumnIndex(header,"Class");
    while(std::getline(file,line)) {const auto row=TsvColumns(line);if(!Cell(row,code).empty())rows.emplace(std::string(Cell(row,code)),Type{{std::string(Cell(row,a)),std::string(Cell(row,b))},std::string(Cell(row,c))});if(rows.size()>4096)return {};}
    std::unordered_map<std::string,int> result;
    for(const auto& [name,type]:rows) {
        std::unordered_set<std::string> ancestors;std::vector<std::string> pending{name};bool classSpecific{};
        while(!pending.empty() && ancestors.size()<=4096) {
            auto current=std::move(pending.back());pending.pop_back();if(!ancestors.insert(current).second)continue;
            if(const auto found=rows.find(current);found!=rows.end()) {
                classSpecific|=!found->second.classCode.empty() || current=="clas";
                for(const auto& parent:found->second.parents)if(!parent.empty())pending.push_back(parent);
            }
        }
        const auto has=[&](const char* key){return ancestors.contains(key);};
        result[name]=classSpecific?2:has("ques")?8:has("weap")?0:has("armo")?1:has("ring")||has("amul")?3:
            has("char")?4:has("rune")||has("gem")||has("jewl")?5:has("poti")?6:has("scro")||has("book")||has("key")||has("bowq")||has("xboq")?7:9;
    }
    return result;
}
constexpr std::array<const char*,10> TypeGroupKeys{"Weapons","Armor","ClassItems","Jewelry","Charms","Socketables","Potions","Consumables","Quest","Other"};
std::string ChoiceGroupTitle(const EditorChoice& choice) {
    return choice.catalogGroup.empty()?PickerGroupTitle(choice.group):EditorText(choice.catalogGroup.c_str());
}
