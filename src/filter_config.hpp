#pragma once
#include "drop_sound_spec.hpp"

#include <D2RLPlugin/item.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <istream>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace CustomLootFilter {

using D2RL::Items::Quality;
enum class SkillEncoding { Plain, Proc, Charges };
struct StatDefinition { std::int32_t id; unsigned shift{}; SkillEncoding encoding{}; };
using StatIds = std::unordered_map<std::string, StatDefinition>;
struct PropertyStat { StatDefinition stat; std::int32_t layer{}; bool usesParameter{}; };
using Properties = std::unordered_map<std::string, std::vector<PropertyStat>>;
struct SpeedPropertyGroup {std::string_view alias,stem,title;};
inline constexpr std::array SpeedPropertyGroups{
    SpeedPropertyGroup{"faster-cast-rate","cast","CLFSpeedCast"},
    SpeedPropertyGroup{"faster-block-rate","block","CLFSpeedBlock"},
    SpeedPropertyGroup{"faster-hit-recovery","balance","CLFSpeedBalance"},
    SpeedPropertyGroup{"faster-run-walk","move","CLFSpeedMove"},
    SpeedPropertyGroup{"increased-attack-speed","swing","CLFSpeedSwing"}};
inline bool SameProperty(const std::vector<PropertyStat>& a,const std::vector<PropertyStat>& b) {
    return !a.empty() && a.size()==b.size() && std::equal(a.begin(),a.end(),b.begin(),[](const auto& x,const auto& y){
        return x.stat.id==y.stat.id && x.stat.shift==y.stat.shift && x.layer==y.layer && x.usesParameter==y.usesParameter && x.stat.encoding==y.stat.encoding;});
}
inline bool SpeedGroupEquivalent(const Properties& properties,const SpeedPropertyGroup& group) {
    const auto first=properties.find(std::string(group.stem)+"1");if(first==properties.end() || first->second.empty())return false;
    for(const char suffix:{'2','3'}) {const auto other=properties.find(std::string(group.stem)+suffix);if(other==properties.end() || !SameProperty(first->second,other->second))return false;}
    const auto alias=properties.find(std::string(group.alias));return alias==properties.end() || SameProperty(first->second,alias->second);
}
inline std::string_view CanonicalSpeedProperty(const Properties& properties,std::string_view code) {
    for(const auto& group:SpeedPropertyGroups)if(code.size()==group.stem.size()+1 && code.starts_with(group.stem)
        && code.back()>='1' && code.back()<='3' && SpeedGroupEquivalent(properties,group))return group.alias;
    return code;
}

inline constexpr std::array<std::string_view, 9> QualityNames{
    "", "inferior", "normal", "superior", "magic", "set", "rare", "unique", "crafted"
};
static_assert(QualityNames[static_cast<std::size_t>(Quality::Unique)] == "unique");

inline constexpr char UniqueGold = 'D';
inline constexpr char DefaultTextColor = '0';
struct NamedColor {
    std::string_view name;
    char chatCode;
    std::array<float, 4> rgba;
};

inline constexpr std::array<NamedColor, 9> NamedColors{{
    {"gold", UniqueGold, {0.78F, 0.70F, 0.47F, 1.0F}},
    {"white", '0', {1.0F, 1.0F, 1.0F, 1.0F}},
    {"red", '1', {0.95F, 0.18F, 0.17F, 1.0F}},
    {"green", '2', {0.11F, 0.82F, 0.01F, 1.0F}},
    {"blue", '3', {0.35F, 0.50F, 1.0F, 1.0F}},
    {"gray", '5', {0.55F, 0.55F, 0.55F, 1.0F}},
    {"orange", '@', {1.0F, 0.50F, 0.0F, 1.0F}},
    {"yellow", '9', {1.0F, 1.0F, 0.39F, 1.0F}},
    {"purple", ';', {0.75F, 0.35F, 0.94F, 1.0F}},
}};
inline constexpr NamedColor BlackBackground{"black",'6',{0,0,0,1}};
enum class LabelAnimation { None, Rainbow, Pulse, Flash, RainbowPulse, RainbowSweep };
inline constexpr std::array<std::string_view,6> AnimationNames{"none","rainbow","pulse","flash","rainbow_pulse","rainbow_sweep"};
inline std::array<char,32> ModLocalizationKey(std::string_view key) noexcept {
    std::uint64_t hash=14695981039346656037ull;for(unsigned char c:key){hash^=c;hash*=1099511628211ull;}
    std::array<char,32> result{};std::copy_n("CLFMod_",7,result.begin());std::to_chars(result.data()+7,result.data()+31,hash,16);return result;
}
inline constexpr std::string_view ItemPlaceholder = "{item}";
inline constexpr std::size_t MaxNoticeTemplateBytes = 240;
inline constexpr std::size_t GroundLabelCapacity = 128;
inline constexpr char RestoreLabelColor = '\x01';
inline constexpr std::int32_t SocketStat = 194;
inline constexpr std::int32_t StatIdLimit = 0x8000;

inline std::string_view NextColumn(std::string_view& row) noexcept {
    const auto tab = row.find('\t');
    const auto value = row.substr(0, tab);
    row.remove_prefix(tab == std::string_view::npos ? row.size() : tab + 1);
    return value;
}

inline auto TsvColumns(std::string_view row) {
    if (row.ends_with('\r')) row.remove_suffix(1);
    std::vector<std::string_view> columns;
    while (!row.empty()) columns.push_back(NextColumn(row));
    return columns;
}

inline std::size_t ColumnIndex(const std::vector<std::string_view>& header, std::string_view name) {
    return static_cast<std::size_t>(std::find(header.begin(), header.end(), name) - header.begin());
}

inline std::string_view Cell(const std::vector<std::string_view>& row, std::size_t index) noexcept {
    return index < row.size() ? row[index] : std::string_view{};
}

inline bool ParseNumber(std::string_view value, std::int32_t& number) noexcept {
    if (value.empty()) return false;
    const auto end = value.data() + value.size();
    const auto result = std::from_chars(value.data(), end, number);
    return result.ec == std::errc{} && result.ptr == end;
}

inline StatIds ReadStatIds(std::istream& file) {
    std::string line;
    if (!std::getline(file, line)) return {};
    std::string_view header = line;
    if (header.starts_with("\xEF\xBB\xBF")) header.remove_prefix(3);
    const auto columns = TsvColumns(header);
    const auto nameColumn = ColumnIndex(columns, "Stat");
    const auto idColumn = std::min(ColumnIndex(columns, "*ID"), ColumnIndex(columns, "*Id"));
    const auto shiftColumn = ColumnIndex(columns, "ValShift");
    const auto encodeColumn=ColumnIndex(columns,"Encode"),paramBitsColumn=ColumnIndex(columns,"Save Param Bits");
    if (nameColumn == columns.size() || idColumn == columns.size()) return {};

    StatIds ids;
    while (std::getline(file, line)) {
        const auto row = TsvColumns(line);
        const auto name = Cell(row, nameColumn);
        std::int32_t number{}, shift{};
        if (name.empty() || !ParseNumber(Cell(row, idColumn), number) || number < 0 || number >= StatIdLimit)
            continue;
        if (shiftColumn < columns.size() && !Cell(row, shiftColumn).empty()
            && (!ParseNumber(Cell(row, shiftColumn), shift) || shift < 0 || shift > 31)) continue;
        SkillEncoding encoding{};std::int32_t encode{},paramBits{};
        if(!shift && ParseNumber(Cell(row,encodeColumn),encode) && ParseNumber(Cell(row,paramBitsColumn),paramBits) && paramBits==16) {
            if(encode==2 && (name=="item_skillonattack" || name=="item_skillonhit" || name=="item_skillongethit" || name=="item_skillonkill" || name=="item_skillondeath" || name=="item_skillonlevelup"))encoding=SkillEncoding::Proc;
            if(encode==3 && name=="item_charged_skill")encoding=SkillEncoding::Charges;
        }
        ids.emplace(name, StatDefinition{number, static_cast<unsigned>(shift),encoding});
    }
    return ids;
}

