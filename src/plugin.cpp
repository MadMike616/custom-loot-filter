#include "default_config.hpp"
#include "native_contract.hpp"
#include "ground_model_contract.hpp"
#include "filter_config.hpp"
#include "filter_store.hpp"
#include "iht_panel.hpp"
#include "item_picker.hpp"
#include "item_art.hpp"
#include "item_tint.hpp"
#include "drop_sound.hpp"

#include <D2RLPlugin/api.h>
#include <D2RLPlugin/reimplementation_exports.h>
#include <intrin.h>
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <memory>
#include <shared_mutex>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace {
using namespace CustomLootFilter;

constexpr D2RL::PluginInfo Info{
    .infoSize = D2RL::PluginInfoSize,
    .abiVersion = D2RL_PLUGIN_ABI_VERSION,
    .id = "custom-loot-filter",
    .name = "Custom Loot Filter",
    .version = "1.0.0",
    .author = "MadMike",
    .description = "Shows private drop notices and filters ground labels in offline play.",
    .flags = D2RL::PluginFlags::Client | D2RL::PluginFlags::NativeHooks,
};

struct WorldItemPacket {
    std::uint8_t opcode, action, size, category;
    std::uint32_t id;
};
static_assert(sizeof(WorldItemPacket) == 8 && offsetof(WorldItemPacket, id) == 4);

struct ClientUnit {
    std::uint32_t type, classId, id, mode;
    std::uintptr_t itemData;
};
static_assert(offsetof(ClientUnit, id) == 8 && offsetof(ClientUnit, mode) == 0xC
    && offsetof(ClientUnit, itemData) == 0x10);

struct ChatText {
    const char* data;
    std::uint64_t length;
    std::uint64_t capacity;
};

constexpr std::uint64_t InlineStringStorage = 1ULL << 63;

// Mirrors the local system entry created by D2RCore. The high bit marks the
// empty string as inline storage, which remains valid for the synchronous call.
struct ChatCategory {
    std::uint32_t type{4};
    std::uint32_t reserved{};
    char* text{empty};
    std::uint64_t length{};
    std::uint64_t capacity{InlineStringStorage | 15};
    char empty[16]{};
};
static_assert(offsetof(ChatCategory, text) == 8 && offsetof(ChatCategory, empty) == 0x20);

struct ChatOptional {
    std::uint64_t value{};
    std::uint64_t present{};
};
static_assert(offsetof(ChatText, length) == 8 && offsetof(ChatOptional, present) == 8);

using GroundHandler = void(__fastcall*)(const void*);
using GetCodeFn = std::uint32_t(__fastcall*)(const void*);
using GetGroundPaletteFn = std::uint32_t(__fastcall*)(const void*);
using ReadStatFn = std::int32_t(__fastcall*)(const void*, std::int32_t, std::int32_t) noexcept;
using FindServerUnitFn = const void*(__fastcall*)(const void*, std::uint32_t, std::uint32_t) noexcept;
using GetChatStateFn = void*(__fastcall*)();
using PushChatEntryFn = void(__fastcall*)(void*, const ChatText*, std::uint32_t, bool,
    ChatCategory*, ChatOptional*, ChatOptional*, ChatOptional*, ChatOptional*, bool);
using PaintLabelFn = void(__fastcall*)(const void*, const void*, const void*) noexcept;
using FormatLabelFn = std::uint8_t(__fastcall*)(const void*, void*, void*, std::uint32_t,
    std::uint32_t, std::uint8_t) noexcept;
using WriteGroundNameFn = std::uint64_t(__fastcall*)(const void*, char*, std::int32_t, void*) noexcept;
using DrawLabelRectFn = void(__fastcall*)(int, int, int, int, const float*, int) noexcept;
using IsHdFn = bool(__fastcall*)() noexcept;
using LegacyLabelCenterFn = std::uint64_t(__fastcall*)(std::uint64_t) noexcept;

const D2RL::PluginContext* Context{};
const D2RL::LifecycleService* Lifecycle{};
const D2RL::ThreadService* Threads{};
const D2RL::LocalizationService* Localization{};
Iht::Connection SettingsMenu;
std::uintptr_t CoreBase{};
void* OriginalGroundHandler{};
void* OriginalLabelPaint{};
void* OriginalLabelFormat{};
void* OriginalGroundName{};
DrawLabelRectFn DrawLabelRect{};
IsHdFn IsHdGraphics{};
LegacyLabelCenterFn LegacyLabelCenter{};
GetCodeFn GetItemCode{};
GetGroundPaletteFn GetGroundPalette{};
ReadStatFn ReadItemStat{};
FindServerUnitFn FindServerUnit{};
D2RL::Reimplementations::GetLevelIdFromUnitFn GetItemLevel{};
GetChatStateFn GetChatState{};
PushChatEntryFn PushChatEntry{};
bool EtherealFlagsVerified{};
bool RunewordFlagsVerified{};
bool RecordIndexVerified{};
bool PlayerBucketsVerified{};
bool ItemModifierListsVerified{};
Config Settings;
std::shared_mutex SettingsMutex;
// Formatting can call another hooked function on the same thread.
thread_local unsigned SettingsReadDepth{};
struct SettingsReadGuard {
    SettingsReadGuard() { if (!SettingsReadDepth++) SettingsMutex.lock_shared(); }
    ~SettingsReadGuard() { if (!--SettingsReadDepth) SettingsMutex.unlock_shared(); }
};
StatIds AvailableStats;
Properties AvailableProperties;
ItemTypeCatalog AvailableTypes;
BaseTierCatalog AvailableTiers;
Editor::Store FilterStore;
std::string ActiveSource;

struct Notice {
    std::uint32_t code{};
    const AlertRule* rule{};
    char itemColor{UniqueGold};
    const AlertRule* soundRule{};
};

static_assert(UniqueGold == '0' + Native::UniqueItemColor);

struct DropMatch {
    std::uint32_t id, classId, code;
    Quality quality;
    bool outsideTown;
    char groundColor;
    std::optional<bool> ethereal;
    std::optional<bool> runeword;
    std::optional<std::int32_t> recordIndex;
    std::int32_t areaId{};
};

constexpr std::uint32_t ItemUnitType = 4;
constexpr auto PlayerUnitType = static_cast<std::uint32_t>(D2RL::Lifecycle::UnitType::Player);
constexpr std::int32_t PlayerLevelStat = 12;
constexpr std::int32_t GoldStat = 14;
constexpr auto GoldCode = PackCode("gld");
constexpr std::uint32_t GroundMode = 3;
constexpr std::uint32_t DroppingMode = 5;
constexpr std::uint32_t NewDropFlag = 0x2000;
constexpr std::uint32_t IdentifiedFlag = 0x10;
constexpr std::uint8_t OfflineMode = 3;
constexpr std::size_t GameModeOffset = 0x101;
constexpr std::size_t ItemFlagsOffset = 0x18;
constexpr std::size_t UnitBucketLink = 0x158;
constexpr std::size_t UnitBuckets = 128;

using Kind = D2RL::Lifecycle::GameplayEventKind;
constexpr std::array GameplayEvents{Kind::GameJoined, Kind::LocalPlayerReady, Kind::GameLeft};
std::array<D2RL::Lifecycle::ListenerHandle, GameplayEvents.size()> Listeners{};
std::atomic_bool Active{};
std::atomic_uint64_t Session{};
std::atomic_uint32_t LocalPlayerId{D2RL::Lifecycle::InvalidUnitId};
std::atomic_bool GroundModelHideVerified{};
std::atomic_bool HasModelHideRules{};

#include "reveal_hidden.hpp"

std::mutex PendingMutex;
std::array<Notice, 128> Pending{};
std::unordered_set<std::uint32_t> Announced;
std::size_t PendingCount{};
bool FlushQueued{};
bool QueueWarningLogged{};
std::array<DropMatch, Pending.size()> PendingStatChecks{};
std::size_t PendingStatCount{};
bool StatCheckQueued{};

struct LabelStyle {
    const NamedColor* border{};
    bool hidden{};
    const std::string* label{};
    const NamedColor* background{};
    LabelAnimation animation{},backgroundAnimation{};
    bool pending{}; // Initial authoritative result not ready; never a hide setting.
};
struct LabelFormatting {
    const void* unit{};
    char* text{};
    LabelStyle style{};
};
thread_local LabelFormatting CurrentLabel;
struct CachedLabel {
    std::uint64_t refreshAt{};
    LabelStyle style{};
    std::uint64_t firstSeen{};
    std::uint64_t lastSeen{};
    bool resolved{},queued{};
};

std::unordered_map<std::uint32_t, CachedLabel> GroundLabels;
std::array<std::uint32_t, Pending.size()> PendingLabelIds{};
std::size_t PendingLabelCount{};
bool LabelCheckQueued{};

bool ReadBytes(std::uintptr_t address, void* output, std::size_t size) noexcept {
    SIZE_T copied{};
    return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
        output, size, &copied) != FALSE && copied == size;
}

template<class T>
bool Read(std::uintptr_t address, T& output) noexcept {
    return ReadBytes(address, &output, sizeof(output));
}

std::uintptr_t OfflineGame() noexcept {
    std::uintptr_t game{};
    std::uint8_t mode{};
    return Read(Context->exeBase + Native::ActiveGame, game) && game
        && Read(game + GameModeOffset, mode) && mode == OfflineMode ? game : 0;
}

enum class LookupResult { Absent, Found, Invalid };

LookupResult FindClientItem(std::uint32_t id, std::uintptr_t& address, ClientUnit& header) noexcept {
    const auto bucket = ItemUnitType * UnitBuckets + (id & (UnitBuckets - 1));
    if (!Read(Context->exeBase + Native::ClientUnitTable + bucket * sizeof(address), address))
        return LookupResult::Invalid;

    for (std::size_t depth = 0; address && depth < 256; ++depth) {
        if (!Read(address, header)) return LookupResult::Invalid;
        if (header.type == ItemUnitType && header.id == id) return LookupResult::Found;
        if (!Read(address + UnitBucketLink, address)) return LookupResult::Invalid;
    }
    return address ? LookupResult::Invalid : LookupResult::Absent;
}

bool IsFreshDrop(const ClientUnit& item) noexcept {
    if (!item.itemData) return false;
    if (item.mode == DroppingMode) return true;

    // A room reload can recreate an existing item with a new unit ID. That
    // path clears the flag that makes a fresh ground item start falling.
    std::uint32_t flags{};
    return item.mode == GroundMode && Read(item.itemData + ItemFlagsOffset, flags)
        && (flags & NewDropFlag) != 0;
}

