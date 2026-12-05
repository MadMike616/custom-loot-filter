#pragma once

struct EditorSprite {
    unsigned id;
    const char* path;
    std::uint32_t width,height,frames;
};
inline constexpr EditorSprite EditorSprites[]{
    {4167,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-summary-scroll-track.sprite",56,316,1},
    {4168,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-summary-scroll-track.lowend.sprite",28,158,1},
    {4159,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-link-move.sprite",60,54,4},
    {4160,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-link-move.lowend.sprite",30,27,4},
    {4161,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-link-move-muted.sprite",60,54,4},
    {4162,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-link-move-muted.lowend.sprite",30,27,4},
    {4163,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-up-muted.sprite",26,24,4},
    {4164,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-up-muted.lowend.sprite",13,12,4},
    {4165,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-down-muted.sprite",26,24,4},
    {4166,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-down-muted.lowend.sprite",13,12,4},

    {4153,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-heading-fold.sprite",1154,54,4},
    {4154,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-heading-fold.lowend.sprite",577,27,4},
    {4155,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-fold-button.sprite",40,40,4},
    {4156,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-fold-button.lowend.sprite",20,20,4},
    {4157,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-panel-validation.sprite",1560,1040,1},
    {4158,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-panel-validation.lowend.sprite",780,520,1},

    {4137,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-link.sprite",96,54,4},
    {4138,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-link.lowend.sprite",48,27,4},
    {4139,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-row.sprite",1188,54,4},
    {4140,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-row.lowend.sprite",594,27,4},
    {4141,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-row-muted.sprite",1300,54,4},
    {4142,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-row-muted.lowend.sprite",650,27,4},
    {4143,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-boolean-key-muted.sprite",490,54,4},
    {4144,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-boolean-key-muted.lowend.sprite",245,27,4},
    {4145,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-link-muted.sprite",96,54,4},
    {4146,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-link-muted.lowend.sprite",48,27,4},
    {4147,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-row-muted.sprite",1188,54,4},
    {4148,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-bonus-row-muted.lowend.sprite",594,27,4},
    {4149,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-checkbox-on-muted.sprite",40,40,4},
    {4150,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-checkbox-on-muted.lowend.sprite",20,20,4},
    {4151,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-checkbox-off-muted.sprite",40,40,4},
    {4152,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-checkbox-off-muted.lowend.sprite",20,20,4},

    {4135,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-parameter-match.sprite",880,60,4},
    {4136,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-parameter-match.lowend.sprite",440,30,4},
    {4129,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-heading.sprite",1204,54,4},
    {4130,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-heading.lowend.sprite",602,27,4},
    {4131,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-up.sprite",26,24,4},
    {4132,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-up.lowend.sprite",13,12,4},
    {4133,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-down.sprite",26,24,4},
    {4134,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-down.lowend.sprite",13,12,4},
    {4127,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-header-button.sprite",336,60,4},
    {4128,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-header-button.lowend.sprite",168,30,4},
    {4125,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-help-panel.sprite",720,820,1},
    {4126,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-help-panel.lowend.sprite",360,410,1},
    {4123,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-panel-search.sprite",2040,1640,1},
    {4124,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-panel-search.lowend.sprite",1020,820,1},
    {4121,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-preview-panel.sprite",390,510,1},
    {4122,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-preview-panel.lowend.sprite",195,255,1},
    {4101,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-panel.sprite",1560,820,1},
    {4102,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-panel.lowend.sprite",780,410,1},
    {4103,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-list-button.sprite",448,60,4},
    {4104,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-list-button.lowend.sprite",224,30,4},
    {4105,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-action-button.sprite",416,64,4},
    {4106,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-action-button.lowend.sprite",208,32,4},
    {4107,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-row.sprite",1300,54,4},
    {4108,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-rule-row.lowend.sprite",650,27,4},
    {4109,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-panel-tall.sprite",1560,1640,1},
    {4110,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-panel-tall.lowend.sprite",780,820,1},
    {4111,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-boolean-key.sprite",490,54,4},
    {4112,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-boolean-key.lowend.sprite",245,27,4},
    {4113,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-checkbox-off.sprite",40,40,4},
    {4114,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-checkbox-off.lowend.sprite",20,20,4},
    {4115,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-checkbox-on.sprite",40,40,4},
    {4116,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-checkbox-on.lowend.sprite",20,20,4},
    {4117,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-scroll-track.sprite",56,1256,1},
    {4118,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-scroll-track.lowend.sprite",28,628,1},
    {4119,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-search-scroll-track.sprite",56,1128,1},
    {4120,"data/hd/global/ui/d2rloader/custom-loot-filter/editor-search-scroll-track.lowend.sprite",28,564,1},
};
inline bool RegisterEditorSprites(const D2RL::ResourceService* resources) {
    HMODULE module{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&Info),&module))return false;
    for(const auto& sprite:EditorSprites) {
        const auto handle=FindResourceW(module,MAKEINTRESOURCEW(sprite.id),MAKEINTRESOURCEW(10));
        const auto size=handle?SizeofResource(module,handle):0;
        const auto loaded=handle?LoadResource(module,handle):nullptr;
        const auto* bytes=loaded?static_cast<const std::uint8_t*>(LockResource(loaded)):nullptr;
        const auto read32=[&](unsigned at){std::uint32_t value{};if(bytes && size>=at+4)std::memcpy(&value,bytes+at,4);return value;};
        const std::uint64_t expected=40+std::uint64_t(sprite.width)*sprite.frames*sprite.height*4;
        const auto packed=31U|(sprite.width<<16);
        if(!bytes || size!=expected || std::memcmp(bytes,"SpA1",4) || read32(4)!=packed
            || read32(8)!=sprite.width*sprite.frames || read32(12)!=sprite.height || read32(20)!=sprite.frames) {
            D2RL::LogErrorF(Context,"Custom Loot Filter editor artwork is missing or invalid: %s.",sprite.path);return false;
        }
        const D2RL::Resources::ResourceRegistration registration{.structSize=D2RL::Resources::ResourceRegistrationSize,
            .path=sprite.path,.bytes=bytes,.byteCount=size};
        D2RL::Resources::RegistrationHandle result{};
        if(resources->registerResource(Context,&registration,&result)!=D2RL::Resources::Result::Success) {
            D2RL::LogErrorF(Context,"Custom Loot Filter could not register editor artwork: %s.",sprite.path);return false;
        }
    }
    return true;
}