inline Properties ReadProperties(std::istream& file, const StatIds& ids) {
    std::string line;
    if (!std::getline(file, line)) return {};
    std::string_view header = line;
    if (header.starts_with("\xEF\xBB\xBF")) header.remove_prefix(3);
    const auto columns = TsvColumns(header);
    const auto codeColumn = ColumnIndex(columns, "code");
    if (codeColumn == columns.size()) return {};
    struct Fields { std::size_t function, stat, value; };
    std::array<Fields, 7> fields{};
    for (std::size_t i = 0; i < fields.size(); ++i) {
        const auto suffix = std::to_string(i + 1);
        fields[i] = {ColumnIndex(columns, "func" + suffix), ColumnIndex(columns, "stat" + suffix),
            ColumnIndex(columns, "val" + suffix)};
        if (fields[i].function == columns.size()) return {};
    }

    Properties properties;
    while (std::getline(file, line)) {
        const auto row = TsvColumns(line);
        const auto code = Cell(row, codeColumn);
        if (code.empty()) continue;
        std::vector<PropertyStat> stats;
        const auto add = [&](std::string_view name, std::int32_t layer = 0, bool parameter = false) {
            const auto found = ids.find(std::string(name));
            if (found == ids.end()) return false;
            stats.push_back({found->second, layer, parameter});
            return true;
        };
        bool supported = true;
        for (const auto& [function, stat, value] : fields) {
            const auto rawFunction = Cell(row, function);
            if (rawFunction.empty() || rawFunction == "0") continue;
            std::int32_t func{}, layer{};
            if (!ParseNumber(rawFunction, func)) { supported = false; break; }
            const auto name = stat == columns.size() ? std::string_view{} : Cell(row, stat);
            switch (func) {
            case 1: case 2: case 3: case 8: case 13: case 14: case 15: case 16:
                supported = add(name);
                break;
            case 7: // Enhanced Damage writes both weapon damage percentages.
                supported = add("item_mindamage_percent") && add("item_maxdamage_percent");
                break;
            case 11: case 19: {
                const auto found=ids.find(std::string(name));
                const auto expected=func==11?SkillEncoding::Proc:SkillEncoding::Charges;
                supported=found!=ids.end() && found->second.encoding==expected && add(name,0,true);
                break;
            }
            case 10: case 22:
                supported = (value == columns.size() || Cell(row, value).empty()) && add(name, 0, true);
                break;
            case 21:
                supported = value < columns.size() && ParseNumber(Cell(row, value), layer)
                    && layer >= 0 && layer <= 0xFFFF && add(name, layer);
                break;
            default:
                supported = false;
                break;
            }
            if (!supported) break;
        }
        if (!supported) stats.clear();
        properties.emplace(code, std::move(stats));
    }
    for(const auto& group:SpeedPropertyGroups)if(SpeedGroupEquivalent(properties,group))
        properties.try_emplace(std::string(group.alias),properties.at(std::string(group.stem)+"1"));
    return properties;
}

enum class Comparison { AtLeast, AtMost, Greater, Less, Equal, NotEqual };

template<class Integer>
bool CompareNumbers(Comparison comparison, Integer actual, Integer value) noexcept {
    switch (comparison) {
    case Comparison::AtLeast: return actual >= value;
    case Comparison::AtMost: return actual <= value;
    case Comparison::Greater: return actual > value;
    case Comparison::Less: return actual < value;
    case Comparison::Equal: return actual == value;
    case Comparison::NotEqual: return actual != value;
    }
    return false;
}

struct NumberCondition {
    Comparison comparison{};
    std::uint32_t value{};

    bool Matches(std::uint32_t actual) const noexcept {
        return CompareNumbers(comparison, actual, value);
    }
};

struct StatCondition {
    std::int32_t index, layer, value;
    Comparison comparison;
    unsigned shift{};
    std::optional<std::int32_t> maximum;
    SkillEncoding encoding{};

    bool Matches(std::int32_t actual) const noexcept {
        return CompareNumbers(comparison, actual >> shift, value) && (!maximum || (actual >> shift)<=*maximum);
    }
};

struct StatParameterFilter {
    std::vector<std::int32_t> params;
    std::vector<StatCondition> stats;
    std::uint32_t minMatches{1};
};
struct RecordIndexSelector {
    std::int32_t id{};
    Quality quality{Quality::Unknown}; // Unknown retains a legacy, unqualified ID.
};
inline std::uint64_t RecordIndexKey(Quality quality,std::int32_t id) noexcept {
    return (static_cast<std::uint64_t>(quality)<<32)|static_cast<std::uint32_t>(id);
}

struct AlertRule {
    bool enabled{true};
    bool collapsed{}; // Editor presentation only; never used by item matching.
    std::string comment;
    bool anyBonus{};
    struct BonusGroup {std::size_t statBegin{},statEnd{},parameterBegin{},parameterEnd{};};
    std::vector<BonusGroup> bonusGroups;
    // One-based source Property/Stat condition numbers. Each inner list is OR;
    // separate lists and conditions omitted from the lists are required (AND).
    std::vector<std::vector<std::size_t>> bonusOrGroups;
    std::unordered_set<std::uint32_t> codes;
    std::unordered_set<std::uint32_t> excludedCodes;
    std::optional<std::unordered_set<std::uint32_t>> itemTypeCodes;
    std::optional<std::unordered_set<std::uint32_t>> baseTierCodes;
    std::unordered_set<std::int32_t> indexes;
    std::unordered_set<std::uint64_t> qualifiedIndexes;
    std::unordered_set<Quality> qualities;
    std::unordered_set<std::int32_t> sockets;
    std::vector<StatCondition> stats;
    std::vector<StatParameterFilter> statParameterFilters;
    std::optional<bool> ethereal;
    std::optional<bool> runeword;
    std::optional<bool> hide;
    std::optional<NumberCondition> playerLevel;
    std::optional<NumberCondition> goldAmount;
    bool excludeTowns{};
    std::unordered_set<std::int32_t> excludedAreas;
    std::string sound;
    std::string notify;
    std::string notifyFormat;
    std::optional<std::string> label;
    char itemColor{};
    const NamedColor* borderColor{};
    const NamedColor* backgroundColor{};
    LabelAnimation animation{},backgroundAnimation{};
    bool HasRecordIndexes() const noexcept {return !indexes.empty() || !qualifiedIndexes.empty();}
    bool SelectsRecord(Quality quality,std::int32_t id) const noexcept {
        return id>=0 && (indexes.contains(id) || qualifiedIndexes.contains(RecordIndexKey(quality,id)));
    }
};

struct Config {
    std::vector<AlertRule> rules;
    std::string description;
};

inline Quality ParseQuality(std::string_view name) noexcept {
    const auto match = std::find(QualityNames.begin() + 1, QualityNames.end(), name);
    return match == QualityNames.end() ? Quality::Unknown
        : static_cast<Quality>(match - QualityNames.begin());
}