bool ChatTargetsMatch() noexcept {
    std::uintptr_t getter{}, append{};
    return Read(CoreBase + Native::CoreGetChatStateSlot, getter)
        && getter == Context->exeBase + Native::GetChatState.rva
        && Read(CoreBase + Native::CorePushChatEntrySlot, append)
        && append == Context->exeBase + Native::AppendChat.rva;
}

void PrepareNoticeName(char* name, std::size_t length) noexcept {
    std::string_view remaining{name, length};
    char* output = name;
    while (!remaining.empty()) {
        std::size_t colorPrefix{};
        if (remaining.starts_with("\xEE\x81\xBE") || remaining.starts_with("\xC3\xBF" "c"))
            colorPrefix = 3;
        else if (remaining.starts_with("\xFF" "c"))
            colorPrefix = 2;
        if (colorPrefix && remaining.size() > colorPrefix
            && remaining[colorPrefix] >= '!' && remaining[colorPrefix] <= '~') {
            remaining.remove_prefix(colorPrefix + 1);
            continue;
        }
        const auto ch = remaining.front();
        *output++ = static_cast<unsigned char>(ch) < ' ' ? ' ' : ch;
        remaining.remove_prefix(1);
    }
    *output = '\0';
}

struct ItemTextName {std::string key,name;};
std::unordered_map<std::uint32_t,ItemTextName> ItemTextNames;
// Localization runs at display time; table fallback also supports custom codes.
std::string_view ItemReferenceName(std::uint32_t code,char* buffer,std::size_t capacity) noexcept {
    const auto found=ItemTextNames.find(code);const auto raw=UnpackCode(code);
    const auto lookup=[&](const char* value)->bool {
        char key[512]{};if(std::snprintf(key,sizeof(key),"d2r:%s",value)>=sizeof(key))return false;
        std::uint32_t required{};
        if(!Localization)return false;
        const auto local=ModLocalizationKey(value);
        auto status=Localization->getStringByKey(Context,local.data(),buffer,static_cast<std::uint32_t>(capacity),&required);
        if(status!=D2RL::Localization::Result::Success)status=Localization->getStringByKey(Context,key,buffer,static_cast<std::uint32_t>(capacity),&required);
        if(status
            !=D2RL::Localization::Result::Success || required<=1 || required>capacity || buffer[required-1])return false;
        PrepareNoticeName(buffer,required-1);
        return buffer[0] && std::string_view(buffer)!=key && std::string_view(buffer)!=local.data();
    };
    if(found!=ItemTextNames.end() && !found->second.key.empty() && lookup(found->second.key.c_str()))return buffer;
    if(lookup(raw.data()))return buffer;
    const std::string_view fallback=found==ItemTextNames.end()?std::string_view(raw.data()):std::string_view(found->second.name);
    if(fallback.size()<capacity) {std::memcpy(buffer,fallback.data(),fallback.size());buffer[fallback.size()]=0;PrepareNoticeName(buffer,fallback.size());return buffer;}
    std::snprintf(buffer,capacity,"%s",raw.data());return buffer;
}

void ShowNotice(void* chat, Notice notice) noexcept {
    const auto codeText = UnpackCode(notice.code);
    char key[12]{};
    std::snprintf(key, sizeof(key), "d2r:%s", codeText.data());
    char name[224]{};
    std::uint32_t required{};
    std::string_view display = codeText.data();
    if(!notice.rule)return;
    const std::string_view message=notice.rule->notifyFormat.empty()?notice.rule->notify:notice.rule->notifyFormat;
    const auto item = message.find(ItemPlaceholder);
    if (item != std::string_view::npos && Localization
        && Localization->getStringByKey(Context, key, name, sizeof(name), &required)
            == D2RL::Localization::Result::Success
        && required > 1 && required <= sizeof(name) && name[required - 1] == '\0') {
        PrepareNoticeName(name, required - 1);
        if (name[0]) display = name;
    }

    constexpr std::string_view colorMarker = "\xEE\x81\xBE";
    // A compiled tag can expand to four bytes. The bounded writer below also
    // accounts for item color changes and never publishes a partial message.
    char line[MaxNoticeTemplateBytes * 4 + sizeof(name) + 16]{};
    std::size_t length{};
    const auto append=[&](std::string_view part) {
        if(part.size()>=sizeof(line)-length)return false;
        length+=part.copy(line+length,part.size());return true;
    };
    const auto color=[&](char code) {return append(colorMarker) && append(std::string_view(&code,1));};
    char textColor=DefaultTextColor;bool explicitColor=false;
    for(std::size_t i=0;i<message.size();) {
        const auto remaining=message.substr(i);
        if(remaining.starts_with(ItemPlaceholder)) {
            const auto itemColor=explicitColor?textColor:notice.itemColor;
            if(itemColor!=textColor && !color(itemColor))return;
            if(!append(display))return;
            if(itemColor!=textColor && !color(textColor))return;
            i+=ItemPlaceholder.size();
        } else if(const auto token=ReadItemTextToken(remaining);token.length && token.code) {
            char referenced[224]{};
            if(!append(ItemReferenceName(token.code,referenced,sizeof(referenced))))return;
            i+=token.length;
        } else if(remaining.starts_with(colorMarker) && remaining.size()>colorMarker.size()) {
            textColor=remaining[colorMarker.size()];explicitColor=true;
            if(!color(textColor))return;i+=colorMarker.size()+1;
        } else if(message[i]==RestoreLabelColor) {
            textColor=DefaultTextColor;explicitColor=false;if(!color(textColor))return;++i;
        } else {if(!append(remaining.substr(0,1)))return;++i;}
    }
    const ChatText text{line, length, InlineStringStorage | (sizeof(line) - 1)};
    ChatCategory category;
    ChatOptional optional[4]{};
    PushChatEntry(chat, &text, DefaultTextColor-'0', false, &category, &optional[0], &optional[1],
        &optional[2], &optional[3], false);
}

void __cdecl FlushNotices(const D2RL::PluginContext*, void*) noexcept {
    SettingsReadGuard settingsGuard;
    std::array<Notice, Pending.size()> notices{};
    std::size_t count{};
    std::uint64_t session{};
    {
        std::lock_guard lock(PendingMutex);
        count = PendingCount;
        std::copy_n(Pending.begin(), count, notices.begin());
        session = Session.load();
        PendingCount = 0;
        FlushQueued = false;
    }

    if (!count || !Active.load() || !session || Session.load() != session || !OfflineGame())
        return;
    const bool chatWanted=std::any_of(notices.begin(),notices.begin()+count,[](const auto& notice){return notice.rule!=nullptr;});
    if (chatWanted && !ChatTargetsMatch()) {
        Context->LogError("Custom Loot Filter disabled because the local chat routes changed.");
        Active.store(false);
        return;
    }
    if (auto* chat = chatWanted?GetChatState():nullptr) {
        for (std::size_t i = 0; i < count; ++i) if(notices[i].rule)ShowNotice(chat, notices[i]);
    }
    // At most three distinct cues per flush; rule order is audio priority.
    std::array<const AlertRule*,3> sounds{};
    for(std::size_t i=0;i<count;++i)if(const auto* rule=notices[i].soundRule) {
        bool duplicate=false;for(auto& chosen:sounds)if(chosen && chosen->sound==rule->sound) {if(rule<chosen)chosen=rule;duplicate=true;}
        if(duplicate) {
            std::sort(sounds.begin(),sounds.end(),[](const auto* a,const auto* b){return a && (!b || a<b);});
            continue;
        }
        for(auto& chosen:sounds)if(!chosen || rule<chosen) {std::swap(chosen,rule);if(!rule)break;}
    }
    std::sort(sounds.begin(),sounds.end(),[](const auto* a,const auto* b){return a && (!b || a<b);});
    for(const auto* rule:sounds)if(rule)(void)DropSounds::Play(rule->sound,static_cast<std::size_t>(rule-Settings.rules.data()));
}

char GroundItemColor(const void* unit) noexcept {
    if (!GetGroundPalette) return UniqueGold;
    const auto index = GetGroundPalette(unit);
    return index < 0x27 ? static_cast<char>('0' + index) : UniqueGold;
}

void QueueNotice(std::uint64_t session, const DropMatch& item, const AlertRule* rule, const AlertRule* soundRule=nullptr) noexcept {
    if((!rule || rule->notify.empty()) && (!soundRule || soundRule->sound.empty()))return;
    const Notice notice{item.code, rule, rule && rule->itemColor ? rule->itemColor : item.groundColor,soundRule};
    std::lock_guard lock(PendingMutex);
    if (!Active.load() || Session.load() != session) return;
    try {
        if (PendingCount < Pending.size()) {
            if (!Announced.insert(item.id).second) return;
            if (!FlushQueued) {
                FlushQueued = Threads->runOnUiThread(Context, FlushNotices, nullptr)
                    == D2RL::Threads::Result::Success;
            }
            if (FlushQueued) {
                Pending[PendingCount++] = notice;
                return;
            }
            Announced.erase(item.id);
        }
    } catch (...) {
        // A notice is optional. Leave the native item handling result intact.
    }
    if (!QueueWarningLogged) {
        Context->LogWarn("Custom Loot Filter could not queue a notice on the UI thread.");
        QueueWarningLogged = true;
    }
}

bool IsOutsideTown(const void* unit) noexcept {
    const auto level = GetItemLevel ? GetItemLevel(unit) : 0;
    return level > 0 && !IsTownArea(level);
}

std::optional<std::int32_t> ReadRecordIndex(const ClientUnit& item, Quality quality) noexcept {
    std::int32_t index{};
    if (!RecordIndexVerified || (quality != Quality::Inferior && quality != Quality::Set && quality != Quality::Unique))
        return std::nullopt;
    return Read(item.itemData + 0x34, index) && index >= 0 ? std::optional{index} : std::nullopt;
}

DropMatch ReadDropMatch(const ClientUnit& item, const void* unit) noexcept {
    const auto code = PackCode(UnpackCode(GetItemCode(unit)).data());
    std::uint32_t rawQuality{}, flags{};
    const auto quality = Read(item.itemData, rawQuality) && rawQuality < QualityNames.size()
        ? static_cast<Quality>(rawQuality) : Quality::Unknown;
    DropMatch drop{item.id, item.classId, code, quality, IsOutsideTown(unit), UniqueGold,
        std::nullopt, std::nullopt, ReadRecordIndex(item, quality),GetItemLevel?GetItemLevel(unit):0};
    if ((EtherealFlagsVerified || RunewordFlagsVerified) && Read(item.itemData + ItemFlagsOffset, flags)) {
        if (EtherealFlagsVerified) drop.ethereal = (flags & Native::EtherealItemFlag) != 0;
        if (RunewordFlagsVerified) drop.runeword = (flags & Native::RunewordItemFlag) != 0;
    }
    return drop;
}

