#pragma once

namespace EditorGeometry {
inline constexpr int PanelWidth=1560,PanelHeight=820;
inline constexpr int TallPanelHeight=1640;
inline constexpr int SearchPanelWidth=2040,PickerColumnWidth=890,PickerTableWidth=1780;
inline constexpr int TierColumnWidth=PickerTableWidth/3;
inline constexpr int ListWidth=448,ListHeight=60;
inline constexpr int ButtonWidth=416,ButtonHeight=64;
inline constexpr D2RL::Widgets::Rect Heading{80,32,1400,50};
inline constexpr D2RL::Widgets::Rect Status{80,84,1400,32};
inline constexpr D2RL::Widgets::Rect Editing{80,120,1400,32};
inline constexpr D2RL::Widgets::Rect Preview{600,300,880,250};
inline constexpr D2RL::Widgets::Rect RuleViewport{80,168,1320,1256};
// Native arrows sit immediately outside the controller's track rectangle.
inline constexpr D2RL::Widgets::Rect RuleController{1420,200,52,1192};
inline constexpr D2RL::Widgets::Rect ItemViewport{80,296,1800,1128};
inline constexpr D2RL::Widgets::Rect ItemController{1900,328,52,1064};
inline constexpr D2RL::Widgets::Rect SummaryFrame{584,152,908,392};
inline constexpr D2RL::Widgets::Rect SummaryHeading{600,164,876,36};
inline constexpr D2RL::Widgets::Rect SummaryViewport{600,212,812,316};
inline constexpr D2RL::Widgets::Rect SummaryTrack{1420,212,56,316};
inline constexpr D2RL::Widgets::Rect SummaryController{1422,244,52,252};
inline constexpr D2RL::Widgets::Rect SummaryHint{600,552,880,60};
inline constexpr int SummaryRowHeight=78;
inline constexpr int RuleWidth=1300,RuleHeight=62,RuleContentHeight=54,RuleFontSize=24;
inline constexpr D2RL::Widgets::Rect Selector{80,160,ListWidth,ListHeight};
inline std::unordered_map<std::string,std::string> ButtonTitles;
// Conservative display widths keep filenames and rule summaries on one line.
// Full values remain in the draft and the editable input controls.
inline std::string FitLine(std::string_view text,int width,int pointSize=20) {
    float used{};std::size_t cut{};
    const auto cost=[](unsigned char c) {
        if(c>=128)return 36.0F;
        if(c==' ' || c=='.' || c==',' || c=='i' || c=='l')return 14.0F;
        if(c=='W' || c=='M' || c=='w' || c=='m')return 32.0F;
        return 26.0F;
    };
    for(std::size_t i=0;i<text.size();) {
        const auto c=static_cast<unsigned char>(text[i]);
        const std::size_t length=c<128?1:c<224?2:c<240?3:4;
        used+=cost(c)*pointSize/20.0F;i=std::min(text.size(),i+length);
        if(used<=width-42)cut=i;
    }
    return used<=width?std::string(text):std::string(text.substr(0,cut))+"...";
}
inline constexpr auto List(int row,bool profile) -> D2RL::Widgets::Rect {
    return {80,160+row*76+(profile?76:0),ListWidth,ListHeight};
}
inline constexpr auto Footer(int index,bool tall,bool wide=false) -> D2RL::Widgets::Rect {
    return {80+(index%3)*(wide?728:488),(tall?1440:620)+(index/3)*88,ButtonWidth,ButtonHeight};
}
inline auto InputLabel(std::string_view name) -> D2RL::Widgets::Rect {
    if(name=="Max")return {1080,252,400,32};
    if(name=="Search")return {80,164,880,32};
    if(name=="Description")return {600,300,880,32};
    if(name=="Gold")return {1440,1506,416,26};
    if(name=="Count")return {600,488,880,32};
    const int y=name=="Code"||name=="Name"?160:name=="Value"?252:name=="Params"?340:500;
    return {600,y,880,32};
}
inline auto Input(std::string_view name) -> D2RL::Widgets::Rect {
    const auto label=InputLabel(name);
    if(name=="Gold")return {1440,1536,416,48};
    if(name=="Count")return {600,524,160,48};
    return {label.x,label.y+36,label.width,name=="Name"?72:name=="Description"?244:name=="Params"?108:48};
}
}