inline constexpr std::uint32_t PackCode(std::string_view code) noexcept {
    if (code.empty() || code.size() > 4) return 0;
    std::uint32_t packed{};
    for (std::size_t i = 0; i < code.size(); ++i) {
        const auto ch = static_cast<unsigned char>(code[i]);
        if (ch < '!' || ch > '~' || ch == ':' || ch == '"' || ch == '\'' || ch == '\\') return 0;
        packed |= static_cast<std::uint32_t>(ch) << (8 * i);
    }
    return packed;
}

struct ItemTextToken {std::size_t length{};std::uint32_t code{};};
inline ItemTextToken ReadItemTextToken(std::string_view text) noexcept {
    if(text.starts_with(ItemPlaceholder))return {ItemPlaceholder.size(),0};
    if(!text.starts_with("{item:"))return {};
    const auto end=text.find('}');if(end==text.npos)return {};
    const auto code=PackCode(text.substr(6,end-6));return code?ItemTextToken{end+1,code}:ItemTextToken{};
}
inline constexpr std::array<std::int32_t,5> TownAreas{1,40,75,103,109};
inline bool IsTownArea(std::int32_t id) noexcept {return std::find(TownAreas.begin(),TownAreas.end(),id)!=TownAreas.end();}

inline constexpr std::array<char, 5> UnpackCode(std::uint32_t code) noexcept {
    std::array<char, 5> text{};
    for (std::size_t i = 0; i < 4; ++i) {
        text[i] = static_cast<char>((code >> (8 * i)) & 0xFF);
    }
    for (std::size_t i = 4; i && (text[i - 1] == ' ' || text[i - 1] == '\0'); --i) {
        text[i - 1] = '\0';
    }
    return text;
}

inline std::string TypeNameKey(std::string_view name) {
    const auto first = name.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) return {};
    name = name.substr(first, name.find_last_not_of(" \t\r") - first + 1);
    std::string key(name);
    for (auto& ch : key) if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch + ('a' - 'A'));
    return key;
}
inline bool ParseRecordIndexSelector(std::string_view text,RecordIndexSelector& result) {
    const auto key=TypeNameKey(text);const auto colon=key.find(':');
    RecordIndexSelector parsed;
    if(colon!=key.npos) {
        parsed.quality=ParseQuality(std::string_view(key).substr(0,colon));
        if(parsed.quality!=Quality::Unique && parsed.quality!=Quality::Set && parsed.quality!=Quality::Inferior)return false;
    }
    if(!ParseNumber(std::string_view(key).substr(colon==key.npos?0:colon+1),parsed.id) || parsed.id<0)return false;
    result=parsed;return true;
}
inline std::string RecordIndexSelectorText(const RecordIndexSelector& selector) {
    const auto number=std::to_string(selector.id);
    return selector.quality==Quality::Unknown?number:std::string(QualityNames[static_cast<std::size_t>(selector.quality)])+":"+number;
}

struct ItemTypeCatalog {
    static constexpr std::uint32_t Ambiguous = 0xFFFFFFFF;
    bool ready{};
    std::string error;
    std::size_t unclassifiedItems{};
    std::unordered_map<std::string, std::uint32_t> names;
    std::vector<std::unordered_set<std::uint32_t>> itemCodes;
    struct Choice {std::string name,code;};
    std::vector<Choice> choices;

    std::optional<std::uint32_t> Resolve(std::string_view name) const {
        const auto key = TypeNameKey(name);
        if (const auto found = names.find(key); found != names.end())
            return found->second == Ambiguous ? std::nullopt : std::optional{found->second};
        std::int32_t id{};
        if (ParseNumber(key, id) && id >= 0 && static_cast<std::size_t>(id) < itemCodes.size())
            return static_cast<std::uint32_t>(id);
        return std::nullopt;
    }
};

inline ItemTypeCatalog ReadItemTypeCatalog(std::istream& types, std::istream& weapons,
    std::istream& armor, std::istream& misc) {
    ItemTypeCatalog result;
    struct TypeRow { std::string name, code; std::array<std::string, 2> parents; };
    std::vector<TypeRow> rows;
    const auto fail = [&](std::string message) {
        result.error = std::move(message);
        return result;
    };
    const auto header = [](std::istream& file, std::string& line, std::vector<std::string>& names) {
        if (!std::getline(file, line)) return false;
        std::string_view text = line;
        if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
        std::unordered_set<std::string> unique;
        for (const auto column : TsvColumns(text)) {
            auto key = TypeNameKey(column);
            if (key.empty() || !unique.insert(key).second) return false;
            names.push_back(std::move(key));
        }
        return true;
    };
    const auto column = [](const std::vector<std::string>& names, std::string_view name) {
        return static_cast<std::size_t>(std::find(names.begin(), names.end(), name) - names.begin());
    };
    std::string line;
    std::vector<std::string> fields;
    if (!header(types, line, fields)) return fail("ItemTypes.txt is missing or has an invalid header");
    const auto nameAt = column(fields, "itemtype"), codeAt = column(fields, "code");
    const auto eq1At = column(fields, "equiv1"), eq2At = column(fields, "equiv2");
    if (nameAt == fields.size() || codeAt == fields.size() || eq1At == fields.size() || eq2At == fields.size())
        return fail("ItemTypes.txt needs ItemType, Code, Equiv1, and Equiv2 columns");
    std::unordered_map<std::string, std::uint32_t> byCode;
    while (std::getline(types, line)) {
        if (TypeNameKey(line).empty()) continue;
        const auto cells = TsvColumns(line);
        TypeRow row{std::string(Cell(cells, nameAt)), std::string(Cell(cells, codeAt)),
            {std::string(Cell(cells, eq1At)), std::string(Cell(cells, eq2At))}};
        // Expansion is a separator, unlike the blank Any/Not Used placeholder records.
        if (row.code.empty() && TypeNameKey(row.name) == "expansion") continue;
        if (rows.size() >= 4096) return fail("ItemTypes.txt exceeds the supported 4096 type records");
        const auto id = static_cast<std::uint32_t>(rows.size());
        if (!row.code.empty() && (!PackCode(row.code) || !byCode.emplace(row.code, id).second))
            return fail("ItemTypes.txt has an invalid or duplicate type code");
        if (row.code.empty() && (!row.parents[0].empty() || !row.parents[1].empty()))
            return fail("ItemTypes.txt assigns parent types to a record without a type code");
        rows.push_back(std::move(row));
    }
    if (rows.empty()) return fail("ItemTypes.txt has no type records");
    std::vector<std::vector<std::uint32_t>> parents(rows.size()), children(rows.size()), closure(rows.size());
    std::vector<std::size_t> remaining(rows.size());
    std::vector<std::uint32_t> queue;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        for (const auto& name : rows[i].parents) {
            if (name.empty()) continue;
            const auto found = byCode.find(name);
            if (found == byCode.end()) return fail("ItemTypes.txt refers to an unknown parent type code");
            auto& list = parents[i];
            if (std::find(list.begin(), list.end(), found->second) == list.end()) {
                list.push_back(found->second);
                children[found->second].push_back(static_cast<std::uint32_t>(i));
            }
        }
        remaining[i] = parents[i].size();
        if (!remaining[i]) queue.push_back(static_cast<std::uint32_t>(i));
    }
    for (std::size_t next = 0; next < queue.size(); ++next) {
        const auto id = queue[next];
        auto& ancestors = closure[id];
        ancestors.push_back(id);
        for (const auto parent : parents[id])
            ancestors.insert(ancestors.end(), closure[parent].begin(), closure[parent].end());
        std::sort(ancestors.begin(), ancestors.end());
        ancestors.erase(std::unique(ancestors.begin(), ancestors.end()), ancestors.end());
        for (const auto child : children[id]) if (!--remaining[child]) queue.push_back(child);
    }
    if (queue.size() != rows.size()) return fail("ItemTypes.txt contains a parent-type cycle");
    const auto alias = [&](std::string_view name, std::uint32_t id) {
        auto key = TypeNameKey(name);
        if (key.empty()) return;
        const auto [found, inserted] = result.names.emplace(std::move(key), id);
        if (!inserted && found->second != id) found->second = ItemTypeCatalog::Ambiguous;
    };
    result.itemCodes.resize(rows.size());
    result.choices.reserve(rows.size());
    for (std::size_t i = 0; i < rows.size(); ++i) {
        result.choices.push_back({rows[i].name,rows[i].code});
        alias(rows[i].code, static_cast<std::uint32_t>(i));
        alias(rows[i].name, static_cast<std::uint32_t>(i));
    }
    using Types = std::vector<std::uint32_t>;
    std::unordered_map<std::uint32_t, std::optional<Types>> assignments;
    for (auto* file : {&weapons, &armor, &misc}) {
        fields.clear();
        if (!header(*file, line, fields)) return fail("a Weapons.txt, Armor.txt, or Misc.txt header is missing or invalid");
        const auto itemAt = column(fields, "code"), type1At = column(fields, "type"), type2At = column(fields, "type2");
        if (itemAt == fields.size() || type1At == fields.size() || type2At == fields.size())
            return fail("Weapons.txt, Armor.txt, and Misc.txt each need code, type, and type2 columns");
        while (std::getline(*file, line)) {
            const auto cells = TsvColumns(line);
            const auto code = Cell(cells, itemAt);
            if (code.empty()) continue;
            const auto packed = PackCode(code);
            if (!packed) return fail("an item table contains an invalid item code");
            std::optional<Types> itemTypes{Types{}};
            for (const auto at : {type1At, type2At}) {
                const auto type = Cell(cells, at);
                if (type.empty()) continue;
                const auto found = byCode.find(std::string(type));
                if (found == byCode.end()) { itemTypes.reset(); break; }
                itemTypes->push_back(found->second);
            }
            if (itemTypes && itemTypes->empty()) itemTypes.reset();
            if (itemTypes) {
                std::sort(itemTypes->begin(), itemTypes->end());
                itemTypes->erase(std::unique(itemTypes->begin(), itemTypes->end()), itemTypes->end());
            }
            const auto [found, inserted] = assignments.emplace(packed, itemTypes);
            if (!inserted && found->second != itemTypes) found->second.reset();
        }
    }
    for (const auto& [code, itemTypes] : assignments) {
        if (!itemTypes) { ++result.unclassifiedItems; continue; }
        for (const auto type : *itemTypes)
            for (const auto ancestor : closure[type]) result.itemCodes[ancestor].insert(code);
    }
    result.ready = true;
    return result;
}

