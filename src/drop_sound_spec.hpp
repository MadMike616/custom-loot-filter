#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace CustomLootFilter::DropSounds {
struct Builtin { std::string_view id, key; unsigned resource; };
inline constexpr std::array<Builtin,10> Builtins{{
    {"soft-click","CLFSoundClick",6101},{"chime","CLFSoundChime",6102},
    {"bell","CLFSoundBell",6103},{"double-chime","CLFSoundDouble",6104},
    {"crystal","CLFSoundCrystal",6105},{"fanfare","CLFSoundFanfare",6106},
    {"alert-burst","CLFSoundAlertBurst",6107},{"arcade-jackpot","CLFSoundJackpot",6108},
    {"heavy-gong","CLFSoundHeavyGong",6109},{"rising-siren","CLFSoundSiren",6110}}};
inline bool ValidSpec(std::string_view spec) noexcept {
    for(const auto& item:Builtins)if(item.id==spec)return true;
    if(!spec.starts_with("file:"))return false;
    const auto name=spec.substr(5);
    if(name.size()<5 || name.size()>200 || name.front()=='.' || name.back()==' ' || name.back()=='.')return false;
    for(const unsigned char c:name)if(c<32 || std::string_view("/\\:<>\"|?*").find(static_cast<char>(c))!=std::string_view::npos)return false;
    auto ext=name.substr(name.size()-4);
    return ext[0]=='.' && (ext[1]=='w'||ext[1]=='W') && (ext[2]=='a'||ext[2]=='A') && (ext[3]=='v'||ext[3]=='V');
}
}
