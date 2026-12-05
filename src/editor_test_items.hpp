// Read-only snapshots on the SDK game thread. No native pointers survive a
// callback; UI generation and gameplay session checks reject stale replies.
#if CLF_ENABLE_TEST_ITEM
struct EditorTestItem {std::uint32_t id{},code{},classId{};Quality quality{};};
enum class EditorTestState {NoMatch,Match,Disabled,Unavailable};
struct EditorTestWork {
    std::uintptr_t generation{};std::uint64_t session{};Config config;
    std::optional<EditorTestItem> selected;std::vector<EditorTestItem> items;
    std::vector<EditorTestState> matches;std::array<int,4> winners{-1,-1,-1,-1};bool hidden{};
    std::string error;
};
std::mutex EditorTestMutex;
std::atomic<std::uintptr_t> EditorTestGeneration{1};
std::shared_ptr<EditorTestWork> EditorTestPending,EditorTestReady,EditorTestReport;
std::vector<EditorTestItem> EditorTestItems;
bool EditorTestBusy{};
void CancelEditorTest() noexcept {
    ++EditorTestGeneration;std::lock_guard lock(EditorTestMutex);
    EditorTestPending.reset();EditorTestReady.reset();EditorTestBusy=false;
}
bool ValidEditorTest(const EditorTestWork& work) noexcept {
    return work.generation==EditorTestGeneration.load() && Active.load() && work.session && Session.load()==work.session;
}
std::vector<EditorTestState> EvaluateEditorTest(const Config& config,const DropMatch& item,const void* unit,
    std::optional<std::uint32_t> playerLevel,std::array<int,4>& winners,bool& hidden) {
    std::vector<EditorTestState> states;states.reserve(config.rules.size());winners={-1,-1,-1,-1};hidden=false;
    for(std::size_t i=0;i<config.rules.size();++i) {
        const auto& rule=config.rules[i];
        if(!rule.enabled) {states.push_back(EditorTestState::Disabled);continue;}
        if(!RuleSelectsBase(rule,item)) {states.push_back(EditorTestState::NoMatch);continue;}
        if((rule.HasRecordIndexes() && !RecordIndexVerified) || (RuleNeedsStats(rule) && !ReadItemStat)
            || (rule.playerLevel && !playerLevel)) {states.push_back(EditorTestState::Unavailable);continue;}
        const bool match=RuleSelects(rule,item) && RuleLevelMatches(rule,playerLevel) && RuleStatsMatch(rule,unit);
        states.push_back(match?EditorTestState::Match:EditorTestState::NoMatch);if(!match)continue;
        if(winners[0]<0 && rule.hide.has_value()) {winners[0]=static_cast<int>(i);hidden=*rule.hide;}
        if(winners[1]<0 && rule.borderColor)winners[1]=static_cast<int>(i);
        if(winners[2]<0 && rule.label)winners[2]=static_cast<int>(i);
        if(winners[3]<0 && !rule.notify.empty())winners[3]=static_cast<int>(i);
    }
    return states;
}
void __cdecl FinishEditorTest(const D2RL::PluginContext*,void* data) noexcept {
    try {
        const auto generation=reinterpret_cast<std::uintptr_t>(data);std::shared_ptr<EditorTestWork> ready;
        {std::lock_guard lock(EditorTestMutex);if(EditorTestReady && EditorTestReady->generation==generation)ready=std::move(EditorTestReady);}
        if(!ready || !ValidEditorTest(*ready) || !EditorShown || (Draft.page!=EditorPage::TestItems && Draft.page!=EditorPage::TestResult))return;
        EditorTestBusy=false;EditorTestReport=ready;
        if(!ready->selected)EditorTestItems=ready->items;
        RenderEditor();
    } catch(...) {Context->LogError("Custom Loot Filter could not display the item test result.");}
}
void __cdecl CaptureEditorTest(const D2RL::PluginContext*,void* data) noexcept {
    try {
        const auto generation=reinterpret_cast<std::uintptr_t>(data);std::shared_ptr<EditorTestWork> work;
        {std::lock_guard lock(EditorTestMutex);if(EditorTestPending && EditorTestPending->generation==generation)work=std::move(EditorTestPending);}
        if(!work || !ValidEditorTest(*work))return;
        SettingsReadGuard settingsGuard;const auto game=OfflineGame();
        if(!game || !FindServerUnit || !GetItemCode)work->error="CLFTestUnavailable";
        else if(work->selected) {
            ClientUnit item{};const auto* unit=FindGroundServerItem(game,work->selected->id,item);
            if(!unit || item.classId!=work->selected->classId)work->error="CLFTestGone";
            else {
                const auto facts=ReadDropMatch(item,unit);
                if(facts.code!=work->selected->code)work->error="CLFTestGone";
                else {work->selected=EditorTestItem{facts.id,facts.code,facts.classId,facts.quality};
                    work->matches=EvaluateEditorTest(work->config,facts,unit,ReadPlayerLevel(game),work->winners,work->hidden);}
            }
        } else {
            std::unordered_set<std::uint32_t> seen;
            for(std::size_t bucket=0;bucket<UnitBuckets && work->items.size()<160;++bucket) {
                std::uintptr_t address{};
                if(!Read(Context->exeBase+Native::ClientUnitTable+(ItemUnitType*UnitBuckets+bucket)*sizeof(address),address))continue;
                for(std::size_t depth=0;address && depth<256 && work->items.size()<160;++depth) {
                    ClientUnit client{};if(!Read(address,client))break;
                    if(IsGroundItem(client) && seen.insert(client.id).second) {
                        ClientUnit server{};const auto* unit=FindGroundServerItem(game,client.id,server);
                        if(unit) {const auto facts=ReadDropMatch(server,unit);if(facts.code && (facts.quality!=Quality::Unknown || facts.code==GoldCode))work->items.push_back({facts.id,facts.code,facts.classId,facts.quality});}
                    }
                    if(!Read(address+UnitBucketLink,address))break;
                }
            }
            std::sort(work->items.begin(),work->items.end(),[](const auto& a,const auto& b){return a.code==b.code?a.id<b.id:a.code<b.code;});
        }
        if(!ValidEditorTest(*work))return;
        {std::lock_guard lock(EditorTestMutex);if(!ValidEditorTest(*work))return;EditorTestReady=work;}
        if(Threads->runOnUiThread(Context,FinishEditorTest,data)!=D2RL::Threads::Result::Success) {
            std::lock_guard lock(EditorTestMutex);if(EditorTestReady==work)EditorTestReady.reset();
            Context->LogError("Custom Loot Filter could not queue the item test result. Refresh to retry.");
        }
    } catch(...) {Context->LogError("Custom Loot Filter could not read nearby items for the editor test. Refresh to retry.");}
}
void RequestEditorTest(std::optional<EditorTestItem> item={}) {
    auto config=ParseFilter(Draft.document.Text(),true);CancelEditorTest();
    if(!D2RL::HasThreadServiceField(Threads,D2RL::ThreadServiceRequiredSize) || !Threads->runOnGameThread || !Threads->runOnUiThread)
        throw std::runtime_error(EditorText("CLFTestUnavailable"));
    auto work=std::make_shared<EditorTestWork>();work->generation=EditorTestGeneration.load();work->session=Session.load();
    work->config=std::move(config);work->selected=item;
    {std::lock_guard lock(EditorTestMutex);EditorTestPending=work;}
    EditorTestReport.reset();EditorTestBusy=true;EditorTestScroll=0;Draft.page=item?EditorPage::TestResult:EditorPage::TestItems;
    if(!item)EditorTestItems.clear();
    if(Threads->runOnGameThread(Context,CaptureEditorTest,reinterpret_cast<void*>(work->generation))!=D2RL::Threads::Result::Success) {
        CancelEditorTest();throw std::runtime_error(EditorText("CLFTestUnavailable"));
    }
}
std::string EditorTestItemName(const EditorTestItem& item) {
    const auto code=UnpackCode(item.code);char key[12]{},name[224]{};std::uint32_t size{};
    std::snprintf(key,sizeof(key),"d2r:%s",code.data());
    if(Localization && Localization->getStringByKey(Context,key,name,sizeof(name),&size)==D2RL::Localization::Result::Success
        && size>1 && size<=sizeof(name) && name[size-1]==0) {PrepareNoticeName(name,size-1);if(*name)return name;}
    return code.data();
}
void BuildTestItemRows() {
    EditorLabel("Heading",EditorText("Title")+" - "+EditorText("CLFTestItem"));
    EditorLabel("TestHint",EditorText("CLFTestDraft"));
    const auto row=[](std::string title,std::string value={},bool heading=false) {EditorRows.push_back({"",title,value,title+": "+value,heading || value.empty()});};
    if(EditorTestBusy) {row(EditorText("CLFTestLoading"));return;}
    if(EditorTestReport && !EditorTestReport->error.empty()) {row(EditorText(EditorTestReport->error.c_str()));return;}
    if(Draft.page==EditorPage::TestItems) {
        if(EditorTestItems.empty()) {row(EditorText("CLFTestEmpty"));return;}
        row(EditorText("CLFTestChoose"),{},true);
        for(std::size_t i=0;i<EditorTestItems.size();++i) {
            const auto& item=EditorTestItems[i];const auto title=EditorTestItemName(item);
            const auto quality=item.quality==Quality::Unknown?std::string{}:EditorText(("CLFChoice_"+std::string(QualityNames[static_cast<std::size_t>(item.quality)])).c_str());
            const auto value=quality+" ("+UnpackCode(item.code).data()+")";
            EditorRows.push_back({"J:"+std::to_string(i),title,value,title+" - "+value,false});
        }
    } else if(EditorTestReport && EditorTestReport->selected) {
        const auto& report=*EditorTestReport;row(EditorTestItemName(*report.selected),{},true);row(EditorText("Actions"),{},true);
        constexpr std::array keys{"Field_hide","Field_border","Field_label","Field_notify"};
        for(std::size_t action=0;action<keys.size();++action) {
            const auto winner=report.winners[action];std::string value;
            if(report.hidden && (action==1 || action==2))value=EditorText("Field_hide")+": "+EditorText("True");
            else if(winner<0)value=EditorText(action==1 || action==3?"CLFNone":"CLFTestFallback");
            else {value=EditorText("Rule")+" "+std::to_string(winner+1);if(action==0)value+=" ("+EditorText(report.hidden?"True":"False")+")";}
            row(EditorText(keys[action]),value);
        }
        row(EditorText("Rules"),{},true);
        for(std::size_t i=0;i<report.matches.size();++i) {
            const auto state=report.matches[i];row(EditorText("Rule")+" "+std::to_string(i+1),EditorText(state==EditorTestState::Disabled?"CLFDisabled":
                state==EditorTestState::Match?"CLFTestMatch":state==EditorTestState::Unavailable?"CLFTestUnknown":"CLFTestNoMatch"));
        }
    }
}
#else
// Keep lifecycle call sites uniform; no test state, scans or callbacks exist
// in the normal build. Enable CLF_ENABLE_TEST_ITEM for developer testing.
void CancelEditorTest() noexcept {}
#endif