inline constexpr std::array<std::string_view, 3> BaseTierNames{"normal", "exceptional", "elite"};
struct BaseTierCatalog {
    bool ready{};
    std::string error;
    std::size_t unclassifiedItems{};
    std::array<std::unordered_set<std::uint32_t>, 3> itemCodes;
};

inline BaseTierCatalog ReadBaseTierCatalog(std::istream& weapons, std::istream& armor, std::istream& misc) {
    BaseTierCatalog result;
    std::unordered_map<std::uint32_t, std::optional<std::uint32_t>> assignments;
    std::size_t table{};
    for (auto* file : {&weapons, &armor, &misc}) {
        const bool tiered = table++ < 2;
        std::string line;
        if (!std::getline(*file, line)) { result.error = "a Weapons.txt, Armor.txt, or Misc.txt file is missing"; return result; }
        std::string_view headerText = line;
        if (headerText.starts_with("\xEF\xBB\xBF")) headerText.remove_prefix(3);
        std::vector<std::string> fields;
        std::unordered_set<std::string> unique;
        for (const auto field : TsvColumns(headerText)) {
            auto name = TypeNameKey(field);
            if (name.empty() || !unique.insert(name).second) { result.error = "an item-table header is invalid or ambiguous"; return result; }
            fields.push_back(std::move(name));
        }
        const auto column = [&](std::string_view name) {
            return static_cast<std::size_t>(std::find(fields.begin(), fields.end(), name) - fields.begin());
        };
        const auto codeAt = column("code"), uberAt = column("ubercode"), ultraAt = column("ultracode");
        if (codeAt == fields.size() || (tiered && (uberAt == fields.size() || ultraAt == fields.size()))) {
            result.error = "Weapons.txt and Armor.txt need code, ubercode, and ultracode; Misc.txt needs code";
            return result;
        }
        while (std::getline(*file, line)) {
            const auto cells = TsvColumns(line);
            const auto code = Cell(cells, codeAt);
            if (code.empty()) continue;
            const auto packed = PackCode(code);
            if (!packed) { result.error = "an item table contains an invalid item code"; return result; }
            std::optional<std::uint32_t> tier{0};
            if (tiered) {
                const bool exceptional = code == Cell(cells, uberAt), elite = code == Cell(cells, ultraAt);
                if (exceptional && elite) tier.reset();
                else if (elite) tier = 2;
                else if (exceptional) tier = 1;
            }
            const auto [found, inserted] = assignments.emplace(packed, tier);
            if (!inserted && found->second != tier) found->second.reset();
        }
    }
    for (const auto& [code, tier] : assignments) {
        if (tier) result.itemCodes[*tier].insert(code);
        else ++result.unclassifiedItems;
    }
    result.ready = true;
    return result;
}

class ConfigReader {
public:
    explicit ConfigReader(std::string_view input, const StatIds* statIds = nullptr,
        const Properties* properties = nullptr, const ItemTypeCatalog* itemTypes = nullptr,
        const BaseTierCatalog* baseTiers = nullptr)
        : input_(input), statIds_(statIds), properties_(properties), itemTypes_(itemTypes), baseTiers_(baseTiers) {
        if (input_.starts_with("\xEF\xBB\xBF")) input_.remove_prefix(3);
    }

