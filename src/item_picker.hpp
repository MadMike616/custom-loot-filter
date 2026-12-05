#pragma once
#include "filter_config.hpp"
#include <windows.h>

namespace CustomLootFilter::ItemPicker {
enum class Group {Axes,Swords,Daggers,ThrowingAxes,ThrowingKnives,Maces,Scepters,Wands,Staves,Polearms,Crossbows,AssassinClaws,SorceressOrbs,ThrowingPotions,Weapons,Bows,AmazonBows,Spears,Javelins,AmazonSpears,AmazonJavelins,
    BodyArmor,Helms,BarbarianHelms,DruidPelts,Shields,PaladinShields,NecromancerHeads,WarlockGrimoires,
    Gloves,Boots,Belts,Runes,Gems,Jewels,Charms,Jewelry,Potions,ScrollsTomes,Ammunition,
    QuestAct1,QuestAct2,QuestAct3,QuestAct4,QuestAct5,UberKeys,UberOrgans,EssencesTokens,WorldstoneShards,AncientSummoning,ResetTokens,Quest,
    Currency,Keys,CraftingMaterials,CollectorStatues,Trophies,Other,Custom,
    Properties,Stats,UniqueRecords,SetRecords,InferiorRecords,Count};
inline constexpr std::array<std::string_view,static_cast<std::size_t>(Group::Count)> GroupKeys{
    "Axes","Swords","Daggers","ThrowingAxes","ThrowingKnives","Maces","Scepters","Wands","Staves","Polearms","Crossbows","AssassinClaws","SorceressOrbs","ThrowingPotions","Weapons","Bows","AmazonBows","Spears","Javelins","AmazonSpears","AmazonJavelins",
    "BodyArmor","Helms","BarbarianHelms","DruidPelts","Shields","PaladinShields","NecromancerHeads","WarlockGrimoires",
    "Gloves","Boots","Belts","Runes","Gems","Jewels","Charms","Jewelry","Potions","ScrollsTomes","Ammunition",
    "QuestAct1","QuestAct2","QuestAct3","QuestAct4","QuestAct5","UberKeys","UberOrgans","EssencesTokens","WorldstoneShards","AncientSummoning","ResetTokens","Quest",
    "Currency","Keys","CraftingMaterials","CollectorStatues","Trophies","Other","Custom",
    "Properties","Stats","UniqueRecords","SetRecords","InferiorRecords"};
struct Item {
    std::string code,name,nameKey,type;Group fallback{Group::Other};
    std::string type2,normal,exceptional,elite;
    int width{1},height{1},quest{},inventoryTransform{};
};
inline constexpr std::string_view HiddenCodes[]{"vip","hpo","mpo","hpf","mpf","rps","bps","rpl","bpl","elx","0sc","ass","brz","eyz","fng","hrt","hrb","hrn","jaw","qll","scz","sol","spe","tal","luv","tch"};
inline bool Hidden(std::string_view code) noexcept {return std::find(std::begin(HiddenCodes),std::end(HiddenCodes),code)!=std::end(HiddenCodes);}
struct OrderedCode {std::string_view code;Group group;int rank;};
inline constexpr OrderedCode LogicalCodes[]{
    {"bks",Group::QuestAct1,0},{"bkd",Group::QuestAct1,1},{"leg",Group::QuestAct1,2},{"hdm",Group::QuestAct1,3},
    {"tr1",Group::QuestAct2,0},{"box",Group::QuestAct2,1},{"msf",Group::QuestAct2,2},{"hst",Group::QuestAct2,3},
    {"j34",Group::QuestAct3,0},{"g34",Group::QuestAct3,1},{"xyz",Group::QuestAct3,2},{"d33",Group::QuestAct3,3},{"g33",Group::QuestAct3,4},
    {"bbb",Group::QuestAct3,5},{"qey",Group::QuestAct3,6},{"qbr",Group::QuestAct3,7},{"qhr",Group::QuestAct3,8},{"qf1",Group::QuestAct3,9},{"qf2",Group::QuestAct3,10},
    {"hfh",Group::QuestAct4,0},{"mss",Group::QuestAct4,1},{"ice",Group::QuestAct5,0},{"tr2",Group::QuestAct5,1},
    {"pk1",Group::UberKeys,0},{"pk2",Group::UberKeys,1},{"pk3",Group::UberKeys,2},
    {"dhn",Group::UberOrgans,0},{"bey",Group::UberOrgans,1},{"mbr",Group::UberOrgans,2},{"std",Group::UberOrgans,3},
    {"tes",Group::EssencesTokens,0},{"ceh",Group::EssencesTokens,1},{"bet",Group::EssencesTokens,2},{"fed",Group::EssencesTokens,3},{"toa",Group::EssencesTokens,4},
    {"xa1",Group::WorldstoneShards,0},{"xa2",Group::WorldstoneShards,1},{"xa3",Group::WorldstoneShards,2},{"xa4",Group::WorldstoneShards,3},{"xa5",Group::WorldstoneShards,4},
    {"ua1",Group::AncientSummoning,0},{"ua2",Group::AncientSummoning,1},{"ua3",Group::AncientSummoning,2},{"ua4",Group::AncientSummoning,3},{"ua5",Group::AncientSummoning,4},
    {"jew",Group::Jewels,0},{"cjw",Group::Jewels,1},{"um1",Group::Jewels,2},{"um2",Group::Jewels,3},{"um3",Group::Jewels,4},{"um4",Group::Jewels,5},{"um5",Group::Jewels,6},{"um6",Group::Jewels,7},
    {"rt1",Group::ResetTokens,0},{"rt2",Group::ResetTokens,1},{"rt3",Group::ResetTokens,2},
    {"gld",Group::Currency,0},{"key",Group::Keys,0},{"je1",Group::CraftingMaterials,0},{"csz",Group::CraftingMaterials,1},
};
inline const OrderedCode* Logical(std::string_view code) noexcept {
    const auto found=std::find_if(std::begin(LogicalCodes),std::end(LogicalCodes),[&](const auto& entry){return entry.code==code;});
    return found==std::end(LogicalCodes)?nullptr:found;
}
inline void ReadTable(std::istream& input,std::vector<Item>& items,Group fallback=Group::Other) {
    std::string line;
    if(!std::getline(input,line))return;
    if(line.starts_with("\xEF\xBB\xBF"))line.erase(0,3);
    const auto fields=TsvColumns(line);
    std::vector<std::string> header;header.reserve(fields.size());
    for(const auto field:fields)header.push_back(TypeNameKey(field));
    const auto at=[&](std::string_view key){return static_cast<std::size_t>(std::find(header.begin(),header.end(),key)-header.begin());};
    const auto codeAt=at("code"),nameAt=at("name"),keyAt=at("namestr"),debugAt=at("*name"),typeAt=at("type");
    if(codeAt==header.size() || std::count(header.begin(),header.end(),"code")!=1)return;
    while(std::getline(input,line)) {
        const auto row=TsvColumns(line);const auto code=Cell(row,codeAt);
        if(!PackCode(code))continue;
        auto name=Cell(row,nameAt);if(name.empty())name=Cell(row,debugAt);
        auto key=Cell(row,keyAt);if(key.empty())key=code;
        Item item{std::string(code),std::string(name.empty()?code:name),std::string(key),TypeNameKey(Cell(row,typeAt)),fallback};
        item.type2=TypeNameKey(Cell(row,at("type2")));
        item.normal=Cell(row,at("normcode"));item.exceptional=Cell(row,at("ubercode"));item.elite=Cell(row,at("ultracode"));
        std::int32_t dimension{};
        if(ParseNumber(Cell(row,at("invwidth")),dimension) && dimension>0 && dimension<=16)item.width=dimension;
        if(ParseNumber(Cell(row,at("invheight")),dimension) && dimension>0 && dimension<=16)item.height=dimension;
        (void)ParseNumber(Cell(row,at("quest")),item.quest);
        (void)ParseNumber(Cell(row,at("invtrans")),item.inventoryTransform);
        items.push_back(std::move(item));
    }
}
inline Group Classify(const Item& item,const ItemTypeCatalog* types=nullptr) {
    if(const auto order=Logical(item.code))return order->group;
    if(item.quest)return Group::Quest;
    struct Category {Group group;std::array<std::string_view,4> types;};
    constexpr Category categories[]{
        {Group::Quest,{"ques"}}, {Group::Runes,{"rune"}}, {Group::Gems,{"gem"}},
        {Group::CollectorStatues,{"gstu"}}, {Group::Trophies,{"play","body"}},
        {Group::Jewels,{"jewl"}}, {Group::Charms,{"char","scha","mcha","lcha"}},
        {Group::Jewelry,{"ring","amul"}}, {Group::Potions,{"poti","elix","hpot","mpot"}},
        {Group::ScrollsTomes,{"scro","book"}}, {Group::Ammunition,{"bowq","xboq"}},
        {Group::Gloves,{"glov"}}, {Group::Boots,{"boot"}}, {Group::Belts,{"belt"}},
        {Group::AmazonBows,{"abow"}}, {Group::AmazonSpears,{"aspe"}}, {Group::AmazonJavelins,{"ajav"}},
        {Group::Bows,{"bow"}}, {Group::Javelins,{"jave"}}, {Group::Spears,{"spea"}},
        {Group::PaladinShields,{"ashd"}}, {Group::NecromancerHeads,{"head"}}, {Group::WarlockGrimoires,{"grim"}},
        {Group::BarbarianHelms,{"phlm"}}, {Group::DruidPelts,{"pelt"}},
        {Group::Shields,{"shld","shie","head","ashd"}}, {Group::Helms,{"helm","phlm","pelt","circ"}},
        {Group::BodyArmor,{"tors"}},
        {Group::ThrowingAxes,{"taxe"}}, {Group::ThrowingKnives,{"tkni"}}, {Group::ThrowingPotions,{"tpot"}},
        {Group::AssassinClaws,{"h2h"}}, {Group::SorceressOrbs,{"orb"}},
        {Group::Axes,{"axe"}}, {Group::Swords,{"swor"}}, {Group::Daggers,{"knif"}},
        {Group::Maces,{"club","mace","hamm"}}, {Group::Scepters,{"scep"}}, {Group::Wands,{"wand"}},
        {Group::Staves,{"staf"}}, {Group::Polearms,{"pole"}}, {Group::Crossbows,{"xbow"}}, {Group::Weapons,{"weap"}}};
    for(const auto& category:categories)for(const auto type:category.types)if(!type.empty()) {
        if(types && types->ready) {
            // These are exact type codes. Display-name aliases can collide
            // with them (for example the separate "Helm"/merc row).
            const auto found=std::find_if(types->choices.begin(),types->choices.end(),[&](const auto& choice){return choice.code==type;});
            const auto id=static_cast<std::size_t>(found-types->choices.begin());
            if(found!=types->choices.end() && id<types->itemCodes.size() && types->itemCodes[id].contains(PackCode(item.code)))return category.group;
        } else if(item.type==type)return category.group;
    }
    return item.fallback;
}
inline std::int32_t RuneOrder(std::string_view code) noexcept {
    std::int32_t order{};
    return code.starts_with('r') && ParseNumber(code.substr(1),order) && order>0?order:INT32_MAX;
}
// The standard tiers come first. Retain the mod's legacy potion bases too,
// paired by their corresponding red/blue sizes after the five normal tiers.
inline std::pair<int,int> PotionPosition(const Item& item) noexcept {
    if(item.code.size()==3 && (item.code.starts_with("hp") || item.code.starts_with("mp"))
        && item.code[2]>='1' && item.code[2]<='5')return {item.code[0]=='h'?0:1,item.code[2]-'1'};
    constexpr std::string_view pairs[][2]{{"hpo","mpo"},{"hpf","mpf"},{"rps","bps"},{"rpl","bpl"}};
    for(int rank=0;rank<4;++rank)for(int column=0;column<2;++column)
        if(item.code==pairs[rank][column])return {column,rank+5};
    return {-1,0};
}
inline std::string Fold(std::string_view text) {
    if(text.empty())return {};
    const auto length=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),nullptr,0);
    if(length<=0)return TypeNameKey(text);
    std::wstring wide(length,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),wide.data(),length);
    const auto count=LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_LOWERCASE,wide.data(),length,nullptr,0,nullptr,nullptr,0);
    if(count<=0)return TypeNameKey(text);
    std::wstring lower(count,L'\0');LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_LOWERCASE,wide.data(),length,lower.data(),count,nullptr,nullptr,0);
    const auto size=WideCharToMultiByte(CP_UTF8,0,lower.data(),count,nullptr,0,nullptr,nullptr);
    std::string result(size,'\0');if(size)WideCharToMultiByte(CP_UTF8,0,lower.data(),count,result.data(),size,nullptr,nullptr);
    return result;
}
inline bool Matches(std::string_view folded,std::string_view query) {
    std::size_t start{};
    while(start<query.size()) {
        const auto first=query.find_first_not_of(" \t\r\n",start);if(first==query.npos)break;
        const auto last=query.find_first_of(" \t\r\n",first);
        if(folded.find(query.substr(first,last==query.npos?query.size()-first:last-first))==folded.npos)return false;
        if(last==query.npos)break;start=last;
    }
    return true;
}
}
