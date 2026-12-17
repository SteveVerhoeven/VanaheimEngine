#pragma once
#include <filesystem>
#include <map>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>

// Project-relative redirects keep older scenes usable after a local asset move.
// A file explicitly recreated at the old location takes precedence.
namespace AssetLinks {
namespace fs=std::filesystem;
inline const char* Database(){return "Recovery/asset-links.txt";}
inline std::mutex guard;
inline fs::path Key(const fs::path& path){
    const auto root=fs::absolute("../Game/Assets").lexically_normal();
    auto key=fs::absolute(path).lexically_normal().lexically_relative(root);
    if(key.empty() || key.is_absolute() || *key.begin()=="..")return {};
    return key;
}
inline std::map<std::string,std::string> Read(){
    std::ifstream in(Database());
    std::map<std::string,std::string> links;
    std::string a,b;
    while(in>>std::quoted(a)>>std::quoted(b))links[a]=b;
    return links;
}
inline std::string Resolve(const std::string& path){
    if(path.empty())return path;
    std::error_code ec;
    if(fs::is_regular_file(path,ec))return path;
    try{
        std::lock_guard<std::mutex> lock(guard);
        auto key=Key(path).generic_string();
        if(key.empty())return path;
        auto map=Read();
        for(size_t i=0;i<map.size();i++){
            auto it=map.find(key);if(it==map.end())break;
            key=it->second;
            auto next=fs::path("../Game/Assets")/key;
            if(Key(next).empty())break;
            if(fs::is_regular_file(next,ec))return next.generic_string();
        }
    }catch(const std::exception&){}
    return path;
}
inline bool Move(const fs::path& source,const fs::path& target){
    std::lock_guard<std::mutex> lock(guard);
    auto a=Key(source),b=Key(target);
    if(a.empty() || b.empty() || source.extension()!=target.extension() ||
       !fs::is_regular_file(source) || fs::exists(target) || fs::is_symlink(source))return false;
    auto root=fs::canonical("../Game/Assets");
    for(auto& path:{source,target}){
        auto rel=fs::canonical(path.parent_path()).lexically_relative(root);
        if(rel.empty() || *rel.begin()==".." || rel.is_absolute())return false;
    }
    auto map=Read();
    auto old=a.generic_string(),now=b.generic_string();
    for(auto& link:map)if(link.second==old)link.second=now;
    map.erase(now);map[old]=now;
    std::string tmp=std::string(Database())+".writing";
    std::ofstream out(tmp,std::ios::trunc);
    for(auto& link:map)out<<std::quoted(link.first)<<' '<<std::quoted(link.second)<<'\n';
    out.close();
    if(!out.good())return false;
    if(!MoveFileExW(source.c_str(),target.c_str(),MOVEFILE_WRITE_THROUGH))return false;
    if(MoveFileExA(tmp.c_str(),Database(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    MoveFileExW(target.c_str(),source.c_str(),MOVEFILE_WRITE_THROUGH);
    return false;
}
}