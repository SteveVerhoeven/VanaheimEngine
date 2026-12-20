#include "../Vanir/RecoveryChain.h"
#include <cassert>
#include <sstream>

static RecoveryChain parse(const std::string& value){
    std::istringstream input(value);
    return RecoveryChain::Read(input);
}

int main(){
    for(const char* bad:{"","-1","12","1 1","1 3x","1+2","1-0","0 11 12","2147483648"})
        assert(parse(bad).Latest()==-1);
    auto chain=parse("4\n");
    assert(chain.Latest()==4);
    chain.Publish(0,5);
    chain.Publish(1,5);
    chain.Publish(0,5);
    assert(chain.Encode()=="0 1 4");
    auto restart=parse(chain.Encode());
    std::vector<int> tried;
    assert(restart.Restore([&](int n){tried.push_back(n);return n==1;}));
    assert((tried==std::vector<int>{0,1}));
    assert(restart.Encode()=="1 4" && restart.Target(1,2)==0);
    restart.Publish(0,2);
    assert(restart.Encode()=="0 1");
    assert(!restart.Restore([](int){return false;}));
    assert(restart.Encode()=="0 1");
    for(int count=2;count<=12;++count){
        RecoveryChain ring;
        for(int i=0;i<36;++i){
            const int target=ring.Target(i,count);
            assert(target>=0 && target<count && target!=ring.Latest());
            ring.Publish(target,count);
            ring=parse(ring.Encode());
            assert(ring.Latest()==target);
        }
    }
}