bool RuleSelectsBase(const AlertRule& rule, const DropMatch& item) noexcept {
    return rule.enabled && (rule.codes.empty() || rule.codes.contains(item.code))
        && !rule.excludedCodes.contains(item.code)
        && (!rule.itemTypeCodes || rule.itemTypeCodes->contains(item.code))
        && (!rule.baseTierCodes || rule.baseTierCodes->contains(item.code))
        && (rule.qualities.empty() || rule.qualities.contains(item.quality))
        && (!rule.excludeTowns || item.outsideTown)
        && (rule.excludedAreas.empty() || (item.areaId>0 && !rule.excludedAreas.contains(item.areaId)))
        && (!rule.ethereal.has_value() || item.ethereal == rule.ethereal)
        && (!rule.runeword.has_value() || item.runeword == rule.runeword)
        && (!rule.goldAmount || item.code == GoldCode);
}

bool RuleSelects(const AlertRule& rule, const DropMatch& item) noexcept {
    return RuleSelectsBase(rule, item) && (!rule.HasRecordIndexes()
        || (item.recordIndex && rule.SelectsRecord(item.quality,*item.recordIndex)));
}

bool RuleNeedsStats(const AlertRule& rule) noexcept {
    return rule.goldAmount || !rule.stats.empty() || !rule.statParameterFilters.empty() || !rule.sockets.empty();
}

bool UsesItemModifierLists(const StatCondition& condition) noexcept {
    // D2R can leave these modifiers out of the unit's computed stat totals.
    constexpr std::array modifierStats{16, 17, 18}; // Enhanced Defense and both Enhanced Damage values.
    return std::find(modifierStats.begin(), modifierStats.end(), condition.index) != modifierStats.end();
}

bool RuleNeedsItemModifierLists(const AlertRule& rule) noexcept {
    return std::any_of(rule.stats.begin(), rule.stats.end(), UsesItemModifierLists)
        || std::any_of(rule.statParameterFilters.begin(), rule.statParameterFilters.end(), [](const auto& filter) {
            return std::any_of(filter.stats.begin(), filter.stats.end(), UsesItemModifierLists);
        });
}

struct ModifierList {
    std::array<std::byte, 0x1C> beforeFlags;
    std::int32_t flags;
    std::uint32_t state;
    std::array<std::byte, 0xC> beforeStats;
    std::uintptr_t entries;
    std::uint64_t count;
    std::array<std::byte, 0x28> beforeNext;
    std::uintptr_t next;
};
struct WideModifier { std::uint32_t layer, stat; std::int32_t value; std::uint32_t reserved; };
static_assert(offsetof(ModifierList, flags) == 0x1C && offsetof(ModifierList, state) == 0x20
    && offsetof(ModifierList, entries) == 0x30 && offsetof(ModifierList, next) == 0x68
    && sizeof(WideModifier) == 16 && offsetof(WideModifier, value) == 8);

std::optional<std::int32_t> ReadModifierFromLists(const void* unit, std::int32_t stat,
    std::int32_t layer) noexcept {
    if (!ItemModifierListsVerified) return std::nullopt;
    std::uintptr_t listRoot{};
    if (!Read(reinterpret_cast<std::uintptr_t>(unit) + 0x88, listRoot)) return std::nullopt;
    if (!listRoot) return 0;
    std::int32_t rootFlags{};
    if (!Read(listRoot + 0x1C, rootFlags)) return std::nullopt;
    if (rootFlags >= 0) return 0;
    std::array<std::uintptr_t, 2> heads{};
    if (!Read(listRoot + 0x90, heads)) return std::nullopt;

    // The two native chains can share lists. Count each permanent modifier
    // once, and prefer the magic properties when both representations exist.
    std::array<std::uintptr_t, 64> visited{};
    std::size_t visitedCount{};
    std::array<WideModifier, 512> entries;
    std::int64_t total{}, magicTotal{};
    bool hasMagic{};
    for (auto list : heads) {
        const auto chainStart = visited.begin() + visitedCount;
        while (list) {
            const auto end = visited.begin() + visitedCount;
            const auto prior = std::find(visited.begin(), end, list);
            if (prior != end) {
                if (prior >= chainStart) return std::nullopt;
                break;
            }
            if (visitedCount == visited.size()) return std::nullopt;
            visited[visitedCount++] = list;
            ModifierList header{};
            if (!Read(list, header)) return std::nullopt;
            list = header.next;
            if (header.flags < 0 || header.state || !header.count) continue;
            if (header.count > entries.size()
                || !ReadBytes(header.entries, entries.data(), header.count * sizeof(WideModifier)))
                return std::nullopt;
            for (std::size_t i = 0; i < header.count; ++i) {
                const auto& entry = entries[i];
                if (entry.stat != static_cast<std::uint32_t>(stat) || entry.layer != static_cast<std::uint32_t>(layer))
                    continue;
                total += entry.value;
                if (header.flags & 0x40) {
                    hasMagic = true;
                    magicTotal += entry.value;
                }
            }
        }
    }
    const auto value = hasMagic ? magicTotal : total;
    if (value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max())
        return std::nullopt;
    return static_cast<std::int32_t>(value);
}

bool RuleStatsMatch(const AlertRule& rule, const void* unit) noexcept {
    if (!RuleNeedsStats(rule)) return true;
    if (!unit || !ReadItemStat) return false;
    if (rule.goldAmount) {
        const auto amount = static_cast<std::uint32_t>(ReadItemStat(unit, GoldStat, 0));
        if (!amount || !rule.goldAmount->Matches(amount)) return false;
    }
    if (!rule.sockets.empty() && !rule.sockets.contains(ReadItemStat(unit, SocketStat, 0)))
        return false;
    const auto matchesStat = [&](const StatCondition& condition, std::int32_t layer) {
        if(condition.encoding!=SkillEncoding::Plain) {
            if(layer<0 || layer>1023)return false;
            // Packed skill effects use a 10-bit skill ID and 6-bit level.
            // Probe the bounded level range through the existing guarded stat
            // reader; no native list layout or additional hook is needed.
            for(std::int32_t level=1;level<=63;++level) {
                const auto packed=ReadItemStat(unit,condition.index,(layer<<6)|level);
                if(packed<=0)continue;
                if(condition.encoding==SkillEncoding::Charges) {
                    const auto maximum=static_cast<std::uint32_t>(packed)>>8;
                    if(maximum==0 || maximum>255 || (static_cast<std::uint32_t>(packed)&255)>maximum)continue;
                }
                return true; // Presence, including a charged skill with zero charges left.
            }
            return false;
        }
        const auto value = ReadItemStat(unit, condition.index, layer);
        if (value || !UsesItemModifierLists(condition)) return condition.Matches(value);
        const auto modifier = ReadModifierFromLists(unit, condition.index, layer);
        return modifier && condition.Matches(*modifier);
    };
    const auto matchesParameters=[&](const auto& filter) {
        auto remaining = filter.minMatches;
        for (const auto layer : filter.params) {
            const auto matches = std::all_of(filter.stats.begin(), filter.stats.end(), [&](const StatCondition& condition) {
                return matchesStat(condition, layer);
            });
            if (matches && --remaining == 0) return true;
        }
        return false;
    };
    const auto matchesGroup=[&](const AlertRule::BonusGroup& group) {
        for(auto i=group.statBegin;i<group.statEnd;++i)if(!matchesStat(rule.stats[i],rule.stats[i].layer))return false;
        for(auto i=group.parameterBegin;i<group.parameterEnd;++i)if(!matchesParameters(rule.statParameterFilters[i]))return false;
        return true;
    };
    // OR joins complete Property/Stat fields. A compound property such as
    // All Resistances still requires all of its own component stats.
    if(rule.anyBonus && !rule.bonusGroups.empty())return std::any_of(rule.bonusGroups.begin(),rule.bonusGroups.end(),matchesGroup);
    if(!rule.bonusOrGroups.empty())return std::all_of(rule.bonusOrGroups.begin(),rule.bonusOrGroups.end(),[&](const auto& alternatives) {
        return std::any_of(alternatives.begin(),alternatives.end(),[&](const auto index) {
            return index && index<=rule.bonusGroups.size() && matchesGroup(rule.bonusGroups[index-1]);
        });
    });
    return std::all_of(rule.stats.begin(),rule.stats.end(),[&](const auto& condition){return matchesStat(condition,condition.layer);})
        && std::all_of(rule.statParameterFilters.begin(),rule.statParameterFilters.end(),matchesParameters);
}

bool IsGroundItem(const ClientUnit& item) noexcept {
    return item.type == ItemUnitType && item.id != D2RL::Lifecycle::InvalidUnitId
        && item.itemData && (item.mode == GroundMode || item.mode == DroppingMode);
}

const void* FindGroundServerItem(std::uintptr_t game, std::uint32_t id, ClientUnit& item) noexcept {
    if (!FindServerUnit) return nullptr;
    const auto* unit = FindServerUnit(reinterpret_cast<const void*>(game), ItemUnitType, id);
    if (!Read(reinterpret_cast<std::uintptr_t>(unit), item) || !IsGroundItem(item) || item.id != id)
        return nullptr;
    return unit;
}

std::optional<std::uint32_t> ReadPlayerLevel(std::uintptr_t game) noexcept {
    const auto id = LocalPlayerId.load();
    if (!PlayerBucketsVerified || !FindServerUnit || !ReadItemStat || id == D2RL::Lifecycle::InvalidUnitId)
        return std::nullopt;
    const auto* unit = FindServerUnit(reinterpret_cast<const void*>(game), PlayerUnitType, id);
    ClientUnit player{};
    if (!Read(reinterpret_cast<std::uintptr_t>(unit), player) || player.type != PlayerUnitType || player.id != id)
        return std::nullopt;
    const auto level = ReadItemStat(unit, PlayerLevelStat, 0);
    if (level <= 0) return std::nullopt;
    return static_cast<std::uint32_t>(level);
}

bool RuleLevelMatches(const AlertRule& rule, std::optional<std::uint32_t> level) noexcept {
    return !rule.playerLevel || (level && rule.playerLevel->Matches(*level));
}

