#pragma once

// Borrowed scene objects are inspected only during the native unit render update.
// Only the common item-gleam overlay (70) is affected; no game/unit flags change.
namespace GroundGleam {
using Update = void(__fastcall*)(void*,std::uint32_t,void*,void*);
using Component = void*(__fastcall*)(void*,std::uint32_t);
using SetRendering = void(__fastcall*)(void*,bool);
inline Update Original{};
inline Component GetComponent{};
inline SetRendering SetEnabled{};
inline std::atomic_bool Verified{};
struct Saved {
    std::uintptr_t registry{},particle{};
    std::uint64_t session{};
    std::uint32_t entity{},owner{},overlay{};
    bool enabled{};
};
inline std::array<Saved,8192> Changed{};
inline std::mutex Mutex;
inline std::uint64_t SavedSession{};
inline std::atomic_uint ChangedCount{};
inline bool TableDirty{}; // Protected by Mutex; tracks entries/tombstones since the last clear.

// Generation-bearing entity IDs are checked before the native component lookup.
// A stale particle pointer is never dereferenced or used for restoration.
void* Particle(std::uintptr_t registry,std::uint32_t entity) noexcept {
    std::uintptr_t begin{},end{};std::uint32_t current{};
    if(!GetComponent || !Read(registry+0x30,begin) || !Read(registry+0x38,end)
        || !begin || end<begin || (end-begin)%4 || end-begin>4*1024*1024)return nullptr;
    const auto index=entity&0xFFFFF;
    if(index>=(end-begin)/4 || !Read(begin+index*4,current) || current!=entity)return nullptr;
    const auto component=GetComponent(reinterpret_cast<void*>(registry),entity);
    std::uintptr_t particle{};
    return component && Read(reinterpret_cast<std::uintptr_t>(component),particle)
        ?reinterpret_cast<void*>(particle):nullptr;
}

std::uintptr_t Overlay(std::uintptr_t manager,std::uint32_t id) noexcept {
    std::uintptr_t count{},buckets{},node{};
    if(!Read(manager+0x1758,count) || !count || count>(1u<<20) || (count&(count-1))
        || !Read(manager+0x1760,buckets) || !buckets)return 0;
    std::uint64_t hash=id;hash^=hash>>33;hash*=0xff51afd7ed558ccdULL;
    hash^=hash>>33;hash*=0xc4ceb9fe1a85ec53ULL;hash^=hash>>33;
    if(!Read(buckets+(hash&(count-1))*8,node))return 0;
    for(unsigned depth=0;node && depth<64;++depth) {
        std::uint32_t key{};
        if(!Read(node+8,key))return 0;
        if(key==id) {std::uintptr_t instance{};return Read(node+0x10,instance)?instance:0;}
        if(!Read(node,node))return 0;
    }
    return 0;
}

void ApplyParticle(std::uintptr_t registry,std::uint32_t entity,void* particle,
        std::uint32_t owner,std::uint32_t overlay,bool hide,std::uint64_t session) noexcept {
    const auto address=reinterpret_cast<std::uintptr_t>(particle);
    const auto start=((address>>4)^entity)%Changed.size();
    Saved* empty{};Saved* saved{};
    // Zero is unused, one is a tombstone; keep render work bounded under pressure.
    for(std::size_t n=0;n<64;++n) {
        auto& entry=Changed[(start+n)%Changed.size()];
        if(entry.particle<=1) {if(!empty)empty=&entry;if(!entry.particle)break;continue;}
        if(entry.registry==registry && entry.entity==entity && entry.particle==address
            && entry.owner==owner && entry.overlay==overlay) {saved=&entry;break;}
        if(reinterpret_cast<std::uintptr_t>(Particle(entry.registry,entry.entity))!=entry.particle) {
            entry={};entry.particle=1;--ChangedCount;if(!empty)empty=&entry;
        }
    }
    std::uint8_t enabled{};
    if(!Read(address+0x1C,enabled) || enabled>1)return;
    if(hide) {
        if(!saved) {
            if(!empty || !enabled)return;
            *empty={registry,address,session,entity,owner,overlay,enabled!=0};saved=empty;++ChangedCount;TableDirty=true;
        }
        if(enabled)SetEnabled(particle,false);
    } else if(saved) {
        if(!enabled && saved->enabled)SetEnabled(particle,true);
        *saved={};saved->particle=1;--ChangedCount;
    }
}

void Apply(void* context,void* unit) noexcept {
    if(!Verified.load() || !context || !unit || !Session.load() || !RenderOfflineGame())return;
    ClientUnit item{};
    if(!ReadRenderItem(unit,item) || item.type!=ItemUnitType || !item.itemData)return;
    const auto session=Session.load();
    const bool hide=HideGroundModel(unit);
    if(!hide && !ChangedCount.load())return;
    std::uintptr_t holder{},registry{},manager{},graphics{},node{};
    const auto state=reinterpret_cast<std::uintptr_t>(context);
    if(!Read(state,holder) || !holder || !Read(holder,registry) || !registry
        || !Read(state+8,manager) || !manager
        || !Read(reinterpret_cast<std::uintptr_t>(unit)+0x78,graphics) || !graphics
        || !Read(graphics+0x440,node))return;
    std::lock_guard lock(Mutex);
    // Reclaim tombstones once after the last tracked particle disappears. An
    // already empty table needs no 320 KiB clear for every hidden item/frame.
    if(SavedSession!=session || (!ChangedCount.load() && TableDirty)) {
        Changed={};ChangedCount=0;SavedSession=session;TableDirty=false;
    }
    for(unsigned depth=0;node && depth<64;++depth) {
        std::uint32_t code{},id{};std::uintptr_t next{};
        if(!Read(node+4,code) || !Read(node+0xA8,id)
            || !Read(node+0xB0,next))break;
        if(code==70) {
            const auto instance=Overlay(manager,id);
            std::uintptr_t entities{},count{};
            if(instance && Read(instance+0x10,entities) && Read(instance+0x18,count)
                && entities && count<=256) {
                for(std::size_t n=0;n<count;++n) {
                    std::uint32_t entity{};
                    if(!Read(entities+n*4,entity))break;
                    if(auto* particle=Particle(registry,entity))
                        ApplyParticle(registry,entity,particle,item.id,id,hide,session);
                }
            }
        }
        if(next==node)break;
        node=next;
    }
}

void __fastcall RenderUnit(void* context,std::uint32_t entity,void* translation,void* binding) noexcept {
    Original(context,entity,translation,binding);
    std::uintptr_t unit{};
    if(binding && Read(reinterpret_cast<std::uintptr_t>(binding)+8,unit))Apply(context,reinterpret_cast<void*>(unit));
}

void Restore() noexcept {
    std::lock_guard lock(Mutex);
    const auto session=Session.load();
    for(auto& saved:Changed) {
        if(Verified.load() && saved.particle>1 && saved.session==session && session && RenderOfflineGame()) {
            auto* particle=Particle(saved.registry,saved.entity);
            if(reinterpret_cast<std::uintptr_t>(particle)==saved.particle) {
                std::uint8_t enabled{};
                if(Read(saved.particle+0x1C,enabled) && !enabled && saved.enabled)SetEnabled(particle,true);
            }
        }
        saved={};
    }
    SavedSession=0;
    ChangedCount=0;
    TableDirty=false;
}
}