    const char* Read(Config& result) {
        Config parsed;
        bool rootSeen{};
        bool rulesSeen{},descriptionSeen{};
        bool missingPropertyData{};
        bool missingItemTypeData{};
        bool missingBaseTierData{};
        AlertRule* rule{};
        std::unordered_set<std::string> keys;
        const char* groupError{};
        const auto finishRule = [&]() -> bool {
            if (!rule) return true;
            if (missingPropertyData || missingItemTypeData || missingBaseTierData) {
                parsed.rules.pop_back();
                if (missingPropertyData) ++skippedPropertyRules_;
                if (missingItemTypeData) ++skippedItemTypeRules_;
                if (missingBaseTierData) ++skippedBaseTierRules_;
            } else if (rule->codes.empty() && rule->excludedCodes.empty() && rule->qualities.empty() && rule->sockets.empty()
                && !rule->itemTypeCodes.has_value()
                && !rule->baseTierCodes.has_value() && !rule->HasRecordIndexes()
                && rule->stats.empty() && rule->statParameterFilters.empty() && !rule->ethereal.has_value()
                && !rule->runeword.has_value()
                && !rule->excludeTowns && rule->excludedAreas.empty() && !rule->playerLevel && !rule->goldAmount) {
                return false;
            } else {
                std::unordered_set<std::size_t> grouped;
                if(rule->anyBonus && !rule->bonusOrGroups.empty()) {
                    groupError="bonus_groups cannot be combined with bonus_match = any";return false;
                }
                for(const auto& group:rule->bonusOrGroups)for(const auto condition:group)
                    if(condition>rule->bonusGroups.size() || !grouped.insert(condition).second) {
                        groupError="bonus_groups must reference distinct Property/Stat condition numbers in this rule";return false;
                    }
                // Compile omitted conditions as required singletons once, not
                // during game-thread evaluation.
                if(!rule->bonusOrGroups.empty())for(std::size_t i=1;i<=rule->bonusGroups.size();++i)
                    if(!grouped.contains(i))rule->bonusOrGroups.push_back({i});
            }
            rule = nullptr;
            missingPropertyData = false;
            missingItemTypeData = false;
            missingBaseTierData = false;
            return true;
        };
        SkipTrivia();
        while (!input_.empty()) {
            if (!rootSeen && Take("[custom-loot-filter]")) {
                if (!finishRule()) return groupError?groupError:"each rule needs at least one condition";
                rootSeen = true;
            } else if (Take("[[custom-loot-filter.rules]]")) {
                if (!finishRule()) return groupError?groupError:"each rule needs at least one condition";
                rulesSeen = true;
                rule = &parsed.rules.emplace_back();
                keys.clear();
            } else if (rule) {
                if (const auto* error = ReadRule(*rule, keys, missingPropertyData, missingItemTypeData, missingBaseTierData)) return error;
            } else if(rootSeen && !rulesSeen) {
                if(ReadKey()!="description")return "unknown filter setting";
                if(descriptionSeen)return "duplicate filter description";
                descriptionSeen=true;
                if(!ReadAssignment() || !ReadString(parsed.description,true) || parsed.description.size()>2048)
                    return "description requires quoted text of at most 2048 bytes";
            } else {
                return "expected [custom-loot-filter] or [[custom-loot-filter.rules]]";
            }
            if (!FinishLine()) return "unexpected text after setting";
            SkipTrivia();
        }
        if (!finishRule()) return groupError?groupError:"each rule needs at least one condition";
        if (!rootSeen && !rulesSeen) return "expected a filter header or a rule";
        result = std::move(parsed);
        return nullptr;
    }

