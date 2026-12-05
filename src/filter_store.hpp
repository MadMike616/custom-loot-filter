#pragma once
#include "filter_document.hpp"
#include <optional>
#include <charconv>
#include <stdexcept>
#include <atomic>

namespace CustomLootFilter::Editor {
struct DeleteFailure : std::runtime_error {
    std::string key;
    DeleteFailure(std::string messageKey,std::string detail)
        :std::runtime_error(std::move(detail)),key(std::move(messageKey)){}
};
struct Store {
    std::filesystem::path settings, folder, backups, mirror;
    std::string active;
    static std::string ReadRevealModifier(std::string_view text) {
        bool owned{},seen{};std::string value="shift";
        for(const auto& statement:Statements(text)) {
            const auto code=Trim(CodeOnly(statement));if(code.starts_with('['))owned=code=="[custom-loot-filter]";
            const auto field=ReadField(statement);if(!owned || field.key!="reveal_modifier")continue;
            if(seen)throw std::runtime_error("Duplicate reveal_modifier setting");seen=true;
            const auto raw=Trim(field.value);
            if(raw.size()<2 || !((raw.front()=='\"' && raw.back()=='\"') || (raw.front()=='\'' && raw.back()=='\'')))
                throw std::runtime_error("reveal_modifier must be a quoted string: shift, ctrl or none");
            value=Unquote(raw);
            if(value!="shift" && value!="ctrl" && value!="none")throw std::runtime_error("reveal_modifier must be shift, ctrl or none");
        }
        return value;
    }
    std::string RevealModifier() const {return std::filesystem::exists(settings)?ReadRevealModifier(ReadFile(settings)):"shift";}
    static std::string RevealModifierText(std::string_view text,std::string_view value) {
        if(value!="shift" && value!="ctrl" && value!="none")throw std::runtime_error("reveal_modifier must be shift, ctrl or none");
        const auto line="reveal_modifier = "+Quote(value)+"\n";
        bool owned{},section{},written{};std::string result;
        for(const auto& statement:Statements(text)) {
            const auto code=Trim(CodeOnly(statement));
            if(code.starts_with('[')) {
                if(owned && !written) {if(!result.empty() && result.back()!='\n')result+='\n';result+=line;written=true;}
                owned=code=="[custom-loot-filter]";section|=owned;
            }
            if(owned && ReadField(statement).key=="reveal_modifier") {if(!written) {result+=line;written=true;}}
            else result+=statement;
        }
        if(!written) {if(!result.empty() && result.back()!='\n')result+='\n';if(!section)result+="[custom-loot-filter]\n";result+=line;}
        return WithIhtMetadata(std::move(result));
    }
    void SaveRevealModifier(std::string_view value) {
        std::vector<std::pair<std::filesystem::path,std::string>> writes;
        if(!mirror.empty()) {const auto path=mirror/settings.filename();writes.emplace_back(path,RevealModifierText(std::filesystem::exists(path)?ReadFile(path):std::string{},value));}
        writes.emplace_back(settings,RevealModifierText(std::filesystem::exists(settings)?ReadFile(settings):std::string{},value));
        Commit(std::move(writes));
    }
    static unsigned ReadSoundVolume(std::string_view text) {
        bool owned{},seen{};unsigned volume=100;
        for(const auto& statement:Statements(text)) {
            const auto code=Trim(CodeOnly(statement));
            if(code.starts_with('['))owned=code=="[custom-loot-filter]";
            const auto field=ReadField(statement);
            if(!owned || field.key!="sound_volume")continue;
            if(seen)throw std::runtime_error("Duplicate sound_volume setting");seen=true;
            const auto value=Trim(field.value);const auto parsed=std::from_chars(value.data(),value.data()+value.size(),volume);
            if(parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || volume>100)
                throw std::runtime_error("sound_volume must be an integer from 0 to 100");
        }
        return volume;
    }
    unsigned SoundVolume() const {return std::filesystem::exists(settings)?ReadSoundVolume(ReadFile(settings)):100;}
    static std::string VolumeText(std::string_view text,unsigned volume) {
        if(volume>100)throw std::runtime_error("sound_volume must be an integer from 0 to 100");
        bool owned{},section{},written{};std::string result;
        // Emit exactly one owned value; preserve all other statements verbatim.
        for(const auto& statement:Statements(text)) {
            const auto code=Trim(CodeOnly(statement));
            if(code.starts_with('[')) {
                if(owned && !written) {if(!result.empty() && result.back()!='\n')result+='\n';result+="sound_volume = "+std::to_string(volume)+"\n";written=true;}
                owned=code=="[custom-loot-filter]";section|=owned;
            }
            if(owned && ReadField(statement).key=="sound_volume") {
                if(!written) {result+="sound_volume = "+std::to_string(volume)+"\n";written=true;}
            } else result+=statement;
        }
        if(!written) {
            if(!result.empty() && result.back()!='\n')result+='\n';
            if(!section)result+="[custom-loot-filter]\n";
            result+="sound_volume = "+std::to_string(volume)+"\n";
        }
        return WithIhtMetadata(std::move(result));
    }
    void SaveSoundVolume(unsigned volume) {
        std::vector<std::pair<std::filesystem::path,std::string>> writes;
        if(!mirror.empty()) {const auto path=mirror/settings.filename();writes.emplace_back(path,VolumeText(std::filesystem::exists(path)?ReadFile(path):std::string{},volume));}
        writes.emplace_back(settings,VolumeText(std::filesystem::exists(settings)?ReadFile(settings):std::string{},volume));
        Commit(std::move(writes));
    }
    static std::string IhtMetadata(std::string_view text) {
        std::string result;bool owned{};
        for(const auto& statement:Statements(text)) {
            const auto code=Trim(CodeOnly(statement));
            if(code.starts_with('['))owned=code=="[iht]";
            if(owned)result+=statement;
        }
        return result;
    }
    static std::string WithIhtMetadata(std::string text) {
        const auto metadata=IhtMetadata(text);
        if(metadata.empty()) {
            if(!text.empty() && text.back()!='\n')text+='\n';
            return text+"\n[iht]\nexclude = false\n";
        }
        for(const auto& statement:Statements(metadata))if(ReadField(statement).key=="exclude")return text;
        // Existing IHT metadata stays byte-for-byte; add only its missing key.
        const auto position=text.find(metadata);
        auto addition=metadata;if(addition.back()!='\n')addition+='\n';addition+="exclude = false\n";
        text.replace(position,metadata.size(),addition);return text;
    }
    static std::pair<std::string,bool> Selection(std::string_view text) {
        std::string name;bool complete{},owned{},seenName{},seenToken{};
        for(const auto& statement:Statements(text)) {
            const auto code=Trim(CodeOnly(statement));
            if(code.starts_with('['))owned=code=="[custom-loot-filter]";
            if(!owned)continue;
            const auto field=ReadField(statement);
            if(field.key=="active_filter") {
                if(seenName)throw std::runtime_error("Duplicate active_filter setting");
                seenName=true;name=Unquote(field.value);
            }
            if(field.key=="filter_migration_complete") {
                if(seenToken)throw std::runtime_error("Duplicate migration token");
                seenToken=true;complete=field.value=="true";
            }
        }
        return {name,complete};
    }
    std::string SettingsText(std::string_view selected,const std::filesystem::path& path) const {
        const auto old=std::filesystem::exists(path)?ReadFile(path):std::string{};
        if(Selection(old).second) {
            std::string result;bool owned{};
            for(const auto& statement:Statements(old)) {
                const auto code=Trim(CodeOnly(statement));
                if(code.starts_with('['))owned=code=="[custom-loot-filter]";
                const auto field=ReadField(statement);
                if(owned && field.key=="active_filter")result+="active_filter = "+Quote(selected)+"\n";
                else if(owned && field.key=="filter_migration_complete")result+="filter_migration_complete = true\n";
                else result+=statement;
            }
            return WithIhtMetadata(std::move(result));
        }
        return WithIhtMetadata("# Filter rules are in the Loot Filters folder.\n[custom-loot-filter]\nactive_filter = "
            +Quote(selected)+"\nfilter_migration_complete = true\nsound_volume = 100\n"+IhtMetadata(old));
    }
    // Back up every affected file before the first write. A failed multi-file
    // save rolls back, including the plugin's own existing I Hate TOMLs copy.
    void Commit(std::vector<std::pair<std::filesystem::path,std::string>> writes) {
        struct Previous { std::filesystem::path path; std::optional<std::string> text; };
        std::vector<Previous> originals;
        FILETIME now{}; GetSystemTimeAsFileTime(&now);
        const auto stamp=std::to_string((std::uint64_t(now.dwHighDateTime)<<32)|now.dwLowDateTime);
        static std::atomic_uint64_t sequence{};
        const auto backup=backups/std::filesystem::path(stamp+"-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(++sequence));
        for(std::size_t i=0;i<writes.size();++i) {
            const auto& path=writes[i].first;
            std::optional<std::string> old;
            if(std::filesystem::exists(path)) old=ReadFile(path);
            if(old && *old==writes[i].second) continue;
            if(old) AtomicWrite(backup/(std::to_wstring(i)+L"-"+path.filename().wstring()+L".bak"),*old);
            originals.push_back({path,std::move(old)});
        }
        std::size_t applied{};
        try {
            for(const auto& old:originals) {
                const auto entry=std::find_if(writes.begin(),writes.end(),[&](const auto& w){return w.first==old.path;});
                AtomicWrite(old.path,entry->second); ++applied;
            }
        } catch(...) {
            bool restored=true;
            for(std::size_t i=applied;i>0;--i) {
                const auto& old=originals[i-1];
                try { if(old.text) AtomicWrite(old.path,*old.text); else std::filesystem::remove(old.path); }
                catch(...) { restored=false; }
            }
            if(!restored) throw std::runtime_error("Save failed and rollback was incomplete. Restore the timestamped Custom Loot Filter backup before restarting");
            throw;
        }
    }
    void Save(std::string name,std::string source) {
        name=FileName(std::move(name));
        std::vector<std::pair<std::filesystem::path,std::string>> writes;
        writes.emplace_back(folder/Utf8Path(name),source);
        if(!mirror.empty()) writes.emplace_back(mirror/L"Loot Filters"/Utf8Path(name),source);
        // The completion token and selection are committed last.
        if(!mirror.empty()) writes.emplace_back(mirror/settings.filename(),SettingsText(name,mirror/settings.filename()));
        writes.emplace_back(settings,SettingsText(name,settings));
        Commit(std::move(writes)); active=std::move(name);
    }
    void Activate(std::string name) {
        name=FileName(std::move(name));
        std::vector<std::pair<std::filesystem::path,std::string>> writes;
        if(!mirror.empty())writes.emplace_back(mirror/settings.filename(),SettingsText(name,mirror/settings.filename()));
        writes.emplace_back(settings,SettingsText(name,settings));
        Commit(std::move(writes));active=std::move(name);
    }
    // Deletion has its own transaction so ordinary Save/Activate semantics stay
    // unchanged. Read and back up every affected file before the first removal.
    // A changed file or failed mirror/settings operation restores prior bytes.
    std::filesystem::path Delete(const std::string& name,std::string_view expected,
        const std::string& replacement,std::string_view replacementSource) {
        const auto read=[](const std::filesystem::path& path)->std::optional<std::string> {
            const auto attributes=GetFileAttributesW(path.c_str());
            if(attributes==INVALID_FILE_ATTRIBUTES) {
                const auto error=GetLastError();
                if(error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND)return {};
                throw std::runtime_error("Cannot inspect a filter transaction file");
            }
            if(attributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))
                throw std::runtime_error("Filter deletion cannot change directories or reparse points");
            return ReadFile(path);
        };
        struct Change {std::filesystem::path path;std::optional<std::string> before,after;};
        std::vector<Change> changes;
        std::filesystem::path backup;
        bool deletingActive{};
        std::string nextActive;
        try {
            if(FileName(name)!=name || FileName(replacement)!=replacement
                || TypeNameKey(name)==TypeNameKey(replacement))
                throw DeleteFailure("CLFDeleteUnavailable","Invalid saved filter or replacement name");
            const auto original=read(folder/Utf8Path(name));
            if(!original)throw DeleteFailure("CLFDeleteUnavailable","The saved filter no longer exists");
            if(*original!=expected)throw DeleteFailure("CLFDeleteChanged","The saved filter changed after it was loaded");
            const auto next=read(folder/Utf8Path(replacement));
            if(!next || *next!=replacementSource)
                throw DeleteFailure("CLFDeleteChanged","The prepared replacement changed before deletion");
            deletingActive=TypeNameKey(active)==TypeNameKey(name);
            nextActive=deletingActive?replacement:active;
            changes.push_back({folder/Utf8Path(name),original,{}});
            if(!mirror.empty()) {
                const auto path=mirror/L"Loot Filters"/Utf8Path(name);
                if(auto old=read(path))changes.push_back({path,std::move(old),{}});
            }
            if(deletingActive) {
                if(!mirror.empty()) {
                    const auto path=mirror/settings.filename();
                    changes.push_back({path,read(path),SettingsText(replacement,path)});
                }
                changes.push_back({settings,read(settings),SettingsText(replacement,settings)});
            }
            FILETIME now{};GetSystemTimeAsFileTime(&now);
            static std::atomic_uint64_t sequence{};
            const auto stamp=std::to_string((std::uint64_t(now.dwHighDateTime)<<32)|now.dwLowDateTime);
            backup=backups/Utf8Path("deleted-"+stamp+"-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(++sequence));
            std::filesystem::create_directories(backups);
            if(!std::filesystem::create_directory(backup))throw std::runtime_error("Deletion backup directory already exists");
            std::string manifest="backup\toriginal\n";
            for(std::size_t i=0;i<changes.size();++i)if(changes[i].before) {
                const auto filename=std::to_wstring(i)+L"-"+changes[i].path.filename().wstring()+L".bak";
                AtomicWrite(backup/filename,*changes[i].before);
                const auto a=std::filesystem::path(filename).u8string(),b=changes[i].path.u8string();
                manifest+=std::string(a.begin(),a.end())+'\t'+std::string(b.begin(),b.end())+'\n';
            }
            AtomicWrite(backup/L"RESTORE.tsv",manifest);
        } catch(const DeleteFailure&) {throw;}
        catch(const std::exception& error) {throw DeleteFailure("CLFDeleteFailed",error.what());}
        std::size_t applied{};
        try {
            // Replacement rules were validated by the caller before any write.
            // Recheck their source and all affected files after making backups.
            if(read(folder/Utf8Path(replacement))!=std::optional<std::string>(replacementSource))
                throw DeleteFailure("CLFDeleteChanged","Replacement changed while its transaction was prepared");
            for(const auto& change:changes) {
                if(read(change.path)!=change.before)
                    throw DeleteFailure("CLFDeleteChanged","Filter transaction file changed while preparing deletion");
            }
            for(const auto& change:changes) {
                if(read(change.path)!=change.before)throw DeleteFailure("CLFDeleteChanged","Filter transaction file changed before its operation");
                if(change.after)AtomicWrite(change.path,*change.after);
                else if(!std::filesystem::remove(change.path))throw std::runtime_error("The filter could not be removed");
                ++applied;
            }
        } catch(const std::exception& error) {
            bool restored=true;
            for(std::size_t i=applied;i>0;--i) {
                const auto& change=changes[i-1];
                try {
                    if(change.before)AtomicWrite(change.path,*change.before);
                    else if(std::filesystem::exists(change.path))std::filesystem::remove(change.path);
                } catch(...) {restored=false;}
            }
            const auto raw=backup.u8string();
            const auto detail=std::string(error.what())+"; backup: "+std::string(raw.begin(),raw.end());
            if(!restored)throw DeleteFailure("CLFDeleteRollback",detail);
            if(const auto* failure=dynamic_cast<const DeleteFailure*>(&error))throw DeleteFailure(failure->key,detail);
            throw DeleteFailure("CLFDeleteFailed",detail);
        }
        if(deletingActive)active.swap(nextActive);
        return backup;
    }
    template<class Validate>
    std::string Initialize(std::string_view defaultFilter, Validate validate) {
        std::string old;
        if(std::filesystem::exists(settings)) old=ReadFile(settings);
        const auto selected=Selection(old);
        active=selected.first;const bool complete=selected.second;
        if(complete) {
            if(active.empty() || FileName(active)!=active) throw std::runtime_error("Invalid active_filter filename");
            return ReadFile(folder/Utf8Path(active));
        }
        // Prefer the supplied full filter on a clean ZIP install. A DLL-only
        // installation uses the embedded approved Balanced preset below.
        const auto preset="01 Balanced Highlights.toml";
        if(old.empty() && std::filesystem::is_regular_file(folder/preset)) {
            auto source=ReadFile(folder/preset);validate(source);Save(preset,source);return source;
        }
        std::string source=old.empty()?std::string(defaultFilter):old;
        validate(source);
        // Retry a partial first-run migration without overwriting a user's file.
        std::string name="Default.toml";
        for(unsigned i=1;std::filesystem::exists(folder/Utf8Path(name));++i) {
            if(ReadFile(folder/Utf8Path(name))==source) break;
            name="Imported-"+std::to_string(i)+".toml";
        }
        Save(name,source);
        return source;
    }
    std::vector<std::string> List() const {
        std::vector<std::string> result;
        if(std::filesystem::is_directory(folder)) for(const auto& entry:std::filesystem::directory_iterator(folder)) {
            if(!entry.is_regular_file())continue;
            const auto raw=entry.path().filename().u8string();
            std::string name(raw.begin(),raw.end());
            if(ValidFileName(name) && FileName(name)==name) result.push_back(std::move(name));
        }
        std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return TypeNameKey(a)<TypeNameKey(b);});
        return result;
    }
};
}
