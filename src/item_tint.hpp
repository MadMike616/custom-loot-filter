#pragma once
#include "filter_config.hpp"
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace CustomLootFilter::ItemPicker {
// Only metadata is read. Native UI layouts permit comments and trailing commas.
namespace TintJson {
struct Value {
    enum Kind {Null,Number,String,Boolean,Array,Object} kind{Null};
    double number{};std::string text;std::vector<Value> array;std::map<std::string,Value,std::less<>> object;
    const Value* Get(std::string_view key) const {const auto it=object.find(key);return it==object.end()?nullptr:&it->second;}
};
class Reader {
    std::string_view text;std::size_t at{},nodes{},nodeLimit;
    void Space() {
        for(;;) {
            while(at<text.size() && (text[at]==' ' || text[at]=='\t' || text[at]=='\r' || text[at]=='\n'))++at;
            if(text.substr(at,2)=="//") {at=text.find('\n',at+2);if(at==text.npos)at=text.size();}
            else if(text.substr(at,2)=="/*") {const auto end=text.find("*/",at+2);if(end==text.npos)throw 0;at=end+2;}
            else return;
        }
    }
    bool Take(char c) {Space();if(at<text.size() && text[at]==c){++at;return true;}return false;}
    unsigned Hex() {
        unsigned result{};
        for(int i=0;i<4;++i) {
            if(at==text.size())throw 0;const auto c=text[at++];
            result=result*16+(c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:throw 0);
        }
        return result;
    }
    std::string String() {
        if(!Take('"'))throw 0;std::string result;
        while(at<text.size()) {
            auto c=text[at++];if(c=='"')return result;if(static_cast<unsigned char>(c)<32)throw 0;
            if(c=='\\') {
                if(at==text.size())throw 0;c=text[at++];
                if(c=='u') {
                    auto value=Hex();
                    if(value>=0xd800 && value<=0xdbff) {
                        if(text.substr(at,2)!="\\u")throw 0;at+=2;const auto low=Hex();
                        if(low<0xdc00 || low>0xdfff)throw 0;value=0x10000+((value-0xd800)<<10)+(low-0xdc00);
                    } else if(value>=0xdc00 && value<=0xdfff)throw 0;
                    if(value<0x80)result+=static_cast<char>(value);
                    else {
                        if(value>=0x10000)result+=static_cast<char>(0xf0|(value>>18));
                        if(value>=0x800)result+=static_cast<char>((value>=0x10000?0x80:0xe0)|((value>>12)&0x3f));
                        result+=static_cast<char>((value>=0x800?0x80:0xc0)|((value>>6)&0x3f));result+=static_cast<char>(0x80|(value&0x3f));
                    }
                    if(result.size()>65536)throw 0;continue;
                }
                if(c=='n')c='\n';else if(c=='r')c='\r';else if(c=='t')c='\t';else if(c=='b')c='\b';else if(c=='f')c='\f';
                else if(c!='"' && c!='\\' && c!='/')throw 0;
            }
            result+=c;if(result.size()>65536)throw 0;
        }
        throw 0;
    }
    Value Read(unsigned depth) {
        if(depth>48 || ++nodes>nodeLimit)throw 0;Space();if(at==text.size())throw 0;Value value;
        if(Take('{')) {
            value.kind=Value::Object;
            if(!Take('}'))for(;;) {
                auto key=String();if(key.size()>512 || !Take(':'))throw 0;
                if(!value.object.emplace(std::move(key),Read(depth+1)).second)throw 0;
                if(Take('}'))break;if(!Take(','))throw 0;if(Take('}'))break;
            }
        } else if(Take('[')) {
            value.kind=Value::Array;
            if(!Take(']'))for(;;) {value.array.push_back(Read(depth+1));if(Take(']'))break;if(!Take(','))throw 0;if(Take(']'))break;}
        } else if(text[at]=='"') {value.kind=Value::String;value.text=String();}
        else if(text.substr(at,4)=="null")at+=4;
        else if(text.substr(at,4)=="true") {value.kind=Value::Boolean;value.number=1;at+=4;}
        else if(text.substr(at,5)=="false") {value.kind=Value::Boolean;at+=5;}
        else {
            if(text[at]!='-' && (text[at]<'0'||text[at]>'9'))throw 0;
            const auto parsed=std::from_chars(text.data()+at,text.data()+text.size(),value.number);
            if(parsed.ec!=std::errc{} || !std::isfinite(value.number))throw 0;
            at=static_cast<std::size_t>(parsed.ptr-text.data());value.kind=Value::Number;
        }
        return value;
    }
public:
    explicit Reader(std::string_view source,std::size_t limit=16384):text(source),nodeLimit(limit) {if(text.starts_with("\xEF\xBB\xBF"))at=3;}
    std::optional<Value> Parse() {try {if(text.size()>2*1024*1024)return {};auto value=Read(0);Space();if(at!=text.size())return {};return value;}catch(...){return {};}}
};
inline const Value* HelperFields(const Value& value,unsigned depth=0) {
    if(depth>48)return nullptr;
    const auto name=value.Get("name"),type=value.Get("type");
    if(name && name->text=="SpriteColoringHelper" && (!type || type->text=="SpriteColoringHelper"))return value.Get("fields");
    if(const auto children=value.Get("children"))for(const auto& child:children->array)if(const auto found=HelperFields(child,depth+1))return found;
    return nullptr;
}
}
struct ItemTint {
    std::array<float,6> range{};std::array<float,4> hsv{},tint{};
    bool operator==(const ItemTint&) const=default;
};
inline std::string TintAssetKey(std::string_view asset) {
    std::string result;
    for(auto c:asset) {
        if(static_cast<unsigned char>(c)<32 || static_cast<unsigned char>(c)>126)return {};
        if(c=='\\')c='/';if(c>='A'&&c<='Z')c+=32;result+=c;
    }
    for(const auto prefix:{"data/hd/global/ui/lowend/","data/hd/global/ui/","hd/global/ui/lowend/","hd/global/ui/"})
        if(result.starts_with(prefix)) {result.erase(0,std::strlen(prefix));break;}
    if(result.ends_with(".sprite"))result.resize(result.size()-7);
    if(!result.starts_with("items/") || result.find("..")!=result.npos || result.find(':')!=result.npos)return {};
    return result;
}
class TintCatalog {
    using Value=TintJson::Value;
    struct Transform {std::array<float,4> hsv,tint;};
    std::vector<std::optional<std::array<float,6>>> ranges;
    std::vector<std::optional<Transform>> transforms;
    std::vector<std::string> colorCodes;
    std::map<std::string,std::optional<std::array<float,6>>,std::less<>> rangeOverrides;
    std::map<std::pair<std::string,std::string>,std::optional<Transform>> transformOverrides;
    template<std::size_t N> static std::optional<std::array<float,N>> Floats(const Value* value) {
        if(!value || value->kind!=Value::Array || value->array.size()!=N)return {};
        std::array<float,N> result{};
        for(std::size_t i=0;i<N;++i) {
            const auto& n=value->array[i];if(n.kind!=Value::Number || !std::isfinite(n.number) || std::abs(n.number)>16)return {};
            result[i]=static_cast<float>(n.number);
        }
        return result;
    }
    static std::optional<std::array<float,6>> Range(const Value& value) {
        if(value.kind==Value::String && value.text=="$EmptyColorRange")return std::array<float,6>{};
        const auto hue=Floats<2>(value.Get("hue")),sat=Floats<2>(value.Get("saturation")),val=Floats<2>(value.Get("value"));
        if(!hue || !sat || !val)return {};
        return std::array<float,6>{(*hue)[0],(*hue)[1],(*sat)[0],(*sat)[1],(*val)[0],(*val)[1]};
    }
    static std::optional<Transform> Color(const Value& value) {
        if(value.kind!=Value::Object)return {};
        const auto hsv=value.Get("hsvTransform")?Floats<4>(value.Get("hsvTransform")):std::optional{std::array<float,4>{}};
        const auto tint=value.Get("tintTransform")?Floats<4>(value.Get("tintTransform")):std::optional{std::array<float,4>{}};
        if(!hsv || !tint || std::any_of(tint->begin(),tint->end(),[](float n){return n<0 || n>1;}))return {};
        return Transform{*hsv,*tint};
    }
public:
    bool valid{};
    explicit TintCatalog(std::string_view defaults) {
        const auto root=TintJson::Reader(defaults).Parse();if(!root)return;
        const auto codes=root->Get("colorCodes"),fields=root->Get("fields");if(!codes || !fields)return;
        for(const auto& code:codes->array)if(code.kind==Value::String)colorCodes.push_back(code.text);else return;
        Apply(*fields);valid=!ranges.empty() && transforms.size()==colorCodes.size();
    }
    void Apply(const Value& fields) {
        if(const auto values=fields.Get("colorRange")) {ranges.clear();for(const auto& value:values->array)ranges.push_back(Range(value));}
        if(const auto values=fields.Get("colorTransform")) {transforms.clear();for(const auto& value:values->array)transforms.push_back(Color(value));}
        if(const auto values=fields.Get("colorRangeOverride")) {
            rangeOverrides.clear();
            for(const auto& row:values->array)if(row.array.size()==2) {
                const auto key=TintAssetKey(row.array[0].text);const auto value=Range(row.array[1]);
                if(!key.empty())rangeOverrides[key]=value;
            }
        }
        if(const auto values=fields.Get("colorTransformOverride")) {
            transformOverrides.clear();
            for(const auto& row:values->array)if(row.array.size()==3) {
                const auto key=TintAssetKey(row.array[0].text);const auto value=Color(row.array[2]);
                if(!key.empty() && !row.array[1].text.empty())transformOverrides[{key,TypeNameKey(row.array[1].text)}]=value;
            }
        }
    }
    bool SetColorCodes(std::istream& file) {
        std::string line;if(!std::getline(file,line))return false;
        if(line.starts_with("\xEF\xBB\xBF"))line.erase(0,3);
        const auto header=TsvColumns(line);const auto column=ColumnIndex(header,"Code");if(column==header.size())return false;
        std::vector<std::string> codes;std::unordered_set<std::string> seen;
        while(std::getline(file,line)) {
            const auto cells=TsvColumns(line);auto code=TypeNameKey(Cell(cells,column));if(code.empty())continue;
            if(code.size()>32 || !seen.insert(code).second || codes.size()>=256)return false;codes.push_back(std::move(code));
        }
        if(codes.empty())return false;colorCodes=std::move(codes);return true;
    }
    std::optional<ItemTint> Resolve(std::string_view asset,int inventoryTransform,std::string_view code) const {
        if(!valid || code.empty())return {};const auto key=TintAssetKey(asset);if(key.empty())return {};
        std::optional<std::array<float,6>> range;
        if(const auto it=rangeOverrides.find(key);it!=rangeOverrides.end())range=it->second;
        else if(inventoryTransform>=0 && static_cast<std::size_t>(inventoryTransform)<ranges.size())range=ranges[inventoryTransform];
        if(!range || std::all_of(range->begin(),range->end(),[](float value){return value==0;}))return {};
        const auto normalized=TypeNameKey(code);std::optional<Transform> color;
        if(const auto it=transformOverrides.find({key,normalized});it!=transformOverrides.end())color=it->second;
        else if(const auto codeIt=std::find(colorCodes.begin(),colorCodes.end(),normalized);codeIt!=colorCodes.end()) {
            const auto index=static_cast<std::size_t>(codeIt-colorCodes.begin());if(index<transforms.size())color=transforms[index];
        }
        if(!color)return {};return ItemTint{*range,color->hsv,color->tint};
    }
};
}
