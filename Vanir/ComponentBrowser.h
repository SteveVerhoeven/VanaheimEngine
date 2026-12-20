#pragma once
#include "ComponentRegistry.h"
#include <algorithm>
#include <functional>
#include <string_view>

namespace ComponentBrowser {
struct Entry {
    const char* key;
    const char* name;
    const char* category;
    std::function<bool(GameObject&)> available,add;
    std::function<void(GameObject&)> rollback;

    bool Matches(std::string_view query) const {
        auto equal=[](char a,char b){
            auto lower=[](char c){return c>='A' && c<='Z'?c-'A'+'a':int(c);};
            return lower(a)==lower(b);
        };
        while(!query.empty()){
            const auto term=query.substr(0,query.find(' '));
            auto contains=[&](std::string_view text){
                return std::search(text.begin(),text.end(),term.begin(),term.end(),equal)!=text.end();
            };
            if(!term.empty() && !contains(name) && !contains(category) && !contains(key))return false;
            if(term.size()==query.size())break;
            query.remove_prefix(term.size()+1);
        }
        return true;
    }

    bool Attach(const std::vector<GameObject*>& objects) const {
        std::vector<GameObject*> changed;
        changed.reserve(objects.size());
        try{
            for(auto* obj:objects)if(available(*obj) && add(*obj))changed.push_back(obj);
        }catch(...){
            for(auto* obj:changed)rollback(*obj);
            throw;
        }
        return !changed.empty();
    }
};

inline const std::vector<Entry>& Catalog(){
    static const auto entries=[](){
        std::vector<Entry> list;
        for(const auto& item:Components::registry){
            const auto kind=item.kind;
            list.push_back({item.key,item.name,item.category,
                [kind](GameObject& o){return Components::Available(o,kind);},
                [kind](GameObject& o){return Components::Add(o,kind);},
                [kind](GameObject& o){
                    if(kind==Components::Kind::Camera)o.RemoveComponent<CameraComponent>();
                    else o.RemoveComponent<LightComponent>();
                }});
        }
        Components::Visit([&](const auto& schema){
            list.push_back({schema.key,schema.name,schema.category,
                [&schema](GameObject& o){return schema.Available(o);},
                [&schema](GameObject& o){return schema.Add(o);},
                [&schema](GameObject& o){schema.Remove(o);}});
        });
        std::sort(list.begin(),list.end(),[](const Entry& a,const Entry& b){
            const int group=std::string_view(a.category).compare(b.category);
            return group?group<0:std::string_view(a.name)<b.name;
        });
        return list;
    }();
    return entries;
}
}