bool RuleChangesLabel(const AlertRule& rule) noexcept {
    return rule.hide.value_or(false) || rule.label.has_value() || rule.animation!=LabelAnimation::None || rule.backgroundAnimation!=LabelAnimation::None || rule.backgroundColor;
}

std::optional<LabelStyle> TryMatchLabel(std::uintptr_t game, std::uint32_t id,
    std::optional<std::uint32_t> playerLevel = std::nullopt) noexcept {
    ClientUnit item{};
    const auto* unit = FindGroundServerItem(game, id, item);
    if (!unit) return {};
    const auto drop = ReadDropMatch(item, unit);
    if (!drop.code || (drop.quality == Quality::Unknown && drop.code != GoldCode)) return {};
    LabelStyle style;
    bool visibilityMatched{},animationMatched{},backgroundAnimationMatched{};
    for (const auto& rule : Settings.rules) {
        const bool checksVisibility = rule.hide.has_value() && !visibilityMatched;
        const bool checksBorder = rule.borderColor && !style.border;
        const bool checksText = rule.label.has_value() && !style.label;
        const bool checksBackground=rule.backgroundColor && !style.background;
        const bool checksAnimation=rule.animation!=LabelAnimation::None && !animationMatched;
        const bool checksBackgroundAnimation=rule.backgroundAnimation!=LabelAnimation::None && !backgroundAnimationMatched;
        if ((!checksVisibility && !checksBorder && !checksText && !checksBackground && !checksAnimation && !checksBackgroundAnimation) || !RuleSelects(rule, drop)
            || !RuleLevelMatches(rule, playerLevel) || !RuleStatsMatch(rule, unit))
            continue;
        if (checksVisibility) {
            if (*rule.hide) return LabelStyle{.hidden = true};
            visibilityMatched = true;
        }
        if (checksBorder) style.border = rule.borderColor;
        if (checksText) style.label = &*rule.label;
        if(checksBackground)style.background=rule.backgroundColor;
        if(checksAnimation) {style.animation=rule.animation;animationMatched=true;}
        if(checksBackgroundAnimation) {style.backgroundAnimation=rule.backgroundAnimation;backgroundAnimationMatched=true;}
        if (visibilityMatched && style.border && style.label && style.background && animationMatched && backgroundAnimationMatched) break;
    }
    return style;
}

LabelStyle MatchLabel(std::uintptr_t game,std::uint32_t id,std::optional<std::uint32_t> playerLevel=std::nullopt) noexcept {
    return TryMatchLabel(game,id,playerLevel).value_or(LabelStyle{});
}

void __cdecl CheckGroundLabels(const D2RL::PluginContext*, void*) noexcept {
    SettingsReadGuard settingsGuard;
    std::array<std::uint32_t, PendingLabelIds.size()> ids{};
    std::size_t count{};
    std::uint64_t session{};
    {
        std::lock_guard lock(PendingMutex);
        count = PendingLabelCount;
        std::copy_n(PendingLabelIds.begin(), count, ids.begin());
        session = Session.load();
        PendingLabelCount = 0;
        LabelCheckQueued = false;
    }
    if (!count || !Active.load() || !session) return;
    const auto game = OfflineGame();
    if (!game) return;
    const auto playerLevel = ReadPlayerLevel(game);
    for (std::size_t i = 0; i < count && Active.load() && Session.load() == session; ++i) {
        const auto style = TryMatchLabel(game, ids[i], playerLevel);
        std::lock_guard lock(PendingMutex);
        if (!Active.load() || Session.load() != session) return;
        if (const auto entry = GroundLabels.find(ids[i]); entry != GroundLabels.end()) {
            auto& match=entry->second;match.queued=false;
            if(style) {match.style=*style;match.resolved=true;match.refreshAt=GetTickCount64()+1000;}
            else match.refreshAt=GetTickCount64()+16; // Item/server data may arrive just after the client label.
        }
    }
}

LabelStyle StyleForLabel(std::uint32_t id, std::uint64_t session) noexcept {
    constexpr std::size_t MaxCachedLabels = 8192;
    constexpr std::uint64_t InitialWaitMilliseconds = 250;
    const auto now = GetTickCount64();
    std::lock_guard lock(PendingMutex);
    if (!Active.load() || Session.load() != session) return {};
    auto entry = GroundLabels.find(id);
    try {
        if (entry == GroundLabels.end()) {
            if (GroundLabels.size() >= MaxCachedLabels) {
                std::erase_if(GroundLabels, [now](const auto& label) {
                    return !label.second.queued && now-label.second.lastSeen>=5000;
                });
                if (GroundLabels.size() >= MaxCachedLabels) return {};
            }
            entry = GroundLabels.try_emplace(id).first;entry->second.firstSeen=now;
        }
        auto& match = entry->second;
        match.lastSeen=now;
        if (!match.queued && match.refreshAt <= now && PendingLabelCount < PendingLabelIds.size()) {
            if (!LabelCheckQueued)
                LabelCheckQueued = Threads->runOnGameThread(Context, CheckGroundLabels, nullptr)
                    == D2RL::Threads::Result::Success;
            if (LabelCheckQueued) {PendingLabelIds[PendingLabelCount++] = id;match.queued=true;}
            else match.refreshAt=now+16;

        }
        auto style=match.style;
        style.pending=!match.resolved && now-match.firstSeen<InitialWaitMilliseconds;
        if(RevealHidden::Held()) {style.hidden=false;style.pending=false;}
        return style;
    } catch (...) {
        return {};
    }
}

// These native helpers are pure getters. Their verified null path returns zero
// and their non-null path only reads flagsEx. We replace them without requesting
// a trampoline: their short conditional prologue cannot be copied verbatim to a
// different address. The SEH leaves keep invalid native pointers out of C++ code.
std::uint32_t ReadRenderFlags(const void* unit) noexcept {
    if(!unit)return 0;
    __try {return *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<std::uintptr_t>(unit)+GroundModelNative::FlagsExOffset);}
    __except(EXCEPTION_EXECUTE_HANDLER) {return 0;}
}

bool ReadRenderItem(const void* unit,ClientUnit& item) noexcept {
    if(!unit)return false;
    __try {item=*static_cast<const ClientUnit*>(unit);return true;}
    __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
}

bool RenderOfflineGame() noexcept {
    __try {
        const auto game=*reinterpret_cast<const std::uintptr_t*>(Context->exeBase+Native::ActiveGame);
        return game && *reinterpret_cast<const std::uint8_t*>(game+GameModeOffset)==OfflineMode;
    } __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
}

bool HideGroundModel(const void* unit) noexcept {
    if(!GroundModelHideVerified.load() || !HasModelHideRules.load() || !Active.load())return false;
    const auto session=Session.load();
    if(!session)return false;
    ClientUnit item{};
    if(!ReadRenderItem(unit,item) || item.type!=ItemUnitType || !item.itemData
        || item.id==D2RL::Lifecycle::InvalidUnitId || (item.mode!=GroundMode && item.mode!=DroppingMode))return false;
    SettingsReadGuard settingsGuard;
    if(!RenderOfflineGame())return false;
    // The game-thread matcher also handles stats, areas, level ranges and the
    // first matching Show/Hide action. Rendering only consumes its cached result.
    return StyleForLabel(item.id,session).hidden;
}

std::uint32_t RenderFlagsResult(const void* unit,std::uint32_t mask,std::uintptr_t caller) noexcept {
    const auto original=(ReadRenderFlags(unit)&mask)!=0;
    const bool hdNoDraw=mask==GroundModelNative::NoDraw && caller==GroundModelNative::HdNoDrawReturn;
    const bool visible=mask==GroundModelNative::Visible && (caller==GroundModelNative::HdVisibleReturn
        || caller==GroundModelNative::SdVisibleReturn || caller==GroundModelNative::SelectionVisibleReturn);
    if((hdNoDraw && !original) || (visible && original)) {
        if(HideGroundModel(unit))return hdNoDraw?1:0;
    }
    return original?1:0;
}

std::uint32_t NoDrawResult(const void* unit,std::uintptr_t caller) noexcept {
    const auto original=(ReadRenderFlags(unit)&GroundModelNative::NoDraw)!=0;
    if(!original && (caller==GroundModelNative::SdNoDrawReturn || caller==GroundModelNative::OverlayNoDrawReturn)
        && HideGroundModel(unit))return 1;
    return original?1:0;
}

std::uint32_t __fastcall QueryRenderFlags(const void* unit,std::uint32_t mask) noexcept {
    return RenderFlagsResult(unit,mask,reinterpret_cast<std::uintptr_t>(_ReturnAddress())-Context->exeBase);
}

std::uint32_t __fastcall QueryNoDraw(const void* unit) noexcept {
    return NoDrawResult(unit,reinterpret_cast<std::uintptr_t>(_ReturnAddress())-Context->exeBase);
}

#include "ground_gleam_contract.hpp"
#include "ground_gleam.hpp"

struct LabelPoint { std::int32_t x, y; };
struct GroundLabelRect {
    LabelPoint topLeft;
    std::int32_t width, height;
    std::uint32_t id;
};
static_assert(sizeof(LabelPoint) == sizeof(std::uint64_t)
    && sizeof(GroundLabelRect) == 0x14 && offsetof(GroundLabelRect, id) == 0x10);

void DrawBorder(GroundLabelRect label, const NamedColor& color) noexcept {
    constexpr int CoordinateLimit = 65536;
    const auto valid = [](LabelPoint point) {
        return point.x >= -CoordinateLimit && point.x <= CoordinateLimit
            && point.y >= -CoordinateLimit && point.y <= CoordinateLimit;
    };
    if (label.width <= 0 || label.width > CoordinateLimit
        || label.height <= 0 || label.height > CoordinateLimit || !valid(label.topLeft)) return;

    // Match the game's legacy label transform, which maps the center point
    // to screen coordinates and leaves the label's width and height alone.
    if (!IsHdGraphics()) {
        const LabelPoint center{label.topLeft.x + label.width / 2,
            label.topLeft.y + label.height / 2};
        const auto screen = std::bit_cast<LabelPoint>(LegacyLabelCenter(std::bit_cast<std::uint64_t>(center)));
        if (!valid(screen)) return;
        label.topLeft = {screen.x - label.width / 2, screen.y - label.height / 2};
    }

    const int left = label.topLeft.x, top = label.topLeft.y;
    const int right = left + label.width, bottom = top + label.height;
    constexpr int Thickness = 2;
    const int horizontal = std::min(Thickness, label.height / 2);
    const int vertical = std::min(Thickness, label.width / 2);
    if (!horizontal || !vertical) return;
    const auto* rgba = color.rgba.data();
    DrawLabelRect(left, top, right, top + horizontal, rgba, 1);
    DrawLabelRect(left, bottom - horizontal, right, bottom, rgba, 1);
    if (top + horizontal < bottom - horizontal) {
        DrawLabelRect(left, top + horizontal, left + vertical, bottom - horizontal, rgba, 1);
        DrawLabelRect(right - vertical, top + horizontal, right, bottom - horizontal, rgba, 1);
    }
}

