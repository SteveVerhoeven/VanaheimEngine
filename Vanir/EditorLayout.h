#pragma once
#include <istream>
#include <ostream>
#include <string>

// Stored after viewport1. Dock geometry and active dock tabs remain in imgui.ini.
struct EditorLayout {
    bool hierarchy=true,transform=true,viewTools=true,cameraTools=true,assetTools=true,advice=true;
    int assets=0;
    unsigned panels=63;
    void Write(std::ostream& out) const {
        out<<"layout1 "<<hierarchy<<' '<<transform<<' '<<viewTools<<' '<<cameraTools<<' '
           <<assetTools<<' '<<advice<<' '<<assets<<' '<<panels;
    }
    bool Read(std::istream& in){
        std::string tag;
        EditorLayout next;
        if(!(in>>tag) || tag!="layout1" ||
           !(in>>next.hierarchy>>next.transform>>next.viewTools>>next.cameraTools
               >>next.assetTools>>next.advice>>next.assets>>next.panels) ||
           next.assets<0 || next.assets>2 || next.panels>63)return false;
        *this=next;
        return true;
    }
};
inline EditorLayout editorLayout;
