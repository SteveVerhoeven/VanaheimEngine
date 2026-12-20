#pragma once
#include <array>
#include <istream>
#include <ostream>
#include <string>

namespace Shortcuts {
enum Action { Undo,Redo,History,Palette,Play,NewScene,OpenScene,SaveScene,Duplicate,Copy,Paste,
              Remove,Isolate,Rename,ResetLayout,Maximize,GameView,SpaceMode,Move,Rotate,Scale,Frame,Count };
struct Definition { const char* id; const char* title; const char* initial; };
inline constexpr Definition commands[Count]={
    {"undo","Undo","Ctrl+Z"},{"redo","Redo","Ctrl+Y"},{"history","History","Ctrl+H"},
    {"palette","Command palette","Ctrl+P"},{"play","Play","F5"},
    {"new","New scene","Ctrl+N"},{"open","Open scene","Ctrl+O"},{"save","Save scene","Ctrl+S"},
    {"duplicate","Duplicate branch","Ctrl+D"},{"copy","Copy branch","Ctrl+C"},{"paste","Paste branch","Ctrl+V"},
    {"delete","Delete selection","Delete"},{"isolate","Isolate selection","I"},{"rename","Rename","F2"},
    {"layout","Reset layout","Ctrl+Shift+L"},{"maximize","Maximize viewport","F11"},
    {"game","Game view","G"},{"axes","Local / world","X"},{"move","Move","W"},
    {"rotate","Rotate","E"},{"scale","Scale","R"},{"frame","Frame selection","F"}
};

struct Map {
    std::array<std::string,Count> keys{};
    Map(){for(int i=0;i<Count;i++)keys[i]=commands[i].initial;}
    static bool Valid(std::string s){
        if(s.compare(0,5,"Ctrl+")==0)s.erase(0,5);
        if(s.compare(0,6,"Shift+")==0)s.erase(0,6);
        if(s.size()==1)return (s[0]>='A' && s[0]<='Z') || (s[0]>='0' && s[0]<='9');
        if(s=="Delete")return true;
        for(int i=1;i<=12;i++)if(i!=8 && s=="F"+std::to_string(i))return true;
        return false;
    }
    bool Bind(int index,const std::string& value,std::string& reason){
        if(index<0 || index>=Count || !Valid(value)){
            reason="Use letters, digits, Delete or F1-F12. F8 is reserved.";return false;
        }
        for(int i=0;i<Count;i++)if(index!=i && keys[i]==value){
            reason=value+" is already assigned to "+commands[i].title+".";
            return false;
        }
        keys[index]=value;
        reason=std::string(commands[index].title)+" assigned to "+value+".";
        return true;
    }
    void Write(std::ostream& out) const {
        out<<"shortcuts1\n";
        for(int i=0;i<Count;i++)out<<commands[i].id<<" "<<keys[i]<<"\n";
    }
    bool Read(std::istream& in){
        std::string id,key;
        if(!(in>>id) || id!="shortcuts1")return false;
        Map next;
        next.keys.fill({});
        std::string reason;
        for(int i=0;i<Count;i++){
            if(!(in>>id>>key))return false;
            int n=0;
            while(n<Count && id!=commands[n].id)++n;
            if(n==Count || !next.keys[n].empty() || !next.Bind(n,key,reason))return false;
        }
        if(in>>id)return false;
        if(in.bad())return false;
        *this=next;
        return true;
    }
};
}
