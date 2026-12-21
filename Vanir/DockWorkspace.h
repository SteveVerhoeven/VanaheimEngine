#pragma once
#include "imgui.h"
#include "imgui_internal.h"

// ImGui normally keeps sidebars at a fixed pixel width when the central node
// resizes. Scale the saved split references once, before DockSpace overwrites
// the previous root extent. Keep the tree, tab order and selected windows.
namespace DockWorkspace {
    inline void ScaleChildren(ImGuiDockNode& parent,ImVec2 scale){
        for(auto* child:parent.ChildNodes){
            if(!child)continue;
            for(int axis=0;axis<2;++axis)
                if(child->SizeRef[axis]>0)
                    child->SizeRef[axis]=ImMax(1.f,child->SizeRef[axis]*scale[axis]);
            ScaleChildren(*child,scale);
        }
    }

    inline void Fit(ImGuiID id,ImVec2 room){
        auto* root=ImGui::DockBuilderGetNode(id);
        if(!root || !root->IsSplitNode() || root->Size.x<1 || root->Size.y<1 ||
           room.x<1 || room.y<1)return;
        if(root->Size.x==room.x && root->Size.y==room.y)return;
        ScaleChildren(*root,{room.x/root->Size.x,room.y/root->Size.y});
        ImGui::MarkIniSettingsDirty();
    }
}
