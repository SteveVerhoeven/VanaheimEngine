#include "../Vanir/EditorLayout.h"
#include <cassert>
#include <sstream>

int main(){
    for(unsigned mask=0;mask<64;++mask)for(int tab=0;tab<3;++tab){
        EditorLayout original;
        original.panels=mask;
        original.assets=tab;
        original.cameraTools=false;
        original.transform=false;
        std::stringstream data;
        original.Write(data);
        EditorLayout restored;
        assert(restored.Read(data));
        assert(restored.panels==mask && restored.assets==tab && restored.viewTools &&
            restored.assetTools && restored.advice && restored.hierarchy &&
            !restored.cameraTools && !restored.transform);
    }
    EditorLayout active;
    active.assets=2;
    for(const char* invalid:{"","layout2 1 1 1 1 1 1 1 63","layout1 0 0 1",
        "layout1 0 0 0 0 0 0 1 64","layout1 0 0 0 0 0 0 3 63","layout1 2 0 1 1 1 1 0 63"}){
        std::istringstream input(invalid);
        assert(!active.Read(input));
        assert(active.assets==2 && active.hierarchy && active.panels==63);
    }
}