void PaintBorderForLabel(std::uintptr_t callerRva, const void* rect, const void* text,
    const void* background) noexcept {
    const auto session = Session.load();
    if (!Active.load() || !session || (callerRva != Native::KeyboardLabelPaintReturn
        && callerRva != Native::ControllerLabelPaintReturn)) return;
    const auto* label = static_cast<const std::uint8_t*>(rect);
    if (!label || background != label + 0x14 || text != label + 0x24) return;
    GroundLabelRect record{};
    std::memcpy(&record, label, sizeof(record));
    if (record.id == D2RL::Lifecycle::InvalidUnitId) return;
    if (const auto* color = StyleForLabel(record.id, session).border) DrawBorder(record, *color);
}

#include "label_appearance.hpp"
void PaintStyledLabelAt(std::uintptr_t caller,const void* rect,const void* text,const void* background) noexcept {
    LabelStyle style;GroundLabelRect record{};const auto session=Session.load();
    const bool paired=Active.load() && session && rect && (caller==Native::KeyboardLabelPaintReturn || caller==Native::ControllerLabelPaintReturn)
        && text==static_cast<const std::uint8_t*>(rect)+0x24 && background==static_cast<const std::uint8_t*>(rect)+0x14;
    if(paired) {std::memcpy(&record,rect,sizeof(record));if(record.id!=D2RL::Lifecycle::InvalidUnitId) {style=StyleForLabel(record.id,session);RememberLabelExtent(record,text);}}
    std::size_t glyphs{};
    if(paired && LabelAppearanceVerified && style.animation==LabelAnimation::RainbowSweep) {
        std::array<char,GroundLabelCapacity> value{};
        if(ReadBytes(reinterpret_cast<std::uintptr_t>(text),value.data(),value.size()))
            if(const auto end=static_cast<const char*>(std::memchr(value.data(),0,value.size())))glyphs=LabelGlyphCount(std::string_view(value.data(),end-value.data()));
    }
    const auto now=GetTickCount64();ScopedTextAnimation animation(paired && LabelAppearanceVerified?style.animation:LabelAnimation::None,now,glyphs);
    ScopedLabelFlash flash(text,paired && LabelAppearanceVerified && style.animation==LabelAnimation::Flash && AnimationOpacity(style.animation,now)==0);
    std::array<float,4> fillColor{};const auto* fill=paired && LabelAppearanceVerified && style.background?style.background->rgba.data():background;
    if(paired && LabelAppearanceVerified && style.backgroundAnimation!=LabelAnimation::None && ReadBytes(reinterpret_cast<std::uintptr_t>(fill),fillColor.data(),sizeof(fillColor))) {
        if(style.backgroundAnimation==LabelAnimation::RainbowSweep && PaintRainbowBackground(record,fillColor,now))fillColor={0,0,0,0};
        else fillColor=AnimatedRgba(fillColor,style.backgroundAnimation,now);
        fill=fillColor.data();
    }
    reinterpret_cast<PaintLabelFn>(OriginalLabelPaint)(rect,text,fill);
    PaintBorderForLabel(caller,rect,text,background);
}
void __fastcall PaintGroundLabel(const void* rect, const void* text, const void* background) noexcept {
    SettingsReadGuard settingsGuard;
    const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
    PaintStyledLabelAt(caller-Context->exeBase,rect,text,background);
}

LabelStyle GroundLabelStyle(std::uintptr_t callerRva, const void* unit, const void* text,
    const void* layout) noexcept {
    const auto session = Session.load();
    if (!Active.load() || !session || !unit || !text || !layout) return {};
    if (callerRva == Native::KeyboardLabelListFormatReturn) {
        if (text != static_cast<const std::uint8_t*>(layout) + 0x24) return {};
    } else if (callerRva != Native::KeyboardLabelPlacementFormatReturn
        && callerRva != Native::ControllerLabelFormatReturn) return {};

    // These native callers supply a live client item. The game-thread callback
    // evaluates its server counterpart from the ID, so no unit pointer is retained.
    ClientUnit item{};
    std::memcpy(&item, unit, sizeof(item));
    if(!IsGroundItem(item))return {};
    auto style=StyleForLabel(item.id,session);
    if(style.pending) {
        const auto drop=ReadDropMatch(item,unit);
        // Only defer labels which an eligible text/hide rule could change.
        // Stat and player-level reads stay on the SDK game thread.
        style.pending=std::any_of(Settings.rules.begin(),Settings.rules.end(),[&](const auto& rule) {
            return RuleChangesLabel(rule) && RuleSelectsBase(rule,drop);
        });
    }
    return style;
}

std::size_t LeadingNameColors(std::string_view name) noexcept {
    std::size_t length{};
    for (;;) {
        const auto remaining = name.substr(length);
        std::size_t marker{};
        if (remaining.starts_with("\xEE\x81\xBE") || remaining.starts_with("\xC3\xBF" "c")) marker = 3;
        else if (remaining.starts_with("\xFF" "c")) marker = 2;
        if (!marker || remaining.size() <= marker) return length;
        length += marker + 1;
    }
}

void ApplyGroundLabel(char* text, std::int32_t capacity, const std::string& format,
    char nativeColor = UniqueGold) noexcept {
    if (!text || capacity <= 1 || static_cast<std::size_t>(capacity) > GroundLabelCapacity) return;
    const auto end = static_cast<const char*>(std::memchr(text, 0, capacity));
    if (!end) return;
    const std::string_view original(text, end - text);
    const auto colorLength = LeadingNameColors(original);
    const auto body = original.substr(colorLength);
    if (colorLength) nativeColor = original[colorLength - 1];
    char ink=nativeColor,textColor=DefaultTextColor;bool explicitColor=false;
    std::array<char, GroundLabelCapacity> changed{};
    std::size_t length{};
    const auto append = [&](std::string_view part) {
        if (part.size() >= static_cast<std::size_t>(capacity) - length) return false;
        std::memcpy(changed.data() + length, part.data(), part.size());
        length += part.size();
        return true;
    };
    const auto setInk=[&](char color) {
        if(ink==color)return true;
        const std::array marker{'\xEE','\x81','\xBE',color};
        if(!append(std::string_view(marker.data(),marker.size())))return false;ink=color;return true;
    };
    if (!append(original.substr(0, colorLength))) return;
    for (std::size_t i = 0; i < format.size();) {
        if (std::string_view(format).substr(i).starts_with(ItemPlaceholder)) {
            if(!setInk(explicitColor?textColor:nativeColor))return;
            if (!append(body)) return;
            i += ItemPlaceholder.size();
        } else if(const auto token=ReadItemTextToken(std::string_view(format).substr(i));token.length && token.code) {
            if(!setInk(explicitColor?textColor:DefaultTextColor))return;
            char referenced[224]{};
            if(!append(ItemReferenceName(token.code,referenced,sizeof(referenced))))return;
            i+=token.length;
        } else if (format[i] == RestoreLabelColor) {
            textColor=DefaultTextColor;explicitColor=false;if(!setInk(textColor))return;
            ++i;
        } else if(std::string_view(format).substr(i).starts_with("\xEE\x81\xBE") && i+3<format.size()) {
            textColor=format[i+3];explicitColor=true;if(!setInk(textColor))return;i+=4;
        } else {
            if(!setInk(explicitColor?textColor:DefaultTextColor))return;
            if (!append(std::string_view(format.data() + i, 1))) return;
            ++i;
        }
    }
    std::memcpy(text, changed.data(), length + 1);
}

std::uint64_t WriteGroundNameAt(std::uintptr_t caller, const void* unit, char* text,
    std::int32_t capacity, void* palette) noexcept {
    const auto result = reinterpret_cast<WriteGroundNameFn>(OriginalGroundName)(unit, text, capacity, palette);
    if (caller == Native::GroundNameReturn && unit == CurrentLabel.unit
        && text == CurrentLabel.text && CurrentLabel.style.label) {
        const auto index = *static_cast<const std::uint32_t*>(palette);
        const auto color = index < 0x27 ? static_cast<char>('0' + index) : UniqueGold;
        ApplyGroundLabel(text,capacity,*CurrentLabel.style.label,color);
    }
    return result;
}

std::uint64_t __fastcall WriteGroundName(const void* unit, char* text, std::int32_t capacity,
    void* palette) noexcept {
    const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - Context->exeBase;
    return WriteGroundNameAt(caller, unit, text, capacity, palette);
}

std::uint8_t FormatLabelAt(std::uintptr_t callerRva, const void* unit, void* text, void* layout,
    std::uint32_t flags, std::uint32_t width, std::uint8_t keyboard) noexcept {
    SettingsReadGuard settingsGuard;
    const auto style = GroundLabelStyle(callerRva, unit, text, layout);
    if (style.hidden || style.pending) {
        // The formatter clears the text buffer on entry. Its callers discard
        // the rejected candidate before assigning the final label slot.
        *static_cast<std::uint8_t*>(text) = 0;
        return 0;
    }
    const auto previous = CurrentLabel;
    CurrentLabel = {unit, static_cast<char*>(text), style};
    const auto result = reinterpret_cast<FormatLabelFn>(OriginalLabelFormat)(unit, text, layout, flags, width, keyboard);
    CurrentLabel = previous;
    return result;
}

std::uint8_t __fastcall FormatGroundLabel(const void* unit, void* text, void* layout,
    std::uint32_t flags, std::uint32_t width, std::uint8_t keyboard) noexcept {
    const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - Context->exeBase;
    return FormatLabelAt(caller, unit, text, layout, flags, width, keyboard);
}

