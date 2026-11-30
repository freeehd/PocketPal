#pragma once
#include <stdint.h>
namespace pocketpal {
enum class Gesture:uint8_t {None,Tap,Double,Hold};
class GestureInput {
    bool init=false,raw=false,stable=false,armed=false,held=false,pending=false,second=false;
    uint32_t change=0,down=0,up=0;
public:
    static constexpr uint32_t Debounce=35, DoubleWindow=300, HoldTime=650;
    bool pressing()const{return stable&&armed&&!held;}
    uint32_t holdElapsed(uint32_t now)const{return pressing()?now-down:0;}
    bool waiting()const{return pending;}
    Gesture update(bool value,uint32_t now){
        if(!init){init=true;raw=stable=value;change=now;return Gesture::None;}
        if(value!=raw){raw=value;change=now;}
        if(!armed){if(!raw&&now-change>=Debounce){stable=false;armed=true;}return Gesture::None;}
        if(raw!=stable&&now-change>=Debounce){
            stable=raw;
            if(stable){down=now;held=false;second=pending&&change-up<=DoubleWindow;}
            else if(!held){
                if(second){pending=second=false;return Gesture::Double;}
                pending=true;up=now;
            }
        }
        if(stable&&raw&&!held&&now-down>=HoldTime){held=true;pending=second=false;return Gesture::Hold;}
        if(pending&&!second&&now-up>=DoubleWindow&&(!raw||change-up>DoubleWindow)){pending=false;return Gesture::Tap;}
        return Gesture::None;
    }
};
}