    std::size_t Line() const noexcept { return line_; }
    std::size_t SkippedPropertyRules() const noexcept { return skippedPropertyRules_; }
    std::size_t SkippedItemTypeRules() const noexcept { return skippedItemTypeRules_; }
    std::size_t UnresolvedItemTypeSelectors() const noexcept { return unresolvedItemTypeSelectors_; }
    std::uint32_t FirstUnresolvedItemTypeId() const noexcept { return firstUnresolvedItemTypeId_; }
    std::size_t SkippedBaseTierRules() const noexcept { return skippedBaseTierRules_; }

private:
    const char* ReadRule(AlertRule& rule, std::unordered_set<std::string>& keys,
        bool& missingPropertyData, bool& missingItemTypeData, bool& missingBaseTierData) {
        std::string key(ReadKey());
        if (key == "property." && (input_.starts_with('"') || input_.starts_with('\''))) {
            std::string code;
            if (!ReadString(code)) return "invalid quoted property code";
            key += code;
            if (input_.starts_with('.')) key += ReadKey();
        }
        if (key.empty()) return "expected a rule setting";
        if (key.starts_with("stat.") || key.starts_with("property.")) {
            SkipHorizontalSpace();
            const bool assigned = input_.starts_with('=') && !input_.starts_with("==");
            // Each Property/Stat statement is an independent condition. The
            // same definition may select different skills, trees or ranges.

            if (assigned) ReadAssignment();
            const auto stats=rule.stats.size(),parameters=rule.statParameterFilters.size();
            const auto* error=ReadStatFilter(rule, key, assigned, missingPropertyData);
            if(!error && (stats!=rule.stats.size() || parameters!=rule.statParameterFilters.size()))
                rule.bonusGroups.push_back({stats,rule.stats.size(),parameters,rule.statParameterFilters.size()});
            return error;
        }
        if (!keys.insert(key).second) return "duplicate rule setting";
        if (!ReadAssignment()) return "expected '=' after rule setting";
        if(key=="comment") {
            if(!ReadString(rule.comment,true) || rule.comment.size()>512)
                return "comment requires quoted text of at most 512 UTF-8 bytes";
            if(rule.comment.find("{item}")!=std::string::npos || rule.comment.find("{item:")!=std::string::npos)return "comment supports color tags, not an item placeholder";
            std::string formatted;
            if(ExpandText(rule.comment,formatted,false))return "invalid color tag in comment";
            return nullptr;
        }
        if(key=="bonus_groups") {
            const bool valid=ReadArray([&] {
                std::vector<std::size_t> group;
                if(!ReadArray([&] {
                    std::uint32_t number{};
                    if(!ReadInteger(input_,number) || !number || number>65535)return false;
                    group.push_back(number);return true;
                }) || group.size()<2)return false;
                rule.bonusOrGroups.push_back(std::move(group));return true;
            });
            return valid?nullptr:"bonus_groups requires arrays of at least two positive Property/Stat condition numbers";
        }
        if(key=="bonus_match") {
            std::string mode;if(!ReadString(mode) || (mode!="all" && mode!="any"))return "bonus_match must be all or any";
            rule.anyBonus=mode=="any";return nullptr;
        }
        if(key=="enabled") {
            if(Take("false")) {rule.enabled=false;return nullptr;}
            if(Take("true")) {rule.enabled=true;return nullptr;}
            return "enabled must be true or false";
        }
        if(key=="collapsed") {
            if(Take("false")) {rule.collapsed=false;return nullptr;}
            if(Take("true")) {rule.collapsed=true;return nullptr;}
            return "collapsed must be true or false";
        }
        if (key == "rarity") {
            rule.baseTierCodes.emplace();
            missingBaseTierData = !baseTiers_ || !baseTiers_->ready;
            std::size_t choices{};
            const auto readTier = [&]() {
                std::int32_t tier{-1};
                if (!input_.empty() && (input_.front() == '"' || input_.front() == '\'')) {
                    std::string text;
                    if (!ReadString(text)) return false;
                    const auto name = TypeNameKey(text);
                    const auto found = std::find(BaseTierNames.begin(), BaseTierNames.end(), name);
                    if (found != BaseTierNames.end()) tier = static_cast<std::int32_t>(found - BaseTierNames.begin());
                    else if (!ParseNumber(name, tier)) return false;
                } else if (!ReadInteger(input_, tier)) return false;
                if (tier < 0 || tier > 2) return false;
                ++choices;
                if (!missingBaseTierData) {
                    const auto& codes = baseTiers_->itemCodes[static_cast<std::size_t>(tier)];
                    rule.baseTierCodes->insert(codes.begin(), codes.end());
                }
                return true;
            };
            const bool valid = input_.starts_with('[') ? ReadArray(readTier) : readTier();
            return valid && choices ? nullptr : "rarity requires normal/0, exceptional/1, elite/2, or a nonempty array of those values";
        }
        if (key == "index") {
            const auto readIndex = [&]() {
                RecordIndexSelector selector;
                if (!input_.empty() && (input_.front() == '"' || input_.front() == '\'')) {
                    std::string text;
                    if (!ReadString(text) || !ParseRecordIndexSelector(text,selector)) return false;
                } else if (!ReadInteger(input_, selector.id) || selector.id<0) return false;
                if(selector.quality==Quality::Unknown)rule.indexes.insert(selector.id);
                else rule.qualifiedIndexes.insert(RecordIndexKey(selector.quality,selector.id));
                return true;
            };
            const bool valid = input_.starts_with('[') ? ReadArray(readIndex) : readIndex();
            return valid && rule.HasRecordIndexes() ? nullptr : "index requires a record ID, a quoted unique:ID/set:ID/inferior:ID selector, or a nonempty array of those values";
        }
        if (key == "itype") {
            rule.itemTypeCodes.emplace();
            missingItemTypeData = !itemTypes_ || !itemTypes_->ready;
            std::size_t selectors{};
            const auto readType = [&]() {
                std::optional<std::uint32_t> id;
                std::optional<std::uint32_t> unresolved;
                if (!input_.empty() && (input_.front() == '"' || input_.front() == '\'')) {
                    std::string name;
                    if (!ReadString(name) || TypeNameKey(name).empty()) return false;
                    if (!missingItemTypeData) {
                        id = itemTypes_->Resolve(name);
                        std::int32_t numeric{};
                        if (!id && ParseNumber(TypeNameKey(name), numeric) && numeric >= 0 && numeric <= 0xFFFF)
                            unresolved = static_cast<std::uint32_t>(numeric);
                    }
                } else {
                    std::int32_t numeric{};
                    if (!ReadInteger(input_, numeric) || numeric < 0 || numeric > 0xFFFF) return false;
                    if (!missingItemTypeData) {
                        if (static_cast<std::size_t>(numeric) < itemTypes_->itemCodes.size())
                            id = static_cast<std::uint32_t>(numeric);
                        else unresolved = static_cast<std::uint32_t>(numeric);
                    }
                }
                ++selectors;
                if (missingItemTypeData) return true;
                if (unresolved) {
                    if (!unresolvedItemTypeSelectors_) firstUnresolvedItemTypeId_ = *unresolved;
                    ++unresolvedItemTypeSelectors_;
                    return true;
                }
                if (!id) return false;
                const auto& codes = itemTypes_->itemCodes[*id];
                rule.itemTypeCodes->insert(codes.begin(), codes.end());
                return true;
            };
            const bool valid = input_.starts_with('[') ? ReadArray(readType) : readType();
            return valid && selectors ? nullptr : "itype requires a known type code, name, or numeric ID, or a nonempty array of those values";
        }
        if (key == "player_level" || key == "gold_amount") {
            NumberCondition condition;
            if (!ReadComparisonValue(condition.comparison, condition.value))
                return key == "player_level" ? "player_level requires a quoted comparison, such as \">= 50\""
                    : "gold_amount requires a quoted comparison, such as \"<= 99\"";
            (key == "player_level" ? rule.playerLevel : rule.goldAmount) = condition;
            return nullptr;
        }
        if (key == "codes" || key == "exclude_codes") {
            if (key == "codes" && input_.starts_with("NOT"))
                return "use exclude_codes = [\"code\", ...] for Lua's codes = NOT {...}";
            auto& codes = key == "exclude_codes" ? rule.excludedCodes : rule.codes;
            return ReadStrings([&](std::string_view value) {
                const auto code = PackCode(value);
                if (code) codes.insert(code);
                return code != 0;
            }) && !codes.empty() ? nullptr : "codes and exclude_codes require a nonempty array of quoted item codes";
        }
        if (key == "qualities") {
            return ReadStrings([&](std::string_view value) {
                const auto quality = ParseQuality(value);
                if (quality != Quality::Unknown) rule.qualities.insert(quality);
                return quality != Quality::Unknown;
            }) && !rule.qualities.empty() ? nullptr : "qualities must be a nonempty array of quoted quality names";
        }
        if (key == "sockets") {
            return ReadArray([&] {
                std::int32_t count{};
                if (!ReadInteger(input_, count) || count < 0) return false;
                rule.sockets.insert(count);
                return true;
            }) && !rule.sockets.empty() ? nullptr : "sockets must be a nonempty array of nonnegative integers";
        }
        if (key == "exclude_areas") {
            return ReadArray([&] {
                std::int32_t id{};
                if(!ReadInteger(input_,id) || id<1 || id>65535)return false;
                rule.excludedAreas.insert(id);return true;
            }) && !rule.excludedAreas.empty()?nullptr:"exclude_areas requires a nonempty array of area IDs from 1 to 65535";
        }
        if (key == "exclude_towns") {
            if (Take("false")) return nullptr;
            if (!Take("true")) return "exclude_towns must be true or false";
            rule.excludeTowns = true;
            return nullptr;
        }
        if (key == "ethereal" || key == "runeword" || key == "hide") {
            auto& flag = key == "hide" ? rule.hide : key == "runeword" ? rule.runeword : rule.ethereal;
            if (Take("true")) flag = true;
            else if (Take("false")) flag = false;
            else {
                if (key == "runeword") return "runeword must be true or false";
                return key == "hide" ? "hide must be true or false" : "ethereal must be true or false";
            }
            return nullptr;
        }
        if (key == "sound") {
            if(!ReadString(rule.sound) || !DropSounds::ValidSpec(rule.sound))return "sound requires a built-in cue or file:<name>.wav";
            return nullptr;
        }
        if (key == "notify") {
            if (!ReadString(rule.notify) || rule.notify.empty()) return "notify must be a nonempty quoted message";
            const auto item = rule.notify.find(ItemPlaceholder);
            if (rule.notify.size() > MaxNoticeTemplateBytes || (item != std::string::npos
                && rule.notify.find(ItemPlaceholder, item + ItemPlaceholder.size()) != std::string::npos))
                return "notify accepts up to 240 UTF-8 bytes and one {item} placeholder";
            return ExpandText(rule.notify,rule.notifyFormat,false);
        }
        if (key == "label") {
            std::string expanded;
            if (const auto* error = ReadLabel(expanded)) return error;
            rule.label = std::move(expanded);
            return nullptr;
        }
        if(key=="label_animation" || key=="background_animation") {
            std::string name;if(!ReadString(name))return "animation requires none, rainbow, pulse, flash, rainbow_pulse or rainbow_sweep";
            const auto found=std::find(AnimationNames.begin(),AnimationNames.end(),name);
            if(found==AnimationNames.end())return "unknown animation";
            (key=="label_animation"?rule.animation:rule.backgroundAnimation)=static_cast<LabelAnimation>(found-AnimationNames.begin());return nullptr;
        }
        if (key == "item_color" || key == "border" || key=="background") {
            std::string name;
            if (ReadString(name)) {
                if(key=="background" && name=="black") {rule.backgroundColor=&BlackBackground;return nullptr;}
                const auto color = std::find_if(NamedColors.begin(), NamedColors.end(),
                    [&](const NamedColor& entry) { return entry.name == name; });
                if (color != NamedColors.end()) {
                    if(key=="background")rule.backgroundColor=&*color;
                    else if (key == "border") rule.borderColor = &*color;
                    else rule.itemColor = color->chatCode;
                    return nullptr;
                }
            }
            return key=="background" ? "background requires a quoted color name from FILTER_SETUP.md"
                : key == "border" ? "border requires a quoted color name from FILTER_SETUP.md"
                : "unknown item_color, see the color names in FILTER_SETUP.md";
        }
        return "unknown rule setting";
    }

