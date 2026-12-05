// Uses existing validated local-chat routes and SDK Controls/UI-thread services.
// Filter files are read-only; only active selection and its mirror are saved.
std::array<D2RL::Input::ActionHandle,2> FilterCycleActions{};
std::optional<std::string> AdjacentFilter(const std::vector<std::string>& names,std::string_view active,bool next) {
    if(names.empty())return {};
    const auto found=std::find(names.begin(),names.end(),active);
    if(found==names.end())return next?names.front():names.back();
    const auto index=static_cast<std::size_t>(found-names.begin());
    return names[next?(index+1)%names.size():(index+names.size()-1)%names.size()];
}
std::string ActiveFilterMessage(std::string name) {
    name=DisplayFilterName(std::move(name));PrepareNoticeName(name.data(),name.size());name.resize(std::strlen(name.c_str()));
    auto message=EditorText("CLFFilterActive");const auto at=message.find("{filter}");
    if(at==message.npos)throw std::runtime_error("Active filter message is missing its name placeholder");
    const std::string marker="\xEE\x81\xBE";
    message.replace(at,8,marker+"D"+name+marker+"0");return marker+"0"+message;
}
void WriteFilterActivationChat(void* chat,const std::string& line) {
    const ChatText text{line.c_str(),line.size(),InlineStringStorage|line.size()};
    ChatCategory category;ChatOptional optional[4]{};
    PushChatEntry(chat,&text,DefaultTextColor-'0',false,&category,&optional[0],&optional[1],&optional[2],&optional[3],false);
}
void AnnounceActiveFilter(const std::string& name) {
    if(!GetChatState || !PushChatEntry || !ChatTargetsMatch())throw std::runtime_error("Custom Loot Filter cannot announce its active filter: local chat routes are unavailable");
    auto* chat=GetChatState();if(!chat)throw std::runtime_error("Custom Loot Filter cannot announce its active filter: chat is unavailable");
    WriteFilterActivationChat(chat,ActiveFilterMessage(name));
}
bool ActivateAdjacentFilter(bool next) {
    const auto name=AdjacentFilter(FilterStore.List(),FilterStore.active,next);if(!name)return false;
    auto source=Editor::ReadFile(FilterStore.folder/Editor::Utf8Path(*name));
    auto parsed=ParseFilter(source,true);
    // Prepare everything that can reject the target before committing selection.
    FilterStore.Activate(*name);ApplyFilter(std::move(parsed));ActiveSource=std::move(source);
    if(!Draft.dirty)Draft.initialized=false;
    return true;
}
struct FilterCycleRequest {std::uint64_t session;bool next;};
void FilterCycleFailure(const std::string& name,std::string reason) noexcept {
    try {
        PrepareNoticeName(reason.data(),reason.size());reason.resize(std::strlen(reason.c_str()));
        if(reason.size()>300) {std::size_t end=300;while(end && (static_cast<unsigned char>(reason[end])&0xc0)==0x80)--end;reason.resize(end);}
        auto message=EditorText("CLFSwitchFailed");const auto at=message.find("{filter}");
        if(at!=message.npos){auto display=DisplayFilterName(name);PrepareNoticeName(display.data(),display.size());display.resize(std::strlen(display.c_str()));message.replace(at,8,display);}
        if(GetChatState && PushChatEntry && ChatTargetsMatch())if(auto* chat=GetChatState())WriteFilterActivationChat(chat,std::string("\xEE\x81\xBE")+"0"+message+" "+reason);
    }catch(...) {}
}
void __cdecl CycleFilterOnUi(const D2RL::PluginContext*,void* data) noexcept {
    const std::unique_ptr<FilterCycleRequest> request(static_cast<FilterCycleRequest*>(data));
    if(!Active.load() || !request->session || Session.load()!=request->session || !OfflineGame())return;
    std::string target=FilterStore.active;
    try {
        if(EditorShown) {FilterCycleFailure(target,EditorText("CLFCloseEditorFirst"));return;}
        const auto next=AdjacentFilter(FilterStore.List(),FilterStore.active,request->next);
        if(!next) {FilterCycleFailure("",EditorText("CLFNoFilters"));return;}
        target=*next;
        if(!ActivateAdjacentFilter(request->next)) {FilterCycleFailure(target,EditorText("CLFNoFilters"));return;}
    }catch(const std::exception& error) {Context->LogError(error.what());FilterCycleFailure(target,error.what());return;}
    try {AnnounceActiveFilter(FilterStore.active);}catch(const std::exception& error){Context->LogError(error.what());}
}
D2RL::Input::ActionResult __cdecl OnFilterCycleAction(const D2RL::PluginContext*,const D2RL::Input::ActionEvent* event,void* data) noexcept {
    if(!D2RL::Input::HasActionEventField(event,D2RL::Input::ActionEventRequiredSize) || event->kind!=D2RL::Input::ActionEventKind::Pressed || !Active.load() || !Session.load())return D2RL::Input::ActionResult::Ignored;
    auto* request=new(std::nothrow) FilterCycleRequest{Session.load(),data!=nullptr};
    if(!request)return D2RL::Input::ActionResult::Ignored;
    if(Threads->runOnUiThread(Context,CycleFilterOnUi,request)!=D2RL::Threads::Result::Success) {delete request;return D2RL::Input::ActionResult::Ignored;}
    return D2RL::Input::ActionResult::Handled;
}
bool RegisterFilterCycleActions() {
    for(std::size_t i=0;i<FilterCycleActions.size();++i) {
        const auto title=EditorText(i?"CLFNextFilter":"CLFPreviousFilter");
        const D2RL::Input::ActionRegistration action{.structSize=D2RL::Input::ActionRegistrationSize,
            .logicalId=i?"next-loot-filter":"previous-loot-filter",.displayName=title.c_str(),.category="Custom Loot Filter",
            .defaultPrimary={.key=D2RL::Input::Key::None},.defaultSecondary={.key=D2RL::Input::Key::None},
            .callback=OnFilterCycleAction,.userData=i?reinterpret_cast<void*>(1):nullptr};
        if(EditorInput->registerAction(Context,&action,&FilterCycleActions[i])!=D2RL::Input::Result::Success || !FilterCycleActions[i]) {
            Context->LogError("Custom Loot Filter could not register its filter-switching Controls actions");return false;
        }
    }
    return true;
}
