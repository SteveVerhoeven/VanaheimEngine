#pragma once
#include "AssetLinks.h"
#include <algorithm>
#include <cctype>
#include <set>
#include <vector>

// IDs are local to the portable project. Keep missing entries to allow relinking.
// The directory change handle collapses bursts into one refresh on the UI thread.
class AssetCatalog final {
    using Path=std::filesystem::path;
    struct Entry { unsigned long long id=0;bool star=false;std::string collection; };
    std::map<std::string,Entry> entries;
    unsigned long long last=0;
    HANDLE watch=INVALID_HANDLE_VALUE;
    std::string file;
    bool writable=false,dirty=false;
    static std::string Key(const Path& p){return AssetLinks::Key(p).generic_string();}
    static std::string Fold(std::string s){
        for(auto& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }
public:
    std::string warning;
    AssetCatalog()=default;
    AssetCatalog(const AssetCatalog&)=delete;
    AssetCatalog& operator=(const AssetCatalog&)=delete;
    ~AssetCatalog(){if(watch!=INVALID_HANDLE_VALUE)FindCloseChangeNotification(watch);}
    void Start(const std::string& path,bool allow){
        file=path;writable=allow;
        std::ifstream input(path);
        if(input){
            std::string signature,key;
            size_t count=0;
            std::set<unsigned long long> used;
            bool valid=bool(input>>signature>>last>>count) && signature=="Vanir1" && count<1000000 && last<0x7fffffffffffffffULL;
            for(size_t i=0;valid && i<count;++i){
                Entry entry;
                valid=bool(input>>entry.id>>entry.star>>std::quoted(entry.collection)>>std::quoted(key))
                    && entry.id && entry.id<=last && used.insert(entry.id).second && entries.emplace(key,entry).second;
            }
            if(!valid){entries.clear();writable=false;warning="Asset index damaged. Preserved original in Recovery.";}
        }else if(GetFileAttributesA(path.c_str())!=INVALID_FILE_ATTRIBUTES)writable=false;
        if(!writable && warning.empty())warning="Catalog is read only in this session.";
        watch=FindFirstChangeNotificationW(L"../Game/Assets",TRUE,FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_LAST_WRITE);
    }
    bool Changed(){
        if(watch==INVALID_HANDLE_VALUE || WaitForSingleObject(watch,0)!=WAIT_OBJECT_0)return false;
        FindNextChangeNotification(watch);return true;
    }
    void Flush(){
        if(!dirty || !writable)return;
        auto temp=file+".writing";
        std::ofstream out(temp,std::ios::trunc);
        out<<"Vanir1 "<<last<<" "<<entries.size()<<'\n';
        for(const auto& item:entries){
            const auto& e=item.second;
            out<<e.id<<" "<<e.star<<" "<<std::quoted(e.collection)<<" "<<std::quoted(item.first)<<'\n';
        }
        out.close();
        if(out.good() && MoveFileExA(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            dirty=false;warning.clear();
        }else warning="Could not save asset index.";
    }
    unsigned long long Track(const Path& path){
        const auto key=Key(path);
        if(key.empty())return 0;
        auto& e=entries[key];
        if(!e.id){e.id=++last;dirty=true;}
        return e.id;
    }
    void Discover(){
        namespace fs=std::filesystem;
        try{
            for(auto& item:fs::recursive_directory_iterator("../Game/Assets",fs::directory_options::skip_permission_denied))
                if(!item.is_symlink() && item.is_regular_file())Track(item.path());
            Flush();
        }catch(const std::exception&){warning="Asset scan incomplete. Check permissions.";}
    }
    bool Star(const Path& p)const{
        auto i=entries.find(Key(p));return i!=entries.end() && i->second.star;
    }
    std::string Collection(const Path& p)const{
        auto i=entries.find(Key(p));return i==entries.end()?"":i->second.collection;
    }
    void Tag(const Path& p,bool star,const std::string& tag){
        if(!writable || !Track(p))return;
        auto& e=entries.at(Key(p));e.star=star;e.collection=tag;dirty=true;Flush();
    }
    void Moved(const Path& a,const Path& b){
        const auto from=Key(a),to=Key(b);
        auto it=entries.find(from);
        if(it==entries.end() || from==to || to.empty())return;
        entries[to]=it->second;entries.erase(it);dirty=true;Flush();
    }
    // A conservative filename search for external manifests and saved scene files.
    // Keep the scan bounded and flag uncertainty instead of reporting no references.
    static std::vector<std::string> References(const Path& path){
        namespace fs=std::filesystem;
        std::vector<std::string> result;
        try{
            const auto name=Fold(path.filename().string());
            std::uintmax_t budget=32u*1024u*1024u;
            for(auto& item:fs::recursive_directory_iterator("../Game/Assets")){
                if(item.is_symlink() || !item.is_regular_file() || item.path()==path)continue;
                auto ext=Fold(item.path().extension().string());
                if(ext!=".vanaheim" && ext!=".prefab" && ext!=".gltf" && ext!=".mtl" && ext!=".obj")continue;
                auto size=item.file_size();
                if(size>budget){result.emplace_back("Scan limit reached. References unknown.");break;}
                budget-=size;
                std::ifstream in(item.path(),std::ios::binary);
                std::string data(static_cast<size_t>(size),' ');
                if(!in.read(data.data(),static_cast<std::streamsize>(size))){result.emplace_back("Unreadable manifest");break;}
                if(Fold(std::move(data)).find(name)!=std::string::npos)result.push_back(Key(item.path()));
            }
        }catch(const std::exception&){result.emplace_back("Incomplete scan");}
        return result;
    }
};