    const char* ReadLabel(std::string& expanded) {
        std::string text;
        if (!ReadString(text) || text.empty()) return "label requires nonempty quoted text";
        return ExpandText(text,expanded,true);
    }
public:
    static const char* ExpandText(const std::string& text,std::string& expanded,bool label) {
        std::vector<char> bracketColors;
        char currentColor{};
        bool itemUsed{};
        const auto findColor = [](std::string_view name) -> char {
            // The Lua filter's pink text uses native palette selector O.
            if (name == "pink") return 'O';
            const auto color = std::find_if(NamedColors.begin(), NamedColors.end(),
                [&](const NamedColor& entry) { return entry.name == name; });
            return color == NamedColors.end() ? '\0' : color->chatCode;
        };
        const auto setColor = [&](char color) {
            if (color) {
                expanded += "\xEE\x81\xBE";
                expanded += color;
            } else expanded += RestoreLabelColor;
            currentColor = color;
        };
        for (std::size_t i = 0; i < text.size();) {
            if (text[i] == '[') {
                bracketColors.push_back(currentColor);
                // A tag immediately inside '[' colors the opening bracket too.
                if (text.compare(i + 1, 1, "{") == 0) {
                    const auto end = text.find('}', i + 2);
                    if (end != std::string::npos) {
                        const auto color = findColor(std::string_view(text).substr(i + 2, end - i - 2));
                        if (color) {
                            setColor(color);
                            expanded += '[';
                            i = end + 1;
                            continue;
                        }
                    }
                }
            } else if (text[i] == ']' && !bracketColors.empty()) {
                expanded += text[i++];
                const auto previousColor = bracketColors.back();
                bracketColors.pop_back();
                if (previousColor != currentColor) setColor(previousColor);
                continue;
            } else if (text[i] == '{') {
                const auto end = text.find('}', i);
                if (end == std::string::npos) return label?"unclosed tag in label":"unclosed tag in notify";
                const auto name = std::string_view(text).substr(i + 1, end - i - 1);
                if (name == "item") {
                    if (itemUsed) return label?"label accepts one {item} placeholder":"notify accepts one {item} placeholder";
                    itemUsed = true;
                    expanded += ItemPlaceholder;
                } else if(name.starts_with("item:")) {
                    if(!PackCode(name.substr(5)))return "invalid item code in item reference";
                    expanded += '{';expanded += name;expanded += '}';
                } else {
                    if(name=="default") {setColor(0);i=end+1;continue;}
                    const auto color = findColor(name);
                    if (!color) return label?"unknown color tag in label":"unknown color tag in notify";
                    setColor(color);
                }
                i = end + 1;
                continue;
            }
            expanded += text[i++];
        }
        const auto resets = std::count(expanded.begin(), expanded.end(), RestoreLabelColor);
        if (label && expanded.size() + resets * 3 >= GroundLabelCapacity)
            return "label exceeds the ground label's 127-byte limit";
        return nullptr;
    }

private:
    template<class Integer>
    bool ReadComparisonValue(Comparison& comparison, Integer& value) {
        std::string expression;
        if (!ReadString(expression)) return false;
        std::string_view remaining = expression;
        TrimSpace(remaining);
        if (!ReadComparison(remaining, comparison) || !ReadInteger(remaining, value)) return false;
        TrimSpace(remaining);
        return remaining.empty();
    }

    bool ReadBonusValue(Comparison& comparison,std::int32_t& value,std::optional<std::int32_t>& maximum) {
        std::string expression;if(!ReadString(expression))return false;
        std::string_view remaining=expression;TrimSpace(remaining);
        const auto range=remaining.find("..");
        if(range!=remaining.npos) {
            auto low=remaining.substr(0,range),high=remaining.substr(range+2);std::int32_t upper{};
            if(!ReadInteger(low,value) || !ReadInteger(high,upper))return false;
            TrimSpace(low);TrimSpace(high);if(!low.empty() || !high.empty() || value>upper)return false;
            comparison=Comparison::AtLeast;maximum=upper;return true;
        }
        if(!ReadComparison(remaining,comparison) || !ReadInteger(remaining,value))return false;
        TrimSpace(remaining);return remaining.empty();
    }
    bool ReadParameterFilter(StatParameterFilter& filter, Comparison& comparison, std::int32_t& value,std::optional<std::int32_t>& maximum) {
        bool hasValue{};
        bool hasMinimum{};
        for (;;) {
            const auto key = ReadKey();
            if (!ReadAssignment()) return false;
            if (key == "params" && filter.params.empty()) {
                if (!ReadArray([&] {
                    std::int32_t parameter{};
                    if (!ReadInteger(input_, parameter) || parameter < 0 || parameter > 0xFFFF) return false;
                    filter.params.push_back(parameter);
                    return true;
                }) || filter.params.empty()) return false;
                std::sort(filter.params.begin(), filter.params.end());
                filter.params.erase(std::unique(filter.params.begin(), filter.params.end()), filter.params.end());
            } else if (key == "value" && !hasValue) {
                if (!ReadBonusValue(comparison, value,maximum)) return false;
                hasValue = true;
            } else if (key == "min_matches" && !hasMinimum) {
                if (!ReadInteger(input_, filter.minMatches) || !filter.minMatches) return false;
                hasMinimum = true;
            } else return false;
            SkipHorizontalSpace();
            if (Take("}")) return hasValue && filter.minMatches <= filter.params.size();
            if (!Take(",")) return false;
        }
    }

    const char* ReadStatFilter(AlertRule& rule, std::string_view key, bool assigned, bool& missingPropertyData) {
        Comparison comparison{Comparison::AtLeast};
        std::int32_t value{};
        std::optional<std::int32_t> maximum;
        StatParameterFilter filter;
        const bool grouped = assigned && Take("{");
        if (grouped) {
            if (!ReadParameterFilter(filter, comparison, value,maximum))
                return "expected params, a quoted value comparison, and optional min_matches between 1 and the number of distinct params";
        } else if (assigned) {
            if (!ReadBonusValue(comparison, value,maximum)) return "expected a quoted comparison or inclusive range, such as >= 40 or 10..20";
        } else {
            if (input_.starts_with(">=")) return "write at-least comparisons as = \">= 40\"";
            if (!ReadComparison(input_, comparison) || !ReadInteger(input_, value))
                return "expected an integer comparison";
        }

        const bool property = key.starts_with("property.");
        key.remove_prefix(property ? 9 : 5);
        if (grouped && key.find('.') != std::string_view::npos)
            return "use a parameter list or a numeric layer in the key";
        if (property && (!properties_ || properties_->empty())) {
            missingPropertyData = true;
            return nullptr;
        }
        // Resolve the stat and its comparison once. Matching supplies each candidate layer in turn.
        auto& conditions = grouped ? filter.stats : rule.stats;
        const auto firstCondition=conditions.size();
        const std::optional<std::int32_t> layer = grouped ? std::optional{filter.params.front()} : std::nullopt;
        if (property) {
            if (const auto* error = AddProperty(conditions, key, comparison, value, layer)) return error;
        } else if (!AddStat(conditions, key, comparison, value, layer)) {
            return "invalid stat condition, use a Stat name from ItemStatCost.txt or a numeric ID";
        }
        for(auto i=firstCondition;i<conditions.size();++i) {
            if(conditions[i].encoding!=SkillEncoding::Plain && (comparison!=Comparison::AtLeast || value!=1 || maximum))return "chance-to-cast and charged properties test skill presence; use >= 1";
            conditions[i].maximum=maximum;
        }
        if (grouped) rule.statParameterFilters.push_back(std::move(filter));
        return nullptr;
    }

