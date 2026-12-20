#include "../Vanir/ShortcutMap.h"
#include <cassert>
#include <sstream>
int main(){
    using namespace Shortcuts;
    Map prefs;
    std::string reason;
    assert(!prefs.Bind(Undo,"Ctrl+Y",reason) && reason.find("Redo")!=std::string::npos);
    assert(!prefs.Bind(Undo,"F8",reason) && !prefs.Bind(Undo,"Ctrl+F8",reason));
    assert(!prefs.Bind(Undo,"Ctrl+Shift+Shift+K",reason) && prefs.keys[Undo]=="Ctrl+Z");
    assert(prefs.Bind(Undo,"Ctrl+Shift+9",reason) && prefs.Bind(Redo,"Ctrl+Z",reason));
    assert(prefs.Bind(SaveScene,"F6",reason));
    std::ostringstream bytes;
    prefs.Write(bytes);
    std::istringstream input(bytes.str());
    Map restored;
    assert(restored.Read(input) && prefs.keys==restored.keys);
    for(auto invalid:{std::string("shortcuts1\nundo F1\n"),bytes.str()+"junk",
        std::string("shortcuts1\nundo A\nundo B\n"),std::string("shortcuts1\nundo A\nredo A\n"),
        std::string("shortcuts1\nunknown Z\n")}){
        std::istringstream broken(invalid);
        assert(!restored.Read(broken) && prefs.keys==restored.keys);
    }
}