void __cdecl CheckDeferredDrops(const D2RL::PluginContext*, void*) noexcept {
    SettingsReadGuard settingsGuard;
    std::array<DropMatch, PendingStatChecks.size()> drops{};
    std::size_t count{};
    std::uint64_t session{};
    {
        std::lock_guard lock(PendingMutex);
        count = PendingStatCount;
        std::copy_n(PendingStatChecks.begin(), count, drops.begin());
        session = Session.load();
        PendingStatCount = 0;
        StatCheckQueued = false;
    }
    if (!count || !Active.load() || !session || !FindServerUnit) return;
    const auto game = OfflineGame();
    if (!game) return;
    const auto playerLevel = ReadPlayerLevel(game);
    for (std::size_t i = 0; i < count && Active.load() && Session.load() == session; ++i) {
        auto drop = drops[i];
        ClientUnit server{};
        std::uint32_t quality{};
        const auto* unit = FindGroundServerItem(game, drop.id, server);
        if (!unit || server.classId != drop.classId) {
            unit = nullptr;
        } else if (drop.code == GoldCode) {
            if (PackCode(UnpackCode(GetItemCode(unit)).data()) != GoldCode) unit = nullptr;
        } else if (!Read(server.itemData, quality) || quality != static_cast<std::uint32_t>(drop.quality)) {
            unit = nullptr;
        }
        drop.recordIndex = unit ? ReadRecordIndex(server, drop.quality) : std::nullopt;
        const AlertRule *chatRule=nullptr,*soundRule=nullptr;
        for(const auto& rule:Settings.rules) {
            if((chatRule || rule.notify.empty()) && (soundRule || rule.sound.empty()))continue;
            if(!RuleSelects(rule,drop) || !RuleLevelMatches(rule,playerLevel) || !RuleStatsMatch(rule,unit))continue;
            if(!chatRule && !rule.notify.empty())chatRule=&rule;
            if(!soundRule && !rule.sound.empty())soundRule=&rule;
            if(chatRule && soundRule)break;
        }
        QueueNotice(session,drop,chatRule,soundRule);
    }
}

bool QueueStatCheck(std::uint64_t session, const DropMatch& item) noexcept {
    if (!FindServerUnit || !Threads->runOnGameThread) return false;
    std::lock_guard lock(PendingMutex);
    if (!Active.load() || Session.load() != session || PendingStatCount == PendingStatChecks.size()) return false;
    if (!StatCheckQueued) {
        if (Threads->runOnGameThread(Context, CheckDeferredDrops, nullptr) != D2RL::Threads::Result::Success)
            return false;
        StatCheckQueued = true;
    }
    PendingStatChecks[PendingStatCount++] = item;
    return true;
}

void __fastcall ObserveNewGroundItem(const void* packet) noexcept {
    const auto session = Session.load();
    WorldItemPacket header{};
    ClientUnit item{};
    std::uintptr_t address{};
    const bool observe = Active.load() && session
        && Read(reinterpret_cast<std::uintptr_t>(packet), header)
        && header.opcode == 0x9C && header.action == 0 && header.size > sizeof(header)
        && header.id != D2RL::Lifecycle::InvalidUnitId && OfflineGame()
        && FindClientItem(header.id, address, item) == LookupResult::Absent;

    reinterpret_cast<GroundHandler>(OriginalGroundHandler)(packet);

    SettingsReadGuard settingsGuard;
    if (!observe || Session.load() != session
        || FindClientItem(header.id, address, item) != LookupResult::Found
        || !IsFreshDrop(item))
        return;

    const auto* unit = reinterpret_cast<const void*>(address);
    auto drop = ReadDropMatch(item, unit);
    if (!drop.code) return;
    std::uint32_t flags{};
    const bool hiddenStats = drop.quality >= Quality::Magic
        && (!Read(item.itemData + ItemFlagsOffset, flags) || (flags & IdentifiedFlag) == 0);
    for (const auto& rule : Settings.rules) {
        if ((rule.notify.empty() && rule.sound.empty()) || !RuleSelectsBase(rule, drop)) continue;
        if (rule.HasRecordIndexes()) {
            drop.groundColor = GroundItemColor(unit);
            if (RecordIndexVerified && QueueStatCheck(session, drop)) return;
            continue;
        }
        const bool needsGameThread = rule.goldAmount || rule.playerLevel || RuleNeedsItemModifierLists(rule);
        const bool numbersAvailable = ReadItemStat && (!rule.playerLevel || PlayerBucketsVerified);
        if (numbersAvailable && (needsGameThread || (hiddenStats && RuleNeedsStats(rule)))) {
            drop.groundColor = GroundItemColor(unit);
            if (QueueStatCheck(session, drop)) return;
        }
    }
    const AlertRule *chatRule=nullptr,*soundRule=nullptr;
    for(const auto& rule:Settings.rules) {
        if((chatRule || rule.notify.empty()) && (soundRule || rule.sound.empty()))continue;
        if(rule.HasRecordIndexes() || rule.goldAmount || rule.playerLevel || RuleNeedsItemModifierLists(rule)
            || !RuleSelects(rule,drop) || !RuleStatsMatch(rule,hiddenStats?nullptr:unit))continue;
        if(!chatRule && !rule.notify.empty())chatRule=&rule;
        if(!soundRule && !rule.sound.empty())soundRule=&rule;
        if(chatRule && soundRule)break;
    }
    if(chatRule && !chatRule->itemColor && chatRule->notify.find(ItemPlaceholder)!=std::string::npos)drop.groundColor=GroundItemColor(unit);
    QueueNotice(session,drop,chatRule,soundRule);
}

void __cdecl CloseEditor(const D2RL::PluginContext*, void*) noexcept;
bool EditorAvailable() noexcept;

void __cdecl OnGameplay(const D2RL::PluginContext*, const D2RL::Lifecycle::GameplayEvent* event,
    void*) noexcept {
    if (!D2RL::Lifecycle::HasGameplayEventField(event, D2RL::Lifecycle::GameplayEventRequiredSize))
        return;
    if (event->kind != Kind::LocalPlayerReady && EditorAvailable() && Threads && Threads->runOnUiThread)
        (void)Threads->runOnUiThread(Context, CloseEditor, nullptr);
    if(event->kind!=Kind::LocalPlayerReady)DropSounds::Stop();
    if(event->kind!=Kind::LocalPlayerReady || Session.load()!=event->sessionGeneration)RevealHidden::Clear();
    std::lock_guard lock(PendingMutex);
    if (event->kind != Kind::GameLeft && Session.load() == event->sessionGeneration)
        return;
    PendingCount = 0;
    PendingStatCount = 0;
    StatCheckQueued = false;
    PendingLabelCount = 0;
    LabelCheckQueued = false;
    GroundLabels.clear();
    Announced.clear();
    const bool ready = event->kind == Kind::LocalPlayerReady;
    LocalPlayerId.store(ready ? event->playerId : D2RL::Lifecycle::InvalidUnitId);
    Session.store(ready ? event->sessionGeneration : 0);
}

std::ifstream OpenModData(std::wstring_view name) {
    const auto table = [name](const std::filesystem::path& package) -> std::ifstream {
        const auto path = package / L"data" / name;
        std::error_code error;
        const auto size = std::filesystem::file_size(path, error);
        if (error || size == 0 || size > 2 * 1024 * 1024) return {};
        return std::ifstream(path, std::ios::binary);
    };
    std::filesystem::path package;
    if (Context->activeMod && *Context->activeMod) {
        const std::string_view activeMod = Context->activeMod;
        package = std::filesystem::path(std::u8string(activeMod.begin(), activeMod.end())).filename();
        if (package.extension() != L".mpq") package += L".mpq";
    }
    const auto fromRoot = [&](std::filesystem::path root) -> std::ifstream {
        if (root.empty()) return {};
        if (!root.has_filename()) root = root.parent_path();
        if (_wcsicmp(root.filename().c_str(), L"d2rloader") == 0) root = root.parent_path();
        if (root.empty()) return {};
        if (!package.empty() && root.filename() != package) {
            auto file = table(root / package);
            if (file.is_open()) return file;
        }
        return table(root);
    };
    for (const auto* root : {Context->modDirectory, Context->modSupportDirectory}) {
        if (!root || !*root) continue;
        auto file = fromRoot(root);
        if (file.is_open()) return file;
    }
    if (Context->loadScope == D2RL::LoadScope::Mod) {
        if (Context->scopeRootDirectory && *Context->scopeRootDirectory) {
            auto file = fromRoot(Context->scopeRootDirectory);
            if (file.is_open()) return file;
        }
        if (Context->pluginConfigPath && *Context->pluginConfigPath) {
            const auto config = std::filesystem::path(Context->pluginConfigPath).parent_path();
            const auto support = config.parent_path();
            if (_wcsicmp(config.filename().c_str(), L"config") == 0
                && _wcsicmp(support.filename().c_str(), L"d2rloader") == 0)
                return fromRoot(support);
        }
    }
    return {};
}

std::ifstream OpenModTable(std::wstring_view name) {
    return OpenModData(std::wstring(L"global/excel/")+std::wstring(name));
}

StatIds LoadModStatIds() {
    auto file = OpenModTable(L"itemstatcost.txt");
    return ReadStatIds(file);
}

ItemTypeCatalog LoadModItemTypes() {
    auto types = OpenModTable(L"itemtypes.txt");
    auto weapons = OpenModTable(L"weapons.txt");
    auto armor = OpenModTable(L"armor.txt");
    auto misc = OpenModTable(L"misc.txt");
    return ReadItemTypeCatalog(types, weapons, armor, misc);
}

BaseTierCatalog LoadModBaseTiers() {
    auto weapons = OpenModTable(L"weapons.txt");
    auto armor = OpenModTable(L"armor.txt");
    auto misc = OpenModTable(L"misc.txt");
    return ReadBaseTierCatalog(weapons, armor, misc);
}

Config ParseFilter(std::string_view source, bool strict) {
    Config parsed;
    ConfigReader reader(source, &AvailableStats, &AvailableProperties, &AvailableTypes, &AvailableTiers);
    if (const auto* error = reader.Read(parsed))
        throw std::runtime_error("Line " + std::to_string(reader.Line()) + ": " + error);
    const auto skipped = reader.SkippedPropertyRules()+reader.SkippedItemTypeRules()+reader.SkippedBaseTierRules();
    if (skipped) {
        if (strict) throw std::runtime_error("Required loose item tables are unavailable. Filter was not applied; see FILTER_SETUP.md");
        D2RL::LogWarnF(Context, "Custom Loot Filter skipped %zu rules because their required loose item tables are unavailable.",skipped);
    }
    if (reader.UnresolvedItemTypeSelectors())
        D2RL::LogWarnF(Context, "Custom Loot Filter: %zu numeric item type selectors have no record and match nothing.",reader.UnresolvedItemTypeSelectors());
    return parsed;
}

