#pragma once
#include <algorithm>
#include <cctype>
#include <istream>
#include <string>
#include <vector>

// The first integer remains readable by older editors. Subsequent entries
// identify earlier checkpoints of this document only, in publication order.
class RecoveryChain {
    std::vector<int> order;
public:
    int Latest() const {return order.empty() ? -1 : order.front();}
    static RecoveryChain Read(std::istream& input){
        RecoveryChain result;
        while(input>>std::ws && !input.eof()){
            int slot=-1;
            if(!std::isdigit(input.peek()) || !(input>>slot) || slot<0 || slot>=12 ||
               (!input.eof() && !std::isspace(input.peek())) ||
               std::find(result.order.begin(),result.order.end(),slot)!=result.order.end())
                return {};
            result.order.push_back(slot);
        }
        return result;
    }
    int Target(int cursor,int count) const {
        // The separate "next" hint may predate a crash or a slot count change.
        int slot=cursor%count;
        return slot==Latest() ? (slot+1)%count : slot;
    }
    void Publish(int slot,int count){
        order.erase(std::remove_if(order.begin(),order.end(),[=](int value){
            return value==slot || value>=count;
        }),order.end());
        order.insert(order.begin(),slot);
    }
    std::string Encode() const {
        std::string result;
        for(int slot:order){
            if(!result.empty())result+=' ';
            result+=std::to_string(slot);
        }
        return result;
    }
    template<class TryLoad> bool Restore(TryLoad tryLoad){
        for(auto it=order.begin();it!=order.end();++it){
            if(!tryLoad(*it))continue;
            order.erase(order.begin(),it);
            return true;
        }
        return false;
    }
};
