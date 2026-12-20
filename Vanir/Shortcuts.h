#pragma once
#include "ShortcutMap.h"
#include "imgui.h"

// Match one physical press, including the exact modifier set. Keep navigation,
// text input and modal interaction separate from editor commands.
namespace Shortcuts {
inline Map bindings;
inline bool open=false;
inline int capture=-1,blocked=-1;
inline std::string message;
inline const char* Key(Action a){return bindings.keys[a].c_str();}
inline std::string Label(const char* label,Action a){return std::string(label)+"  "+Key(a);}
inline std::string Chord(){
    const auto& io=ImGui::GetIO();
    if(io.KeySuper || io.KeyAlt)return {};
    std::string prefix=io.KeyCtrl?"Ctrl+":"";
    if(io.KeyShift)prefix+="Shift+";
    for(int i=0;i<26;i++)if(ImGui::IsKeyPressed(ImGuiKey_A+i,false))return prefix+char('A'+i);
    for(int i=0;i<10;i++)if(ImGui::IsKeyPressed(ImGuiKey_0+i,false))return prefix+char('0'+i);
    for(int i=0;i<12;i++)if(ImGui::IsKeyPressed(ImGuiKey_F1+i,false))return prefix+"F"+std::to_string(i+1);
    if(ImGui::IsKeyPressed(ImGuiKey_Delete,false))return prefix+"Delete";
    return {};
}
inline std::string pressed;
inline void Poll(){
    pressed.clear();
    if(capture>=0 || ImGui::GetIO().WantTextInput || ImGui::IsAnyItemActive() ||
       ImGui::IsMouseDown(0) || ImGui::IsMouseDown(1) ||
       ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId|ImGuiPopupFlags_AnyPopupLevel))return;
    pressed=Chord();
}
inline bool Hit(Action a){return pressed==bindings.keys[a];}
inline void BeginCapture(int index){
    capture=index;
    message="Press a key with optional Ctrl or Shift. Esc cancels.";
}
template<class Save> void Draw(Save save){
    if(!open){capture=-1;return;}
    ImGui::SetNextWindowSize({410,398},ImGuiCond_FirstUseEver);
    if(ImGui::Begin("Keyboard shortcuts",&open)){
        if(capture>=0){
            blocked=ImGui::GetFrameCount();
            const auto chord=Chord();
            if(ImGui::IsKeyPressed(ImGuiKey_Escape,false)){
                capture=-1;message="Binding unchanged.";
            }else if(!chord.empty()){
                Map next=bindings;
                if(next.Bind(capture,chord,message)){
                    if(save(next))bindings=next;
                    else message="Cannot write shortcut settings. Binding unchanged.";
                }
                capture=-1;
            }
        }
        if(ImGui::SmallButton("Restore defaults")){
            capture=-1;
            Map defaults;
            if(save(defaults)){bindings=defaults;message="Default bindings restored.";}
            else message="Cannot save defaults.";
        }
        ImGui::SameLine();
        ImGui::TextDisabled("F8 reserved for profiler");
        ImGui::TextWrapped("%s",message.empty()?"Click a binding to change it.":message.c_str());
        ImGui::Separator();
        ImGui::BeginChild("##bindings",{0,0});
        for(int i=0;i<Count;i++){
            ImGui::PushID(i);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(commands[i].title);
            ImGui::SameLine(172);
            if(ImGui::Button(capture==i?"Press keys...":bindings.keys[i].c_str(),{-1,0}))BeginCapture(i);
            ImGui::PopID();
        }
        ImGui::EndChild();
    }
    ImGui::End();
    if(!open)capture=-1;
}
}
