#pragma once
#include "AssetLinks.h"
#include <stdexcept>
#include <vector>
#include <algorithm>
#include <cctype>
#include <objbase.h>
#pragma comment(lib,"ole32.lib")

namespace AssetLinks {
inline const char* IndexFile(){return "Recovery/asset-index.txt";}
inline std::string Fold(std::string text){
    for(auto& c:text)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}
inline std::string ProjectId(){
    GUID guid{};
    if(FAILED(CoCreateGuid(&guid)))throw std::runtime_error("Cannot create asset project ID");
    std::ostringstream stream;
    for(auto byte:guid.Data4)stream<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(byte);
    stream<<std::hex<<std::setw(8)<<std::setfill('0')<<guid.Data1<<std::setw(4)<<guid.Data2<<std::setw(4)<<guid.Data3;
    return stream.str();
}
struct Entry {unsigned long long id=0;bool star=false;std::string collection;};
struct Index {
    std::string project;
    unsigned long long last=0;
    std::map<std::string,Entry> entries;
    std::map<unsigned long long,std::string> paths;

    // Vanir1 readers stop after the counted entries. The optional trailer prevents
    // unrelated portable projects from interpreting each other's numeric IDs.
    bool Read(std::istream& in){
        std::string signature,key;
        size_t count=0;
        if(!(in>>signature>>last>>count) || signature!="Vanir1" || count>=1000000 ||
           last>=0x7fffffffffffffffULL)return false;
        for(size_t i=0;i<count;++i){
            Entry e;
            if(!(in>>e.id>>e.star>>std::quoted(e.collection)>>std::quoted(key)) ||
                !e.id || e.id>last || key.empty() || key.find(':')!=std::string::npos ||
                Key(fs::path("../Game/Assets")/key).generic_string()!=key ||
                !paths.emplace(e.id,key).second || !entries.emplace(key,e).second)return false;
        }
        in>>std::ws;
        if(in.eof())return true;
        if(!(in>>signature>>project) || signature!="Project1" || project.size()!=32 ||
           project.find_first_not_of("0123456789abcdef")!=std::string::npos)return false;
        in>>std::ws;
        return in.eof();
    }
    std::vector<std::string> ReferencesIn(const fs::path& document,const std::string& bytes,
                                           const fs::path& target) const;
    void Load(){
        *this=Index{};
        if(fs::exists(std::string(IndexFile())+".move"))
            throw std::runtime_error("Asset move pending recovery");
        std::ifstream in(IndexFile());
        if(!in && !fs::exists(IndexFile()))return;
        if(!in || !Read(in))throw std::runtime_error("Invalid asset index. Restore its backup.");
    }
    std::string Token(const fs::path& path) const {
        if(project.empty() || path.empty())return {};
        const auto key=Key(path).generic_string();
        auto it=entries.find(key);
        if(it==entries.end() && !key.empty()){
            const auto folded=Fold(key);
            it=std::find_if(entries.begin(),entries.end(),[&](const auto& pair){return Fold(pair.first)==folded;});
        }
        return it==entries.end()?std::string():project+"/"+std::to_string(it->second.id);
    }
    // A missing file with a known ID must never fall back to a reused filename.
    std::string Lookup(const std::string& token,const std::string& fallback) const {
        if(token.empty() || project.empty() || token.compare(0,project.size()+1,project+"/")!=0)
            return fallback;
        auto number=token.substr(project.size()+1);
        if(number.empty() || number.find_first_not_of("0123456789")!=std::string::npos)
            throw std::runtime_error("Invalid asset identity");
        auto match=paths.find(std::stoull(number));
        if(match==paths.end())throw std::runtime_error("Missing asset ID in project index");
        return (fs::path("../Game/Assets")/match->second).generic_string();
    }
};
}