bool LoadConfig() {
    if (!Context->pluginConfigPath || !*Context->pluginConfigPath) return false;
    FilterStore.settings=Context->pluginConfigPath;
    DropSounds::Root=FilterStore.settings.parent_path().parent_path()/L"custom-sounds"/L"custom-loot-filter";
    DropSounds::Warn=[](const char* text) noexcept {if(Context)Context->LogWarn(text);};
    const auto config=FilterStore.settings.parent_path();
    FilterStore.folder=config/L"Loot Filters";
    FilterStore.backups=config.parent_path()/L"plugins/basefiles-and-backups/backups/custom-loot-filter";
    // Only sync our own existing mirror, without changing I Hate TOMLs.
    if (Context->activeMod && *Context->activeMod) {
        const std::string mod=Context->activeMod;
        if (Editor::ValidFileName(mod)) {
            const auto candidate=config.parent_path().parent_path().parent_path().parent_path()
                /L"d2rloader/I Hate TOMLs"/Editor::Utf8Path(mod);
            if (std::filesystem::is_regular_file(candidate/FilterStore.settings.filename())) FilterStore.mirror=candidate;
        }
    }
    AvailableStats=LoadModStatIds();
    auto propertyFile=OpenModTable(L"properties.txt");
    AvailableProperties=AvailableStats.empty()?Properties{}:ReadProperties(propertyFile,AvailableStats);
    AvailableTypes=LoadModItemTypes();
    AvailableTiers=LoadModBaseTiers();
    ItemTextNames.clear();
    for(const auto filename:{L"weapons.txt",L"armor.txt",L"misc.txt"}) {
        auto file=OpenModTable(filename);std::vector<ItemPicker::Item> items;
        ItemPicker::ReadTable(file,items,ItemPicker::Group::Other);
        for(const auto& item:items)if(const auto code=PackCode(item.code))ItemTextNames.try_emplace(code,ItemTextName{item.nameKey,item.name});
    }
    ActiveSource=FilterStore.Initialize(DefaultFilter,[](std::string_view text){ (void)ParseFilter(text,false); });
    Settings=ParseFilter(ActiveSource,false);
    try {const auto key=FilterStore.RevealModifier();RevealHidden::SetModifier(key=="shift"?VK_SHIFT:key=="ctrl"?VK_CONTROL:0);}
    catch(const std::exception& error) {
        RevealHidden::SetModifier(0);
        D2RL::LogWarnF(Context,"Custom Loot Filter disabled the extra reveal key because reveal_modifier is invalid: %s. Open Reveal Key in the editor to correct it.",error.what());
    }
    try {DropSounds::SetVolume(FilterStore.SoundVolume());}
    catch(const std::exception& error) {
        DropSounds::SetVolume(0);
        D2RL::LogWarnF(Context,"Custom Loot Filter muted sounds because sound_volume is invalid: %s. Open Sound Volume in the editor to correct it.",error.what());
    }
    return true;
}

void ApplyFilter(Config replacement) {
    std::unique_lock settingsLock(SettingsMutex);
    DropSounds::Stop();DropSounds::Refresh();
    std::lock_guard pendingLock(PendingMutex);
    PendingCount=PendingStatCount=PendingLabelCount=0;
    // Already queued callbacks may run, but will only see the new arrays.
    GroundLabels.clear();
    Settings=std::move(replacement);
    HasModelHideRules.store(std::any_of(Settings.rules.begin(),Settings.rules.end(),[](const auto& rule){return rule.hide.value_or(false);}));
    // Keep Announced: switching filters must not reannounce old drops.
}

bool CoreMatches(const Native::Witness& check) noexcept {
    std::array<std::uint8_t, sizeof(Native::CorePushChatEntryBytes)> actual{};
    return check.bytes.size() <= actual.size()
        && ReadBytes(CoreBase + check.rva, actual.data(), check.bytes.size())
        && std::equal(check.bytes.begin(), check.bytes.end(), actual.begin());
}

bool GameMatches(const Native::Witness& check) noexcept {
    return Context->CheckExpectedBytes(check.rva, check.bytes.data(), static_cast<std::uint32_t>(check.bytes.size()));
}

bool CheckNativeContract() noexcept {
    for (const auto& check : Native::GameChecks) {
        if (!GameMatches(check)) {
            D2RL::LogErrorF(Context, "Custom Loot Filter cannot verify %s at game RVA 0x%llX.",
                check.description, static_cast<unsigned long long>(check.rva));
            return false;
        }
    }

    const auto core = GetModuleHandleW(L"D2RCore.dll");
    CoreBase = reinterpret_cast<std::uintptr_t>(core);
    if (!core) {
        Context->LogError("Custom Loot Filter requires D2RCore's local chat function.");
        return false;
    }
    for (const auto& check : Native::CoreChecks) {
        if (!CoreMatches(check)) {
            D2RL::LogErrorF(Context, "Custom Loot Filter cannot verify %s at D2RCore RVA 0x%llX.",
                check.description, static_cast<unsigned long long>(check.rva));
            return false;
        }
    }
    PushChatEntry = reinterpret_cast<PushChatEntryFn>(GetProcAddress(core, "PushChatEntry"));
    if (reinterpret_cast<std::uintptr_t>(PushChatEntry) != CoreBase + Native::CorePushChatEntry.rva
        || !ChatTargetsMatch()) {
        Context->LogError("Custom Loot Filter cannot verify D2RCore's local chat targets.");
        return false;
    }
    GetChatState = reinterpret_cast<GetChatStateFn>(Context->exeBase + Native::GetChatState.rva);
    GetItemCode = reinterpret_cast<GetCodeFn>(Context->exeBase + Native::GetItemCode.rva);
    EtherealFlagsVerified = false;
    RunewordFlagsVerified = false;
    {
        EtherealFlagsVerified = GameMatches(Native::GroundEtherealCheck);
        if (!EtherealFlagsVerified) Context->LogWarn("Custom Loot Filter could not verify the ethereal item flag. Ethereal rules are disabled.");
    }
    {
        RunewordFlagsVerified = GameMatches(Native::ItemRunewordCheck);
        if (!RunewordFlagsVerified) Context->LogWarn("Custom Loot Filter could not verify the runeword item flag. Runeword rules are disabled.");
    }
    GetGroundPalette = nullptr;
    if (GameMatches(Native::GroundItemPalette) && GameMatches(Native::GroundItemPaletteCall)
        && GameMatches(Native::InlineColorDecoder)) {
        GetGroundPalette = reinterpret_cast<GetGroundPaletteFn>(Context->exeBase + Native::GroundItemPalette.rva);
    } else {
        Context->LogWarn("Custom Loot Filter could not verify the ground item palette. Default item names use gold.");
    }

    ReadItemStat = nullptr;
    FindServerUnit = nullptr;
    GetItemLevel = nullptr;
    PlayerBucketsVerified = false;
    ItemModifierListsVerified = false;
    const bool needsPlayerLevel = true;
    const bool needsStats = true;
    RecordIndexVerified = GameMatches(Native::ItemRecordIndex) && GameMatches(Native::SetRecordIndexUse);
    if(!RecordIndexVerified) Context->LogWarn("Custom Loot Filter could not verify item record indices. Index conditions are disabled.");
    if (needsStats) {
        const auto stat = reinterpret_cast<ReadStatFn>(GetProcAddress(core, "ReadWideUnitStat"));
        if (reinterpret_cast<std::uintptr_t>(stat) == CoreBase + Native::CoreReadWideStat.rva
            && CoreMatches(Native::CoreReadWideStat) && CoreMatches(Native::CoreWideStatLayout)) {
            ReadItemStat = stat;
        } else {
            Context->LogWarn("Custom Loot Filter could not verify stat reads. Stat-based conditions are disabled.");
        }
    }
    {
        if (Threads->runOnGameThread && GameMatches(Native::FindServerUnit) && GameMatches(Native::ServerItemBuckets))
            FindServerUnit = reinterpret_cast<FindServerUnitFn>(Context->exeBase + Native::FindServerUnit.rva);
        else if (ReadItemStat) Context->LogWarn("Custom Loot Filter could not verify stat reads for unidentified drops.");
    }
    if (needsPlayerLevel) {
        PlayerBucketsVerified = ReadItemStat && FindServerUnit && GameMatches(Native::SelectServerPlayerBuckets)
            && GameMatches(Native::ServerPlayerBuckets);
        if (!PlayerBucketsVerified)
            Context->LogWarn("Custom Loot Filter could not verify the local player's level. Player-level rules are disabled.");
    }
    {
        ItemModifierListsVerified = ReadItemStat && FindServerUnit && GameMatches(Native::ItemModifierLists)
            && CoreMatches(Native::CoreWideListEntries);
        if (!ItemModifierListsVerified)
            Context->LogWarn("Custom Loot Filter could not verify item modifier lists. Enhanced Damage and Defense checks may be unavailable.");
    }
    {
        const auto level = reinterpret_cast<D2RL::Reimplementations::GetLevelIdFromUnitFn>(
            GetProcAddress(core, D2RL::Reimplementations::GetLevelIdFromUnitInfo.name));
        if (reinterpret_cast<std::uintptr_t>(level) == CoreBase + Native::CoreItemLevel.rva
            && CoreMatches(Native::CoreItemLevel)) {
            GetItemLevel = level;
        } else {
            Context->LogWarn("Custom Loot Filter could not verify item areas. Town exclusion rules are disabled.");
        }
    }
    return true;
}

