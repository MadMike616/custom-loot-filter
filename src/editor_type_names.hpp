std::string LocalizedItemType(const std::string& code,const std::string& name) {
    // Author-provided JSON keys win. Standard categories also have translated
    // editor captions when ItemTypes has no matching localization key.
    for(const auto& key:{name,code})if(!key.empty() && Localization) {
        const auto own=ModLocalizationKey(key);char text[512]{};std::uint32_t required{};
        if(Localization->getStringByKey(Context,own.data(),text,sizeof(text),&required)==D2RL::Localization::Result::Success && required>1 && required<=sizeof(text) && !text[required-1])return text;
    }
    for(const auto& [type,key]:{std::pair{"axe","Axes"},{"swor","Swords"},{"mace","Maces"},{"hamm","Hammers"},{"club","Clubs"},
        {"scep","Scepters"},{"wand","Wands"},{"staf","Staves"},{"bow","Bows"},{"xbow","Crossbows"},{"spea","Spears"},{"pole","Polearms"},
        {"knif","Daggers"},{"tkni","ThrowingKnives"},{"taxe","ThrowingAxes"},{"jave","Javelins"},{"shie","Shields"},{"helm","Helms"},
        {"tors","BodyArmor"},{"boot","Boots"},{"glov","Gloves"},{"belt","Belts"},{"ring","Rings"},{"amul","Amulets"},{"jewl","Jewels"},
        {"rune","Runes"},{"gem","Gems"},{"char","Charms"}})if(code==type) {
        const auto lookup="CLFGroup_"+std::string(key);const auto value=EditorText(lookup.c_str());if(value!=lookup)return value;
    }
    return CatalogText(name,name.empty()?code:name);
}
