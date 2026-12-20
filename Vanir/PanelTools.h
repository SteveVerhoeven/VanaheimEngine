#pragma once
#include "EditorLayout.h"
#include "ControlHelp.h"

namespace PanelTools {
inline bool Fold(const char* label,bool& open){
    ImGui::PushID(label);
    const bool clicked=ImGui::ArrowButton("##fold",open?ImGuiDir_Down:ImGuiDir_Right);
    ControlHelp::Describe(label);
    if(clicked)open=!open;
    ImGui::PopID();
    return open;
}
inline bool Section(const char* label,bool& open){
    if(ImGui::GetCurrentWindow()->SkipItems)return false;
    ImGui::SetNextItemOpen(open,ImGuiCond_Always);
    open=ImGui::CollapsingHeader(label);
    return open;
}
// Only keep a group on the same row if its controls will fit.
inline void ContinueRow(float em){
    if(ImGui::GetItemRectMax().x+ImGui::GetStyle().ItemSpacing.x+em*ImGui::GetFontSize()
        <=ImGui::GetWindowPos().x+ImGui::GetWindowContentRegionMax().x)ImGui::SameLine();
}
}
