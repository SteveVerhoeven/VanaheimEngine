#pragma once
#include "AssetIndex.h"
#include <set>
#include <algorithm>
#include <cctype>
#include <vector>

// IDs are local to the portable project. Keep missing entries to allow relinking.
// The directory change handle collapses bursts into one refresh on the UI thread.
class AssetCatalog final : private AssetLinks::Index {
    using Path=std::filesystem::path;
    using Index=AssetLinks::Index;
    HANDLE watch=INVALID_HANDLE_VALUE;
    std::string file;
    bool writable=false,dirty=false;
    static std::string Key(const Path& p){return AssetLinks::Key(p).generic_string();}
    bool RecoverMove(){
        namespace fs=std::filesystem;
        const auto journal=file+".move";
        if(!fs::exists(journal))return true;
        if(!writable)return false;
        std::ifstream in(journal);
        std::string a,b;
        if(!(in>>std::quoted(a)>>std::quoted(b)))return false;
        in.close();
        const Path root="../Game/Assets",source=root/a,target=root/b;
        if(a.empty() || b.empty() || Key(source)!=a || Key(target)!=b ||
           source.extension()!=target.extension() || !fs::exists(file+".before") ||
           !fs::exists(file+".links-before"))return false;
        for(const auto& item:{source,target}){
            const auto part=fs::canonical(item.parent_path()).lexically_relative(fs::canonical(root));
            if(part.empty() || part.is_absolute() || *part.begin()==".." || fs::is_symlink(item))return false;
        }
        // Ambiguous paths require manual recovery. Never overwrite an asset.
        if(fs::exists(source)==fs::exists(target))return false;
        if(fs::exists(target) && (!fs::is_regular_file(target) || fs::is_symlink(target) ||
            !MoveFileExW(target.c_str(),source.c_str(),MOVEFILE_WRITE_THROUGH)))return false;
        auto restore=[](const std::string& backup,const std::string& destination){
            const auto temp=destination+".restore";
            return CopyFileA(backup.c_str(),temp.c_str(),FALSE) &&
                MoveFileExA(temp.c_str(),destination.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
        };
        return restore(file+".links-before",AssetLinks::Database()) &&
               restore(file+".before",file) && DeleteFileA(journal.c_str());
    }
    bool PrepareMove(const Path& source,const Path& target){
        const auto journal=file+".move";
        if(!writable || std::filesystem::exists(journal) || std::filesystem::exists(target) ||
            !std::filesystem::is_regular_file(source) || source.extension()!=target.extension() ||
            Key(source).empty() || Key(target).empty() || !entries.count(Key(source)) ||
            entries.count(Key(target)) || !Flush())return false;
        if(!CopyFileA(file.c_str(),(file+".before").c_str(),FALSE))return false;
        if(std::filesystem::exists(AssetLinks::Database())){
            if(!CopyFileA(AssetLinks::Database(),(file+".links-before").c_str(),FALSE))return false;
        }else{
            std::ofstream empty(file+".links-before",std::ios::trunc);
            empty.close();if(!empty.good())return false;
        }
        std::ofstream out(journal+".writing");
        out<<std::quoted(Key(source))<<" "<<std::quoted(Key(target));
        out.close();
        return out.good() && MoveFileExA((journal+".writing").c_str(),journal.c_str(),MOVEFILE_WRITE_THROUGH);
    }
public:
    std::string warning;
    AssetCatalog()=default;
    AssetCatalog(const AssetCatalog&)=delete;
    AssetCatalog& operator=(const AssetCatalog&)=delete;
    ~AssetCatalog(){if(watch!=INVALID_HANDLE_VALUE)FindCloseChangeNotification(watch);}
    void Start(const std::string& path,bool allow){
        file=path;writable=allow;
        try{
            if(!RecoverMove())throw std::runtime_error("Unfinished move. Check the index backups in Recovery.");
            std::ifstream input(path);
            if(input){
                if(!Read(input))throw std::runtime_error("Asset index damaged. Preserved original in Recovery.");
                input.close();
                if(writable && project.empty() && !std::filesystem::exists(file+".v1") &&
                   !CopyFileA(file.c_str(),(file+".v1").c_str(),TRUE))
                    throw std::runtime_error("Cannot back up the old index.");
            }else if(std::filesystem::exists(path))throw std::runtime_error("Cannot read asset index.");
            if(writable && project.empty()){project=AssetLinks::ProjectId();dirty=true;}
        }catch(const std::exception& e){entries.clear();paths.clear();project.clear();writable=false;warning=e.what();}
        if(!writable && warning.empty())warning="Catalog is read only in this session.";
        watch=FindFirstChangeNotificationW(L"../Game/Assets",TRUE,FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_LAST_WRITE);
    }
    bool Changed(){
        if(watch==INVALID_HANDLE_VALUE || WaitForSingleObject(watch,0)!=WAIT_OBJECT_0)return false;
        FindNextChangeNotification(watch);return true;
    }
    bool Flush(){
        if(!dirty || !writable)return writable;
        auto temp=file+".writing";
        std::ofstream out(temp,std::ios::trunc);
        out<<"Vanir1 "<<last<<" "<<entries.size()<<'\n';
        for(const auto& item:entries){
            const auto& e=item.second;
            out<<e.id<<" "<<e.star<<" "<<std::quoted(e.collection)<<" "<<std::quoted(item.first)<<'\n';
        }
        out<<"Project1 "<<project<<'\n';
        out.close();
        if(out.good() && MoveFileExA(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
            dirty=false;warning.clear();return true;
        }
        warning="Could not save asset index.";
        return false;
    }
    unsigned long long Track(const Path& path){
        const auto key=Key(path);
        if(key.empty())return 0;
        auto& e=entries[key];
        if(!e.id){e.id=++last;paths[e.id]=key;dirty=true;}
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
    std::vector<std::string> Missing() const {
        std::vector<std::string> missing;
        for(const auto& item:entries){
            std::error_code ec;
            if(!std::filesystem::exists(Path("../Game/Assets")/item.first,ec) && !ec)
                missing.push_back(item.first);
        }
        return missing;
    }
    // Restore the missing slot by copying a selected source. Its own identity
    // remains intact, including any references in unrelated scenes.
    bool RestoreMissing(const std::string& key,const Path& source){
        namespace fs=std::filesystem;
        if(!writable || !entries.count(key))return false;
        try{
            const auto target=Path("../Game/Assets")/key;
            if(Key(target)!=key || fs::exists(target) || !fs::is_regular_file(source) ||
               AssetLinks::Fold(target.extension().string())!=AssetLinks::Fold(source.extension().string()))return false;
            const auto root=fs::canonical("../Game/Assets");
            auto rel=fs::canonical(target.parent_path()).lexically_relative(root);
            if(rel.empty() || *rel.begin()==".." || rel.is_absolute())return false;
            auto stage=target;stage+=".restore-"+std::to_string(GetCurrentProcessId());
            if(!fs::copy_file(source,stage))return false;
            if(MoveFileExW(stage.c_str(),target.c_str(),MOVEFILE_WRITE_THROUGH))return true;
            fs::remove(stage);
        }catch(const std::exception&){}
        return false;
    }
    bool Move(const Path& source,const Path& target,bool interruptAfterRename=false){
        if(!PrepareMove(source,target))return false;
        const auto a=Key(source),b=Key(target);
        bool published=false;
        try{
            if(AssetLinks::Move(source,target)){
                if(interruptAfterRename)return false; // smoke fixture simulates process loss
                auto entry=entries.extract(a);
                entry.key()=b;
                paths.at(entry.mapped().id)=b;
                entries.insert(std::move(entry));
                dirty=true;
                published=Flush() && DeleteFileA((file+".move").c_str());
            }else if(!std::filesystem::exists(target)){
                DeleteFileA((file+".move").c_str());
                return false;
            }
        }catch(const std::exception&){}
        if(published)return true;
        try{
            if(!RecoverMove())throw std::runtime_error("recovery");
            static_cast<Index&>(*this)=Index{};
            std::ifstream restored(file);
            if(!Read(restored))throw std::runtime_error("index");
            dirty=false;warning="Move failed. Restored the original asset and index.";
        }catch(const std::exception&){
            writable=false;warning="Move needs recovery. Keep the .move and backup files.";
        }
        return false;
    }
    // Typed scene and prefab references plus conservative external manifest matches.
    // Keep the scan bounded and flag uncertainty instead of reporting no references.
    static std::vector<std::string> References(const Path& path){
        namespace fs=std::filesystem;
        std::vector<std::string> result;
        try{
            Index index;
            index.Load();
            const auto name=AssetLinks::Fold(path.filename().string());
            std::uintmax_t budget=32u*1024u*1024u;
            for(auto& item:fs::recursive_directory_iterator("../Game/Assets")){
                if(item.is_symlink()){result.emplace_back("Link skipped. References unknown.");continue;}
                if(!item.is_regular_file() || item.path()==path)continue;
                auto ext=AssetLinks::Fold(item.path().extension().string());
                if(ext!=".vanaheim" && ext!=".prefab" && ext!=".gltf" && ext!=".glb" && ext!=".mtl" && ext!=".obj")continue;
                auto size=item.file_size();
                if(size>budget){result.emplace_back("Scan limit reached. References unknown.");break;}
                budget-=size;
                std::ifstream in(item.path(),std::ios::binary);
                std::string data(static_cast<size_t>(size),' ');
                if(!in.read(data.data(),static_cast<std::streamsize>(size))){result.emplace_back("Unreadable manifest");break;}
                if(ext==".vanaheim" || ext==".prefab"){
                    try{
                        for(auto& row:index.ReferencesIn(item.path(),data,path))
                            result.push_back(Key(item.path())+" / "+row);
                    }catch(const std::exception&){result.push_back(Key(item.path())+" / scan incomplete");}
                }else if(AssetLinks::Fold(std::move(data)).find(name)!=std::string::npos)
                    result.push_back(Key(item.path())+" / possible external reference");
            }
        }catch(const std::exception&){result.emplace_back("Incomplete scan");}
        return result;
    }
};
