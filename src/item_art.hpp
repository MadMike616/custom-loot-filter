#pragma once

namespace CustomLootFilter::ItemPicker {
// Read the game's items.json mapping, including multiline/custom entries.
// This small bounded reader accepts JSON, never evaluates mod-provided text.
class ArtReader {
    std::string_view source,assetField;bool codeKeys;std::size_t at{};
    void Space() {while(at<source.size() && std::isspace(static_cast<unsigned char>(source[at])))++at;}
    bool Take(char c) {Space();if(at==source.size() || source[at]!=c)return false;++at;return true;}
    std::string String() {
        if(!Take('"'))throw 0;std::string value;
        while(at<source.size()) {
            auto c=source[at++];if(c=='"')return value;
            if(static_cast<unsigned char>(c)<32)throw 0;
            if(c=='\\') {
                if(at==source.size())throw 0;c=source[at++];
                if(c=='u') {
                    unsigned code{};
                    for(int i=0;i<4;++i) {if(at==source.size())throw 0;const auto h=source[at++];
                        code=code*16+(h>='0'&&h<='9'?h-'0':h>='a'&&h<='f'?h-'a'+10:h>='A'&&h<='F'?h-'A'+10:throw 0);}
                    c=code<128?static_cast<char>(code):'?';
                } else if(c=='n')c='\n';else if(c=='r')c='\r';else if(c=='t')c='\t';
                else if(c=='b')c='\b';else if(c=='f')c='\f';else if(c!='"'&&c!='\\'&&c!='/')throw 0;
            }
            value+=c;
        }
        throw 0;
    }
    std::string Value(unsigned depth,std::unordered_map<std::string,std::string>& result) {
        if(depth>32)throw 0;Space();if(at==source.size())throw 0;
        if(source[at]=='"')return String();
        if(Take('{')) {
            std::string asset;
            if(Take('}'))return asset;
            do {const auto key=String();if(!Take(':'))throw 0;
                const bool object=([&]{Space();return at<source.size() && source[at]=='{';})();
                const auto value=Value(depth+1,result);
                if(depth==2 && key==assetField)asset=value;
                if(depth==1 && object && (codeKeys?PackCode(key)!=0:!key.empty() && key.size()<512) && SafeAsset(value))result[key]=value;
            }while(Take(','));
            if(!Take('}'))throw 0;return asset;
        }
        if(Take('[')) {
            if(!Take(']')) {do {(void)Value(depth+1,result);}while(Take(','));if(!Take(']'))throw 0;}
            return {};
        }
        const auto start=at;while(at<source.size() && std::string_view(",]} \t\r\n").find(source[at])==std::string_view::npos)++at;
        const auto token=source.substr(start,at-start);
        if(token!="true" && token!="false" && token!="null") {
            // No numeric metadata is used by the artwork map. Still reject
            // malformed primitive tokens rather than recovering partial data.
            if(token.empty() || token.find_first_not_of("-+0123456789.eE")!=token.npos)throw 0;
        }
        return {};
    }
public:
    static bool SafeAsset(std::string_view value) noexcept {
        return !value.empty() && value.size()<240 && value.front()!='/' && value.back()!='/'
            && value.find("..") ==value.npos && value.find("//")==value.npos
            && value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-/")==value.npos;
    }
    explicit ArtReader(std::string_view text,std::string_view field="asset",bool codes=true):source(text),assetField(field),codeKeys(codes) {}
    std::unordered_map<std::string,std::string> Read() noexcept {
        try {std::unordered_map<std::string,std::string> result;
            if(source.starts_with("\xEF\xBB\xBF"))at=3;
            Space();if(at==source.size() || source[at]!='[')return {};
            (void)Value(0,result);Space();if(at!=source.size())return {};return result;
        }catch(...) {return {};}
    }
};
inline std::string RecordArtKey(std::string_view name) {
    std::string result;
    for(unsigned char c:name) {
        if(c>='A' && c<='Z')c+=32;
        if((c>='a'&&c<='z') || (c>='0'&&c<='9'))result+=static_cast<char>(c);
        else if(c!='\'' && c!='.' && !result.empty() && result.back()!='_')result+='_' ;
    }
    while(!result.empty() && result.back()=='_')result.pop_back();return result;
}
}
