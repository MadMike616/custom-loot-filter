// Group membership uses document field identities in the editor. Only the
// serializer translates them to source bonus ordinals, so comments, direct
// comparisons and repeated direct bounds remain untouched when grouping.
bool IsBonusField(const Editor::Field& field) noexcept {
    return field.key.starts_with("property.") || field.key.starts_with("stat.");
}
using EditorBonusGroups=std::vector<std::vector<std::size_t>>;
EditorBonusGroups ReadEditorBonusGroups(const Editor::Rule& rule) {
    std::vector<std::size_t> bonuses;
    const Editor::Field* metadata{};bool any{};
    for(std::size_t i=0;i<rule.fields.size();++i) {
        const auto& field=rule.fields[i];
        if(IsBonusField(field))bonuses.push_back(i);
        else if(field.key=="bonus_groups")metadata=&field;
        else if(field.key=="bonus_match")any=Editor::Unquote(field.value)=="any";
    }
    if(any && !bonuses.empty())return {bonuses};
    EditorBonusGroups result;std::unordered_set<std::size_t> used;
    if(metadata) {
        auto value=Editor::Trim(metadata->value);
        if(value.size()>1)for(const auto& group:SplitValues(std::string_view(value).substr(1,value.size()-2))) {
            std::vector<std::size_t> members;auto text=Editor::Trim(group);
            if(text.size()>1)for(const auto& number:SplitValues(std::string_view(text).substr(1,text.size()-2))) {
                std::size_t index{};const auto clean=Editor::Trim(number);
                const auto parsed=std::from_chars(clean.data(),clean.data()+clean.size(),index);
                if(parsed.ec==std::errc{} && parsed.ptr==clean.data()+clean.size() && index && index<=bonuses.size() && used.insert(bonuses[index-1]).second)
                    members.push_back(bonuses[index-1]);
            }
            if(!members.empty()) {std::sort(members.begin(),members.end());result.push_back(std::move(members));}
        }
    }
    for(const auto field:bonuses)if(!used.contains(field))result.push_back({field});
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.front()<b.front();});
    return result;
}
void WriteEditorBonusGroups(Editor::Rule& rule,const EditorBonusGroups& groups) {
    std::unordered_map<std::size_t,std::size_t> ordinals;std::size_t ordinal{};
    for(std::size_t i=0;i<rule.fields.size();++i)if(IsBonusField(rule.fields[i]))ordinals.emplace(i,++ordinal);
    std::string value="[";bool firstGroup=true;
    for(const auto& group:groups) {
        std::vector<std::size_t> members;
        for(const auto field:group)if(const auto found=ordinals.find(field);found!=ordinals.end())members.push_back(found->second);
        if(members.size()<2)continue;
        if(!firstGroup)value+=", ";firstGroup=false;value+='[';
        for(std::size_t i=0;i<members.size();++i) {if(i)value+=", ";value+=std::to_string(members[i]);}
        value+=']';
    }
    value+=']';
    // Do this after ordinal calculation: removing metadata shifts field IDs.
    std::erase_if(rule.fields,[](const auto& f){return f.key=="bonus_groups" || f.key=="bonus_match";});
    if(!firstGroup)rule.fields.push_back({"bonus_groups","=",std::move(value),{}});
}
bool ToggleEditorBonusGroup(Editor::Rule& rule,std::size_t field) {
    auto groups=ReadEditorBonusGroups(rule);
    for(std::size_t group=0;group<groups.size();++group) {
        auto& members=groups[group];const auto found=std::find(members.begin(),members.end(),field);
        if(found==members.end())continue;
        const auto offset=static_cast<std::size_t>(found-members.begin());
        if(offset) {
            std::vector<std::size_t> tail(found,members.end());members.erase(found,members.end());
            groups.insert(groups.begin()+group+1,std::move(tail));
        } else {
            if(!group)return false;
            groups[group-1].insert(groups[group-1].end(),members.begin(),members.end());groups.erase(groups.begin()+group);
        }
        WriteEditorBonusGroups(rule,groups);return true;
    }
    return false;
}
std::optional<std::size_t> MoveEditorBonus(Editor::Rule& rule,std::size_t field,bool up) {
    std::vector<std::size_t> slots;
    for(const auto& group:ReadEditorBonusGroups(rule))slots.insert(slots.end(),group.begin(),group.end());
    const auto found=std::find(slots.begin(),slots.end(),field);
    if(found==slots.end() || (up?found==slots.begin():found+1==slots.end()))return {};
    const auto target=*(up?found-1:found+1);
    // Group boundaries belong to displayed slots. Swap complete source fields,
    // retaining every value, range, parameter list and trailing source comment.
    // Existing group ordinals stay valid; crossing a boundary changes membership.
    std::swap(rule.fields[field],rule.fields[target]);return target;
}
