#pragma once
#include "imgui.h"
#include "imgui_internal.h"
#include <string>
#include <vector>

namespace SceneTabs {
    struct Label {
        unsigned id;
        std::string name,path;
        bool dirty;
    };
    struct Action {
        int select=-1,close=-1;
        bool create=false;
    };

    // Defer all mutations until EndTabBar. The persistent ID survives Save As,
    // a duplicate basename and removal of an earlier tab.
    inline Action Draw(const std::vector<Label>& labels,int current,bool focus){
        Action action;
        if(!ImGui::BeginTabBar("##documents",ImGuiTabBarFlags_FittingPolicyScroll |
                ImGuiTabBarFlags_TabListPopupButton))return action;
        // Queue focus before ImGui lays out the first item, so restoring a
        // background tab after Cancel never highlights the discarded target.
        if(focus && current>=0 && current<static_cast<int>(labels.size())){
            const auto key="###document-"+std::to_string(labels[current].id);
            auto* bar=GImGui->CurrentTabBar;
            const auto id=ImGui::GetID(key.c_str());
            if(ImGui::TabBarFindTabByID(bar,id))bar->NextSelectedTabId=id;
        }
        for(int i=0;i<static_cast<int>(labels.size());++i){
            const auto& item=labels[i];
            auto caption=item.name;
            for(auto& c:caption)if(c=='#')c='_';
            caption+="###document-"+std::to_string(item.id);
            bool open=true;
            ImGuiTabItemFlags flags=item.dirty?ImGuiTabItemFlags_UnsavedDocument:0;
            if(focus && i==current)flags|=ImGuiTabItemFlags_SetSelected;
            if(ImGui::BeginTabItem(caption.c_str(),&open,flags)){
                if(!focus && i!=current)action.select=i;
                ImGui::EndTabItem();
            }
            if(ImGui::IsItemHovered() && !item.path.empty())ImGui::SetTooltip("%s",item.path.c_str());
            if(!open)action.close=i;
        }
        action.create=ImGui::TabItemButton("+",ImGuiTabItemFlags_Trailing);
        if(ImGui::IsItemHovered())ImGui::SetTooltip("New scene");
        ImGui::EndTabBar();
        return action;
    }
}