void InstallBorderHook() noexcept {
    if (!FindServerUnit) {
        Context->LogWarn("Custom Loot Filter ground-label borders are disabled because the server item lookup is unavailable.");
        return;
    }
    for (const auto& check : Native::BorderChecks) {
        if (!GameMatches(check)) {
            D2RL::LogWarnF(Context, "Custom Loot Filter ground-label borders are disabled because %s could not be verified.",
                check.description);
            return;
        }
    }
    DrawLabelRect = reinterpret_cast<DrawLabelRectFn>(Context->exeBase + Native::DrawFilledLabelRect.rva);
    IsHdGraphics = reinterpret_cast<IsHdFn>(Context->exeBase + Native::IsHdGraphics.rva);
    LegacyLabelCenter = reinterpret_cast<LegacyLabelCenterFn>(Context->exeBase + Native::LegacyLabelCenter.rva);
    LabelAppearanceVerified=std::all_of(std::begin(Native::AppearanceChecks),std::end(Native::AppearanceChecks),[](const auto& w){return GameMatches(w);});
    if(!LabelAppearanceVerified)Context->LogWarn("Custom Loot Filter label appearance is disabled because its render arguments could not be verified.");
    if(GameMatches(Native::LabelUiScale))LabelUiScale=reinterpret_cast<decltype(LabelUiScale)>(Context->exeBase+Native::LabelUiScale.rva);
    if(std::all_of(std::begin(Native::SmoothLabelChecks),std::end(Native::SmoothLabelChecks),[](const auto& w){return GameMatches(w);})) {
        const auto& glyph=Native::PaintLabelGlyph;
        SmoothTextVerified=Context->InstallInlineHook(glyph.rva,glyph.bytes.data(),static_cast<std::uint32_t>(glyph.bytes.size()),reinterpret_cast<void*>(PaintLabelGlyph),&OriginalLabelGlyph) && OriginalLabelGlyph;
    }
    if(!SmoothTextVerified)Context->LogWarn("Custom Loot Filter smooth text animations are unavailable: the HD glyph painter could not be verified.");
    if(SmoothTextVerified && std::all_of(std::begin(PreviewNative::Checks),std::end(PreviewNative::Checks),[](const auto& w){return Context->CheckExpectedBytes(w.rva,w.bytes.data(),static_cast<std::uint32_t>(w.bytes.size()));})) {
        const auto& fill=PreviewNative::RectangleEntry;
        PreviewPaintVerified=Context->InstallInlineHook(fill.rva,fill.bytes.data(),static_cast<std::uint32_t>(fill.bytes.size()),reinterpret_cast<void*>(PaintPreviewRectangle),&OriginalPreviewRectangle) && OriginalPreviewRectangle;
    }
    if(!PreviewPaintVerified)Context->LogWarn("Custom Loot Filter animated previews use a static fallback because their native draw contract could not be verified.");
    const auto& target = Native::PaintGroundLabel;
    if (!Context->InstallInlineHook(target.rva, target.bytes.data(),
            static_cast<std::uint32_t>(target.bytes.size()),
            reinterpret_cast<void*>(PaintGroundLabel), &OriginalLabelPaint) || !OriginalLabelPaint)
        Context->LogWarn("Custom Loot Filter could not install the ground-label border hook.");
}

void InstallLabelFilterHook() noexcept {
    if (!FindServerUnit) {
        Context->LogWarn("Custom Loot Filter label rules require the local server item lookup.");
        return;
    }
    for (const auto& check : Native::LabelFilterChecks) {
        if (!GameMatches(check)) {
            D2RL::LogWarnF(Context, "Custom Loot Filter label rules could not verify %s.",
                check.description);
            return;
        }
    }
    const auto& target = Native::FormatGroundLabel;
    if (!Context->InstallInlineHook(target.rva, target.bytes.data(),
            static_cast<std::uint32_t>(target.bytes.size()),
            reinterpret_cast<void*>(FormatGroundLabel), &OriginalLabelFormat) || !OriginalLabelFormat)
        Context->LogWarn("Custom Loot Filter could not install the ground-label formatter hook.");
}

void InstallLabelTextHook() noexcept {
    if (!OriginalLabelFormat) return;
    for (const auto& check : Native::LabelTextChecks) {
        if (!GameMatches(check)) {
            D2RL::LogWarnF(Context, "Custom Loot Filter custom label text could not verify %s.", check.description);
            return;
        }
    }
    const auto& target = Native::WriteGroundName;
    if (!Context->InstallInlineHook(target.rva, target.bytes.data(),
            static_cast<std::uint32_t>(target.bytes.size()),
            reinterpret_cast<void*>(WriteGroundName), &OriginalGroundName) || !OriginalGroundName)
        Context->LogWarn("Custom Loot Filter could not install the ground-label name hook.");
}

void InstallGroundModelHide() noexcept {
    if(!OriginalLabelFormat || !FindServerUnit || !Threads->runOnGameThread)return;
    for(const auto& check:GroundModelNative::Checks) {
        if(!GameMatches(check)) {
            D2RL::LogWarnF(Context,"Custom Loot Filter ground models remain visible because %s could not be verified.",check.description);
            return;
        }
    }
    const auto& flags=GroundModelNative::FlagsGetter;
    const auto& noDraw=GroundModelNative::NoDrawGetter;
    const bool flagsInstalled=Context->InstallInlineHook(flags.rva,flags.bytes.data(),
        static_cast<std::uint32_t>(flags.bytes.size()),reinterpret_cast<void*>(QueryRenderFlags));
    const bool noDrawInstalled=flagsInstalled && Context->InstallInlineHook(noDraw.rva,noDraw.bytes.data(),
        static_cast<std::uint32_t>(noDraw.bytes.size()),reinterpret_cast<void*>(QueryNoDraw));
    GroundModelHideVerified.store(flagsInstalled && noDrawInstalled);
    if(!GroundModelHideVerified.load())Context->LogWarn("Custom Loot Filter could not install ground-model visibility queries; ground models remain visible.");
}

void InstallGroundGleamHide() noexcept {
    if(!GroundModelHideVerified.load())return;
    for(const auto& check:GroundGleamNative::Checks) {
        if(!GameMatches(check)) {
            D2RL::LogWarnF(Context,"Custom Loot Filter item shine remains visible because %s could not be verified.",check.description);
            return;
        }
    }
    GroundGleam::GetComponent=reinterpret_cast<GroundGleam::Component>(Context->exeBase+GroundGleamNative::ComponentRva);
    GroundGleam::SetEnabled=reinterpret_cast<GroundGleam::SetRendering>(Context->exeBase+GroundGleamNative::SetRenderingRva);
    const auto& target=GroundGleamNative::RenderUpdate;
    GroundGleam::Verified=Context->InstallInlineHook(target.rva,target.bytes.data(),
        static_cast<std::uint32_t>(target.bytes.size()),reinterpret_cast<void*>(GroundGleam::RenderUnit),
        reinterpret_cast<void**>(&GroundGleam::Original)) && GroundGleam::Original;
    if(!GroundGleam::Verified.load())Context->LogWarn("Custom Loot Filter could not install item-shine visibility; item shine remains visible.");
}

void ShutdownEditor() noexcept;
bool RegisterEditor();
void __cdecl CloseEditor(const D2RL::PluginContext*, void*) noexcept;

void Disarm() noexcept {
    Active.store(false);
    GroundGleam::Restore();
    RevealHidden::Clear();
    SettingsMenu.Stop();
    ShutdownEditor();
    DropSounds::Shutdown();
    for (auto& listener : Listeners) {
        if (listener) (void)Lifecycle->unregisterGameplayEventListener(Context, listener);
        listener = 0;
    }
    std::unique_lock settingsLock(SettingsMutex);
    std::lock_guard lock(PendingMutex);
    Session.store(0);
    LocalPlayerId.store(D2RL::Lifecycle::InvalidUnitId);
    PendingCount = 0;
    PendingStatCount = 0;
    StatCheckQueued = false;
    PendingLabelCount = 0;
    LabelCheckQueued = false;
    GroundLabels.clear();
    Announced.clear();
    FlushQueued = false;
    QueueWarningLogged = false;
}

#include "filter_panel.hpp"

} // namespace

D2RL_PLUGIN_EXPORT const D2RL::PluginInfo* __cdecl D2RLoaderGetPluginInfo() noexcept {
    return &Info;
}

D2RL_PLUGIN_EXPORT bool __cdecl D2RLoaderLoadPlugin(const D2RL::PluginContext* context) noexcept {
    if (!D2RL::HasContext(context) || !context->GetApi()
        || context->abiVersion != D2RL_PLUGIN_ABI_VERSION) return false;
    Context = context;
    try {
        if (!LoadConfig()) return false;
        HasModelHideRules.store(std::any_of(Settings.rules.begin(),Settings.rules.end(),[](const auto& rule){return rule.hide.value_or(false);}));

        if (context->QueryService(&Lifecycle) != D2RL::ServiceQueryResult::Success
            || !D2RL::HasLifecycleServiceField(Lifecycle,
                offsetof(D2RL::LifecycleService, registerMonsterDeathListener))
            || !Lifecycle->registerGameplayEventListener || !Lifecycle->unregisterGameplayEventListener
            || context->QueryService(&Threads) != D2RL::ServiceQueryResult::Success
            || !D2RL::HasThreadServiceField(Threads, D2RL::ThreadServiceRequiredSize)
            || !Threads->runOnUiThread) {
            context->LogError("Custom Loot Filter requires the gameplay lifecycle and UI thread services.");
            return false;
        }
        if (context->QueryService(&Localization) != D2RL::ServiceQueryResult::Success
            || !D2RL::HasLocalizationServiceField(Localization, D2RL::LocalizationServiceRequiredSize)
            || !Localization->getStringByKey) {
            Localization = nullptr;
        }
        if (!CheckNativeContract()) return false;

        for (std::size_t i = 0; i < GameplayEvents.size(); ++i) {
            const D2RL::Lifecycle::GameplayEventListener listener{
                .structSize = D2RL::Lifecycle::GameplayEventListenerSize,
                .kind = GameplayEvents[i],
                .callback = OnGameplay,
            };
            if (Lifecycle->registerGameplayEventListener(context, &listener, &Listeners[i])
                != D2RL::Lifecycle::Result::Success) {
                context->LogError("Custom Loot Filter could not register a gameplay listener.");
                Disarm();
                return false;
            }
        }

        const auto& target = Native::NewGroundItem;
        if (!context->InstallInlineHook(target.rva, target.bytes.data(),
                static_cast<std::uint32_t>(target.bytes.size()),
                reinterpret_cast<void*>(ObserveNewGroundItem), &OriginalGroundHandler)
            || !OriginalGroundHandler) {
            context->LogError("Custom Loot Filter could not hook the new ground item handler.");
            Disarm();
            return false;
        }
        InstallBorderHook();
        InstallLabelFilterHook();
        InstallLabelTextHook();
        InstallGroundModelHide();
        InstallGroundGleamHide();
        if (!RegisterEditor()) { Disarm(); return false; }
        Active.store(true);
        (void)SettingsMenu.Start(context,OpenEditorFromIht);
        return true;
    } catch (const std::exception& error) {
        D2RL::LogErrorF(context,"Custom Loot Filter initialization failed: %s.",error.what());
        Disarm();
        return false;
    } catch (...) {
        context->LogError("Custom Loot Filter failed to initialize.");
        Disarm();
        return false;
    }
}

D2RL_PLUGIN_EXPORT void __cdecl D2RLoaderUnloadPlugin() noexcept {
    Disarm();
}
