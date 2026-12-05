// Register only area translations in our own localization namespace at load.
// The loader selects the language; the active mod's JSON remains authoritative.
std::string BuildAreaStringPackage() {
    std::unordered_map<std::string,std::vector<int>> keys;
    auto levels=OpenModTable(L"levels.txt");std::string line;
    if(!std::getline(levels,line))return {};
    const auto header=TsvColumns(line);const auto idAt=ColumnIndex(header,"Id"),keyAt=ColumnIndex(header,"LevelName");
    while(std::getline(levels,line)) {
        const auto row=TsvColumns(line);int id{};const std::string key(Cell(row,keyAt));
        if(ParseNumber(Cell(row,idAt),id) && id>0 && id<=65535 && !key.empty())keys[key].push_back(id);
    }
    std::map<int,std::map<std::string,std::string>> names;
    constexpr std::array languages{"enUS","deDE","frFR","esES","esMX","itIT","plPL","ptBR","ruRU","koKR","jaJP","zhCN","zhTW"};
    for(const auto filename:{L"local/lng/strings/levels.json",L"local/lng/strings/ui.json"}) {
        auto file=OpenModData(filename);const std::string text{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
        const auto parsed=ItemPicker::TintJson::Reader(text,65536).Parse();
        if(!parsed || parsed->kind!=ItemPicker::TintJson::Value::Array)continue;
        for(const auto& entry:parsed->array) {
            const auto* key=entry.Get("Key");if(!key || key->kind!=ItemPicker::TintJson::Value::String)continue;
            const auto found=keys.find(key->text);if(found==keys.end())continue;
            for(const auto id:found->second)for(const auto language:languages) {
                const auto* value=entry.Get(language);
                if(value && value->kind==ItemPicker::TintJson::Value::String && !value->text.empty())names[id][language]=value->text;
            }
        }
    }
    if(names.empty())return {};
    std::string result="[";
    for(const auto& [id,translations]:names) {
        if(result.size()>1)result+=',';
        result+="{\"Key\":"+JsonQuote("CLFAreaName_"+std::to_string(id));
        for(const auto& [language,name]:translations)result+=','+JsonQuote(language)+':'+JsonQuote(name);
        result+='}';
    }
    return result+']';
}
bool RegisterAreaStrings(const D2RL::ResourceService* resources) {
    const auto json=BuildAreaStringPackage();if(json.empty())return true;
    const D2RL::Resources::ResourceRegistration registration{.structSize=D2RL::Resources::ResourceRegistrationSize,
        .path="data/local/lng/strings/d2rloader/custom-loot-filter/areas.json",.bytes=json.data(),.byteCount=json.size()};
    D2RL::Resources::RegistrationHandle handle{};
    if(resources->registerResource(Context,&registration,&handle)==D2RL::Resources::Result::Success)return true;
    Context->LogError("Custom Loot Filter could not register the mod's area translations.");return false;
}
