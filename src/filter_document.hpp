#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <stdexcept>
#include <vector>
#include <windows.h>

namespace CustomLootFilter::Editor {
inline std::filesystem::path Utf8Path(std::string_view s) {
    return std::filesystem::path(std::u8string(s.begin(),s.end()));
}
inline std::string Trim(std::string_view s) {
    const auto first = s.find_first_not_of(" \r\n\t");
    return first == s.npos ? std::string{} : std::string(s.substr(first, s.find_last_not_of(" \r\n\t") - first + 1));
}
inline std::string Quote(std::string_view value) {
    std::string out = "\"";
    for (char c : value) {
        switch(c) { case '\\': out += "\\\\"; break; case '"': out += "\\\""; break;
        case '\n': out += "\\n"; break; case '\r': out += "\\r"; break; case '\t': out += "\\t"; break;
        default: out += c; }
    }
    return out + '"';
}
inline std::string Unquote(std::string_view s) {
    if (s.size() < 2 || (s.front() != '"' && s.front() != '\'')) return Trim(s);
    std::string out;
    const auto quote = s.front();
    for (std::size_t i=1; i+1<s.size(); ++i) {
        char c=s[i];
        if (c=='\\' && quote=='"' && i+2<s.size()) {
            c=s[++i]; c=c=='n'?'\n':c=='r'?'\r':c=='t'?'\t':c;
        }
        out+=c;
    }
    return out;
}
// Split only at unquoted, top-level newlines. Comments and multiline arrays are
// retained verbatim so untouched rules can be saved without losing their text.
inline std::vector<std::string> Statements(std::string_view text) {
    std::vector<std::string> result;
    std::size_t start{}; int depth{}; char quote{}; bool escape{}, comment{};
    for (std::size_t i=0; i<text.size(); ++i) {
        const char c=text[i];
        if (comment) { if (c!='\n') continue; comment=false; }
        else if (quote) {
            if (escape) escape=false;
            else if (c=='\\' && quote=='"') escape=true;
            else if (c==quote) quote=0;
            continue;
        } else if (c=='"' || c=='\'') { quote=c; continue; }
        else if (c=='#') { comment=true; continue; }
        else if (c=='[' || c=='{') ++depth;
        else if (c==']' || c=='}') --depth;
        if (c=='\n' && depth==0) { result.emplace_back(text.substr(start,i-start+1)); start=i+1; }
    }
    if (start<text.size()) result.emplace_back(text.substr(start));
    return result;
}
struct Field {
    std::string key, op, value, raw;
    std::string Text() const { return raw.empty() ? key + " " + op + " " + value + "\n" : raw; }
};
inline std::string CodeOnly(std::string_view text) {
    std::string result; char quote{}; bool escape{},comment{};
    for(char c:text) {
        if(comment) { if(c=='\n') {comment=false;result+=c;} continue; }
        if(quote) { if(escape)escape=false;else if(c=='\\'&&quote=='"')escape=true;else if(c==quote)quote=0; }
        else if(c=='"'||c=='\'')quote=c;
        else if(c=='#') {comment=true;continue;}
        result+=c;
    }
    return result;
}
inline Field ReadField(std::string_view text) {
    Field f; f.raw=text;
    const auto clean=CodeOnly(text);
    text=clean;
    char quote{}; bool escape{};
    for (std::size_t i=0;i<text.size();++i) {
        const char c=text[i];
        if (quote) { if (escape) escape=false; else if(c=='\\' && quote=='"') escape=true; else if(c==quote) quote=0; }
        else if(c=='"' || c=='\'') quote=c;
        else if(c=='#') break;
        else if(c=='=' || c=='<' || c=='>' || c=='!') {
            f.key=Trim(text.substr(0,i));
            std::size_t end=i+1;
            if (end<text.size() && text[end]=='=') ++end;
            f.op=text.substr(i,end-i);
            auto expr=text.substr(end); char q{}; bool e{}; std::size_t length=expr.size();
            for(std::size_t j=0;j<expr.size();++j) {
                char v=expr[j];
                if(q) { if(e)e=false; else if(v=='\\' && q=='"')e=true; else if(v==q)q=0; }
                else if(v=='"' || v=='\'')q=v;
                else if(v=='#') { length=j; break; }
            }
            f.value=Trim(expr.substr(0,length));
            break;
        }
    }
    return f;
}
struct Rule {
    std::vector<Field> fields;
    std::string header="[[custom-loot-filter.rules]]\n";
    std::string Text() const {
        std::string out=header;
        if(!out.empty() && out.back()!='\n')out+='\n';
        for(const auto& f:fields) out+=f.Text();
        if (out.back()!='\n') out+='\n';
        return out;
    }
    std::vector<std::size_t> Editable() const {
        std::vector<std::size_t> out;
        for (std::size_t i=0;i<fields.size();++i) if(!fields[i].key.empty() && fields[i].key!="enabled" && fields[i].key!="collapsed" && fields[i].key!="comment" && fields[i].key!="bonus_match" && fields[i].key!="bonus_groups") out.push_back(i);
        return out;
    }
};
struct Document {
    std::string preamble;
    std::vector<Rule> rules;
    std::string Description() const {
        bool root{};
        for(const auto& statement:Statements(preamble)) {
            auto code=Trim(CodeOnly(statement));
            if(code.starts_with("\xEF\xBB\xBF"))code.erase(0,3);
            if(code=="[custom-loot-filter]")root=true;
            else if(root) {const auto field=ReadField(statement);if(field.key=="description")return Unquote(field.value);}
        }
        return {};
    }
    void SetDescription(std::string_view value) {
        if(value.size()>2048)throw std::runtime_error("Filter description exceeds the 2048-byte limit");
        for(const unsigned char c:value)if(c<32 && c!='\n' && c!='\r' && c!='\t')throw std::runtime_error("Invalid control character in filter description");
        if(Description()==value)return;
        auto statements=Statements(preamble);bool root{},replaced{};
        for(auto& statement:statements) {
            auto code=Trim(CodeOnly(statement));
            if(code.starts_with("\xEF\xBB\xBF"))code.erase(0,3);
            if(code=="[custom-loot-filter]")root=true;
            else if(root) {
                const auto field=ReadField(statement);
                if(field.key!="description")continue;
                // Retain whitespace, the trailing comment and the line ending.
                const auto position=statement.find(field.value,statement.find('=')+1);
                if(position==std::string::npos)throw std::runtime_error("Cannot update filter description");
                statement.replace(position,field.value.size(),Quote(value));replaced=true;
            }
        }
        std::string result;for(const auto& statement:statements)result+=statement;
        if(!replaced) {
            if(!result.empty() && result.back()!='\n')result+='\n';
            if(!root)result+="[custom-loot-filter]\n";
            result+="description = "+Quote(value)+"\n";
        }
        preamble=std::move(result);
    }
    static Document Parse(std::string_view source) {
        Document doc;
        for(auto& statement:Statements(source)) {
            if(Trim(CodeOnly(statement))=="[[custom-loot-filter.rules]]") doc.rules.emplace_back().header=statement;
            else if(doc.rules.empty()) doc.preamble+=statement;
            else doc.rules.back().fields.push_back(ReadField(statement));
        }
        return doc;
    }
    std::string Text() const {
        std::string out=preamble;
        if(!out.empty() && out.back()!='\n') out+='\n';
        for(const auto& rule:rules) out+=rule.Text();
        return out;
    }
};
inline bool ValidFileName(std::string_view name) {
    if(name.empty() || name.size()>100 || name.front()=='.' || name.back()==' ' || name.back()=='.') return false;
    if(name.find_first_of("<>:\"/\\|?*\r\n\t")!=name.npos) return false;
    for(unsigned char c:name) if(c<32) return false;
    auto base=std::string(name.substr(0,name.find('.')));
    for(char& c:base) if(c>='a' && c<='z') c-=32;
    if(base=="CON"||base=="PRN"||base=="AUX"||base=="NUL") return false;
    if(base.size()==4 && (base.starts_with("COM") || base.starts_with("LPT")) && base[3]>='1' && base[3]<='9') return false;
    return true;
}
inline std::string FileName(std::string name) {
    if(!ValidFileName(name)) throw std::runtime_error("Invalid filter name");
    auto extension=Utf8Path(name).extension().string();
    for(auto& c:extension) if(c>='A' && c<='Z')c+=32;
    if(extension!=".toml") name+=".toml";
    return name;
}
inline std::string ReadFile(const std::filesystem::path& path) {
    std::error_code error;
    const auto size=std::filesystem::file_size(path,error);
    if(error || size>64*1024) throw std::runtime_error("Cannot read filter (64 KiB limit)");
    std::ifstream file(path,std::ios::binary);
    if(!file) throw std::runtime_error("Cannot open filter");
    std::string text(std::istreambuf_iterator<char>{file},{});
    if(file.bad()) throw std::runtime_error("Cannot read complete filter");
    return text;
}
inline void AtomicWrite(const std::filesystem::path& path, std::string_view text) {
    std::filesystem::create_directories(path.parent_path());
    auto temporary=path; temporary+=L".tmp";
    HANDLE file=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot create filter temporary file; check permissions or a leftover .tmp file");
    DWORD written{};
    const bool complete=WriteFile(file,text.data(),static_cast<DWORD>(text.size()),&written,nullptr) && written==text.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if(!complete || !MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temporary.c_str()); throw std::runtime_error("Cannot save filter");
    }
}
}