    const char* AddProperty(std::vector<StatCondition>& stats, std::string_view key,
        Comparison comparison, std::int32_t value, std::optional<std::int32_t> parameter) {
        const auto dot = key.find('.');
        const auto found = properties_->find(std::string(key.substr(0, dot)));
        if (found == properties_->end()) return "unknown property code, use the code column in Properties.txt";
        if (found->second.empty()) return "this property has a special encoding, use a stat condition instead";
        if (dot != std::string_view::npos && !ParseLayer(key.substr(dot + 1), parameter))
            return "invalid numeric property parameter";
        for (const auto& entry : found->second) {
            if (entry.usesParameter != parameter.has_value())
                return entry.usesParameter ? "this property needs a numeric parameter, for example property.skilltab.0"
                    : "this property does not take a parameter";
            if(entry.stat.encoding!=SkillEncoding::Plain && (!parameter || *parameter>1023))return "encoded skill ID must be between 0 and 1023";
            stats.push_back({entry.stat.id, parameter.value_or(entry.layer),
                value, comparison, entry.stat.shift,{},entry.stat.encoding});
        }
        return nullptr;
    }

    bool AddStat(std::vector<StatCondition>& stats, std::string_view key,
        Comparison comparison, std::int32_t value, std::optional<std::int32_t> layer) {
        constexpr std::array<std::string_view, 4> resistances{
            "fireresist", "lightresist", "coldresist", "poisonresist",
        };
        if (!layer.has_value() && key == "all_resist" && StatId(key) < 0) {
            for (const auto name : resistances) {
                const auto index = StatId(name);
                if (index < 0) return false;
                stats.push_back({index, 0, value, comparison});
            }
            return true;
        }
        constexpr std::array aliases{
            std::pair{"fire_resist", resistances[0]}, std::pair{"lightning_resist", resistances[1]},
            std::pair{"cold_resist", resistances[2]}, std::pair{"poison_resist", resistances[3]},
            std::pair{"amazon_bow_skills", std::string_view("item_addskill_tab")},
        };
        const auto dot = key.find('.');
        const auto stat = key.substr(0, dot);
        auto index = StatId(stat);
        if (index < 0 && dot == std::string_view::npos && !layer.has_value()) {
            const auto alias = std::find_if(aliases.begin(), aliases.end(),
                [&](const auto& entry) { return stat == entry.first; });
            if (alias != aliases.end()) index = StatId(alias->second);
        }
        if (index < 0) return false;
        if (dot != std::string_view::npos && !ParseLayer(key.substr(dot + 1), layer)) return false;
        stats.push_back({index, layer.value_or(0), value, comparison});
        return true;
    }

    static bool ParseLayer(std::string_view text, std::optional<std::int32_t>& layer) noexcept {
        std::int32_t parameter{};
        if (!ParseNumber(text, parameter) || parameter < 0 || parameter > 0xFFFF) return false;
        layer = parameter;
        return true;
    }

    std::int32_t StatId(std::string_view name) const {
        auto number = name;
        std::int32_t index{};
        if (ReadInteger(number, index) && number.empty() && index >= 0 && index < StatIdLimit)
            return index;
        if (statIds_ && !statIds_->empty()) {
            const auto match = statIds_->find(std::string(name));
            return match == statIds_->end() ? -1 : match->second.id;
        }
        constexpr std::array defaults{
            std::pair{"fireresist", 39}, std::pair{"lightresist", 41}, std::pair{"coldresist", 43},
            std::pair{"poisonresist", 45}, std::pair{"item_addskill_tab", 188},
            std::pair{"item_numsockets", SocketStat},
        };
        for (const auto& [stat, id] : defaults) {
            if (name == stat) return id;
        }
        return -1;
    }

    static bool ReadComparison(std::string_view& input, Comparison& result) noexcept {
        constexpr std::array operators{
            std::pair{">=", Comparison::AtLeast}, std::pair{"<=", Comparison::AtMost},
            std::pair{"==", Comparison::Equal}, std::pair{"!=", Comparison::NotEqual},
            std::pair{">", Comparison::Greater}, std::pair{"<", Comparison::Less},
        };
        for (const auto& [token, comparison] : operators) {
            if (input.starts_with(token)) {
                input.remove_prefix(std::string_view(token).size());
                result = comparison;
                return true;
            }
        }
        return false;
    }

    template<class Integer>
    static bool ReadInteger(std::string_view& input, Integer& value) noexcept {
        TrimSpace(input);
        if (input.empty()) return false;
        if (input.starts_with('+')) {
            input.remove_prefix(1);
            if (input.empty() || input.front() < '0' || input.front() > '9') return false;
        }
        const auto result = std::from_chars(input.data(), input.data() + input.size(), value);
        if (result.ec != std::errc{}) return false;
        input.remove_prefix(static_cast<std::size_t>(result.ptr - input.data()));
        return true;
    }

    template<class ReadValue>
    bool ReadArray(ReadValue readValue) {
        if (!Take("[")) return false;
        for (;;) {
            SkipTrivia();
            SkipHorizontalSpace();
            if (Take("]")) return true;
            if (!readValue()) return false;
            SkipTrivia();
            SkipHorizontalSpace();
            if (Take("]")) return true;
            if (!Take(",")) return false;
        }
    }

    template<class AddValue>
    bool ReadStrings(AddValue addValue) {
        return ReadArray([&] {
            std::string value;
            return ReadString(value) && addValue(value);
        });
    }

    bool ReadString(std::string& result,bool escapedWhitespace=false) {
        if (input_.empty() || (input_.front() != '"' && input_.front() != '\'')) return false;
        const auto quote = input_.front();
        input_.remove_prefix(1);
        result.clear();
        while (!input_.empty()) {
            auto ch = input_.front();
            input_.remove_prefix(1);
            if (ch == quote) return true;
            if (static_cast<unsigned char>(ch) < ' ' && ch != '\t') return false;
            if (ch == '\\' && quote == '"') {
                if (input_.empty()) return false;
                ch = input_.front();
                if(escapedWhitespace && (ch=='n' || ch=='r' || ch=='t')) {
                    input_.remove_prefix(1);result.push_back(ch=='n'?'\n':ch=='r'?'\r':'\t');continue;
                }
                if (ch != '\\' && ch != '"') return false;
                input_.remove_prefix(1);
            }
            result.push_back(ch);
        }
        return false;
    }

    std::string_view ReadKey() noexcept {
        SkipHorizontalSpace();
        const auto length = std::min(input_.size(), input_.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-."));
        const auto key = input_.substr(0, length);
        input_.remove_prefix(length);
        return key;
    }

    bool ReadAssignment() noexcept {
        SkipHorizontalSpace();
        if (!Take("=")) return false;
        SkipHorizontalSpace();
        return true;
    }

    bool Take(std::string_view text) noexcept {
        if (!input_.starts_with(text)) return false;
        input_.remove_prefix(text.size());
        return true;
    }

    static void TrimSpace(std::string_view& input) noexcept {
        input.remove_prefix(std::min(input.size(), input.find_first_not_of(" \t")));
    }

    void SkipHorizontalSpace() noexcept { TrimSpace(input_); }

    bool FinishLine() noexcept {
        SkipHorizontalSpace();
        if (input_.starts_with('#')) {
            input_.remove_prefix(std::min(input_.size(), input_.find('\n')));
        }
        if (Take("\r\n") || Take("\n")) {
            ++line_;
            return true;
        }
        return input_.empty();
    }

    void SkipTrivia() noexcept {
        while (!input_.empty() && FinishLine()) {}
    }

    std::string_view input_;
    const StatIds* statIds_;
    const Properties* properties_;
    const ItemTypeCatalog* itemTypes_;
    const BaseTierCatalog* baseTiers_;
    std::size_t line_{1};
    std::size_t skippedPropertyRules_{};
    std::size_t skippedItemTypeRules_{};
    std::size_t unresolvedItemTypeSelectors_{};
    std::uint32_t firstUnresolvedItemTypeId_{};
    std::size_t skippedBaseTierRules_{};
};

} // namespace CustomLootFilter
