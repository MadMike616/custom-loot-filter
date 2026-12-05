// Copy active-mod translations into our namespace; SDK selects the language.
std::string BuildModStringPackage() {
    constexpr std::array languages{"enUS","deDE","frFR","esES","esMX","itIT","plPL","ptBR","ruRU","koKR","jaJP","zhCN","zhTW"};
    std::map<std::string,std::map<std::string,std::string>> strings;
    std::unordered_map<std::string,std::string> originals;std::unordered_set<std::string> collisions;
    for(const auto filename:{L"item-gems.json",L"item-modifiers.json",L"item-nameaffixes.json",L"item-names.json",L"item-runes.json",L"skills.json",L"levels.json",L"ui.json"}) {
        auto file=OpenModData(std::wstring(L"local/lng/strings/")+filename);
        const std::string text{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
        const auto parsed=ItemPicker::TintJson::Reader(text,131072).Parse();
        if(!parsed || parsed->kind!=ItemPicker::TintJson::Value::Array)continue;
        for(const auto& entry:parsed->array) {
            const auto* key=entry.Get("Key");if(!key || key->kind!=ItemPicker::TintJson::Value::String || key->text.empty())continue;
            const std::string own=ModLocalizationKey(key->text).data();
            const auto [it,added]=originals.emplace(own,key->text);if(!added && it->second!=key->text) {collisions.insert(own);continue;}
            for(const auto language:languages)if(const auto* value=entry.Get(language);value && value->kind==ItemPicker::TintJson::Value::String && !value->text.empty())strings[own][language]=value->text;
        }
    }
    std::string result="[";
    for(const auto& [key,translations]:strings)if(!collisions.contains(key)) {
        if(result.size()>1)result+=',';result+="{\"Key\":"+JsonQuote(key);
        for(const auto& [language,value]:translations)result+=','+JsonQuote(language)+':'+JsonQuote(value);result+='}';
    }
    return result+']';
}
bool RegisterModStrings(const D2RL::ResourceService* resources) {
    const auto json=BuildModStringPackage();if(json=="[]")return true;
    const D2RL::Resources::ResourceRegistration registration{.structSize=D2RL::Resources::ResourceRegistrationSize,
        .path="data/local/lng/strings/d2rloader/custom-loot-filter/mod-names.json",.bytes=json.data(),.byteCount=json.size()};
    D2RL::Resources::RegistrationHandle handle{};
    if(resources->registerResource(Context,&registration,&handle)==D2RL::Resources::Result::Success)return true;
    Context->LogError("Custom Loot Filter could not register the mod's catalog translations.");return false;
}
