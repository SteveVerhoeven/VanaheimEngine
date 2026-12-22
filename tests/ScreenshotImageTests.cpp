#include "../VanaheimEngine/ScreenshotImage.h"
#include <cassert>
#include <sstream>
#include <string>

int main(){
    using namespace ScreenshotImage;
    assert(!SizeValid(0,20) && !SizeValid(20,4097) && SizeValid(1,1));
    auto wide=Contain(1920,1080,640,640);
    assert(wide.x==0 && wide.y==140 && wide.width==640 && wide.height==360);
    auto tall=Contain(1,3,6,6);
    assert(tall.x==2 && tall.y==0 && tall.width==2 && tall.height==6);
    const unsigned char pixels[]{255,0,0,4,0,255,0,9,99,99,99,99,
                                 0,0,255,5,0,0,0,0,99,99,99,99};
    std::ostringstream native;
    assert(WriteBmp(native,pixels,2,2,12,2,2));
    const auto bytes=native.str();
    auto byte=[](const std::string& s,unsigned i){return static_cast<unsigned char>(s.at(i));};
    assert(bytes.size()==70 && bytes.substr(0,2)=="BM" && byte(bytes,18)==2 &&
           byte(bytes,22)==254 && byte(bytes,23)==255);
    assert(byte(bytes,54)==0 && byte(bytes,55)==0 && byte(bytes,56)==255 && byte(bytes,57)==255);
    assert(byte(bytes,62)==255 && byte(bytes,63)==0 && byte(bytes,64)==0 && byte(bytes,65)==255);
    assert(byte(bytes,66)==0 && byte(bytes,67)==0 && byte(bytes,68)==0 && byte(bytes,69)==255);
    std::ostringstream bars;
    assert(WriteBmp(bars,pixels,2,2,12,4,2));
    const auto boxed=bars.str();
    assert(boxed.size()==86 && byte(boxed,54)==0 && byte(boxed,57)==255 &&
           byte(boxed,60)==255 && byte(boxed,63)==255 && byte(boxed,66)==0);
    std::ostringstream rejected;
    assert(!WriteBmp(rejected,pixels,2,2,7,2,2) && rejected.str().empty());
    assert(!WriteBmp(rejected,pixels,2,2,12,4097,2) && rejected.str().empty());
}
