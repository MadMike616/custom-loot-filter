#pragma once
#include "drop_sound_spec.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <filesystem>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>

namespace CustomLootFilter::DropSounds {
// Dedicated waveOut voices never interrupt another plugin's PlaySound stream.
// CALLBACK_NULL keeps callbacks out of an unloading plugin.
struct Audio { WAVEFORMATEX format{}; std::vector<char> pcm; };
inline constexpr std::size_t MaxBytes=2*1024*1024;
inline std::shared_ptr<Audio> Decode(std::span<const unsigned char> bytes) {
    const auto word=[&](std::size_t p){return unsigned(bytes[p])|(unsigned(bytes[p+1])<<8);};
    const auto dword=[&](std::size_t p){return std::uint32_t(word(p))|(std::uint32_t(word(p+2))<<16);};
    const auto tag=[&](std::size_t p,std::string_view text){return p+text.size()<=bytes.size() && std::equal(text.begin(),text.end(),bytes.begin()+p);};
    if(bytes.size()<44 || bytes.size()>MaxBytes || !tag(0,"RIFF") || !tag(8,"WAVE") || dword(4)!=bytes.size()-8)return {};
    auto result=std::make_shared<Audio>();bool fmt=false,data=false;
    for(std::size_t p=12;p<bytes.size();) {
        if(bytes.size()-p<8)return {};
        // RIFF chunk identifiers are FourCCs, never PCM bytes interpreted as
        // an arbitrary run of empty chunks after a damaged data length.
        for(std::size_t c=p;c<p+4;++c)if(bytes[c]<32 || bytes[c]>126)return {};
        const auto size=std::size_t(dword(p+4));const auto start=p+8;
        if(size>bytes.size()-start)return {};
        if(tag(p,"fmt ")) {
            if(fmt || size<16)return {};fmt=true;
            auto& f=result->format;
            f.wFormatTag=static_cast<WORD>(word(start));f.nChannels=static_cast<WORD>(word(start+2));
            f.nSamplesPerSec=dword(start+4);f.nAvgBytesPerSec=dword(start+8);
            f.nBlockAlign=static_cast<WORD>(word(start+12));f.wBitsPerSample=static_cast<WORD>(word(start+14));
            if(f.wFormatTag!=WAVE_FORMAT_PCM || (f.nChannels!=1 && f.nChannels!=2) || f.wBitsPerSample!=16
                || (f.nSamplesPerSec!=44100 && f.nSamplesPerSec!=48000) || f.nBlockAlign!=f.nChannels*2
                || f.nAvgBytesPerSec!=f.nSamplesPerSec*f.nBlockAlign)return {};
        } else if(tag(p,"data")) {
            if(data || !size)return {};data=true;
            result->pcm.assign(reinterpret_cast<const char*>(bytes.data()+start),reinterpret_cast<const char*>(bytes.data()+start+size));
        }
        p=start+size+(size&1);if(p>bytes.size())return {};
    }
    if(!fmt || !data || result->pcm.size()%result->format.nBlockAlign || result->pcm.size()>result->format.nAvgBytesPerSec*10ull)return {};
    return result;
}
inline std::filesystem::path Root;
inline void (*Warn)(const char*) noexcept{};
inline std::vector<std::string> Warned;
inline void Warning(const std::string& id) {
    if(std::find(Warned.begin(),Warned.end(),id)!=Warned.end())return;
    if(Warned.size()<128)Warned.push_back(id);else return;
    if(Warn)Warn(("Custom Loot Filter could not play sound '"+id+"'. Use a valid 16-bit PCM WAV (mono/stereo, 44.1/48 kHz, at most 10 seconds and 2 MiB).").c_str());
}
inline bool PlainPath(const std::filesystem::path& path,bool directory) {
    const auto attr=GetFileAttributesW(path.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES && !(attr&FILE_ATTRIBUTE_REPARSE_POINT) && bool(attr&FILE_ATTRIBUTE_DIRECTORY)==directory;
}
inline std::shared_ptr<Audio> Load(const std::string& id) {
    if(!ValidSpec(id))return {};
    for(const auto& item:Builtins)if(item.id==id) {
        HMODULE module{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Load),&module))return {};
        const auto resource=FindResourceW(module,MAKEINTRESOURCEW(item.resource),MAKEINTRESOURCEW(10));
        if(!resource)return {};
        const auto size=SizeofResource(module,resource);const auto loaded=LoadResource(module,resource);
        const auto bytes=static_cast<const unsigned char*>(LockResource(loaded));
        return bytes?Decode({bytes,size}):nullptr;
    }
    if(Root.empty() || !PlainPath(Root.parent_path(),true) || !PlainPath(Root,true))return {};
    const auto name=id.substr(5);const auto path=Root/std::filesystem::path(std::u8string(name.begin(),name.end()));
    if(!PlainPath(path,false))return {};
    const auto file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(file==INVALID_HANDLE_VALUE)return {};
    std::shared_ptr<Audio> result;
    try {
        BY_HANDLE_FILE_INFORMATION info{};LARGE_INTEGER size{};
        if(GetFileInformationByHandle(file,&info) && !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)
            && GetFileSizeEx(file,&size) && size.QuadPart>0 && size.QuadPart<=MaxBytes) {
            std::vector<unsigned char> bytes(static_cast<std::size_t>(size.QuadPart));DWORD count{};
            if(ReadFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&count,nullptr) && count==bytes.size())result=Decode(bytes);
        }
    } catch(...) {CloseHandle(file);throw;}
    CloseHandle(file);return result;
}
struct Choice { std::string id,title; bool available{true}; };
inline std::vector<Choice> CustomChoices() {
    std::vector<Choice> result;
    if(Root.empty() || !PlainPath(Root.parent_path(),true) || !PlainPath(Root,true))return result;
    std::error_code error;
    for(std::filesystem::directory_iterator it(Root,error),end;!error && it!=end;it.increment(error)) {
        const auto utf8=it->path().filename().u8string();const std::string name(utf8.begin(),utf8.end());
        if(ValidSpec("file:"+name) && PlainPath(it->path(),false))result.push_back({"file:"+name,name});
        if(result.size()==256)break;
    }
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return _stricmp(a.title.c_str(),b.title.c_str())<0;});
    return result;
}
struct Api {
    decltype(&waveOutOpen) open=waveOutOpen;decltype(&waveOutPrepareHeader) prepare=waveOutPrepareHeader;
    decltype(&waveOutWrite) write=waveOutWrite;decltype(&waveOutReset) reset=waveOutReset;
    decltype(&waveOutUnprepareHeader) unprepare=waveOutUnprepareHeader;decltype(&waveOutClose) close=waveOutClose;
};
inline Api Backend;
struct Voice { HWAVEOUT handle{};WAVEHDR header{};std::shared_ptr<Audio> audio;std::string id;std::size_t priority{};bool prepared{}; };
inline std::array<std::unique_ptr<Voice>,4> Voices;
inline std::mutex Mutex;
inline std::atomic_uint MasterVolume{100};
inline unsigned Volume() noexcept {return MasterVolume.load();}
// Gain is applied to an owned copy, never to the shared cache or queued PCM.
// Both stereo channels use the same gain; the Windows mixer is untouched.
inline std::shared_ptr<Audio> WithGain(const std::shared_ptr<Audio>& original,unsigned percent) {
    percent=std::min(percent,100u);
    if(percent==100)return original;
    auto scaled=std::make_shared<Audio>(*original);
    for(std::size_t i=0;i+1<scaled->pcm.size();i+=2) {
        const auto bits=static_cast<std::uint16_t>(static_cast<unsigned char>(original->pcm[i])
            | (static_cast<unsigned char>(original->pcm[i+1])<<8));
        const auto sample=std::bit_cast<std::int16_t>(bits);
        const auto value=static_cast<std::uint16_t>(static_cast<std::int16_t>(std::int32_t(sample)*static_cast<int>(percent)/100));
        scaled->pcm[i]=static_cast<char>(value&255);scaled->pcm[i+1]=static_cast<char>(value>>8);
    }
    return scaled;
}
struct Cached { std::string id;std::shared_ptr<Audio> audio; };
inline std::vector<Cached> Cache;
inline bool Release(std::unique_ptr<Voice>& voice,bool stop) noexcept {
    if(!voice)return true;
    if(stop && Backend.reset(voice->handle)!=MMSYSERR_NOERROR)return false;
    if(voice->prepared && Backend.unprepare(voice->handle,&voice->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR)return false;
    voice->prepared=false;
    if(Backend.close(voice->handle)!=MMSYSERR_NOERROR)return false;
    voice.reset();return true;
}
inline void Stop(bool all=true) noexcept {
    std::lock_guard lock(Mutex);
    for(std::size_t i=all?0:3;i<Voices.size();++i)(void)Release(Voices[i],true);
}
inline void SetVolume(unsigned percent) noexcept {
    std::lock_guard lock(Mutex);
    percent=std::min(percent,100u);
    if(MasterVolume.exchange(percent)==percent)return;
    for(auto& voice:Voices)(void)Release(voice,true);
}
inline void Refresh() {Stop(false);std::lock_guard lock(Mutex);Cache.clear();Warned.clear();}
inline bool Play(const std::string& id,std::size_t priority,bool preview=false,unsigned previewVolume=101) noexcept {
    try {
        std::lock_guard lock(Mutex);
        const auto volume=preview && previewVolume<=100?previewVolume:Volume();
        if(!volume) {if(preview)(void)Release(Voices[3],true);return true;}
        for(auto& voice:Voices)if(voice && (voice->header.dwFlags&WHDR_DONE))(void)Release(voice,false);
        std::size_t slot=3;
        if(preview) {if(!Release(Voices[3],true))return false;}
        else {
            for(std::size_t i=0;i<3;++i)if(Voices[i] && Voices[i]->id==id)return true;
            slot=0;while(slot<3 && Voices[slot])++slot;
            if(slot==3) {
                slot=0;for(std::size_t i=1;i<3;++i)if(Voices[i]->priority>Voices[slot]->priority)slot=i;
                if(Voices[slot]->priority<=priority)return true;
                if(!Release(Voices[slot],true))return false;
            }
        }
        std::shared_ptr<Audio> audio;bool cachedResult=false;
        for(const auto& cached:Cache)if(cached.id==id) {audio=cached.audio;cachedResult=true;break;}
        if(!cachedResult) {
            audio=Load(id);
            if(Cache.size()>=8)Cache.erase(Cache.begin());Cache.push_back({id,audio});
        }
        if(!audio){Warning(id);return false;}
        auto voice=std::make_unique<Voice>();voice->audio=WithGain(audio,volume);voice->id=id;voice->priority=priority;
        if(Backend.open(&voice->handle,WAVE_MAPPER,&voice->audio->format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){Warning(id);return false;}
        voice->header.lpData=voice->audio->pcm.data();voice->header.dwBufferLength=static_cast<DWORD>(voice->audio->pcm.size());
        auto& target=Voices[slot];target=std::move(voice);
        if(Backend.prepare(target->handle,&target->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR) {(void)Release(target,false);Warning(id);return false;}
        target->prepared=true;
        if(Backend.write(target->handle,&target->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR) {(void)Release(target,true);Warning(id);return false;}
        return true;
    } catch(...) {return false;}
}
inline void Shutdown() noexcept {
    Stop();std::lock_guard lock(Mutex);Cache.clear();Warned.clear();
    // On a device-driver failure keep any still-owned WAVEHDR/PCM allocation
    // alive. There are no callbacks into this module and at most four voices.
    for(auto& voice:Voices)if(voice)(void)voice.release();
}
}
