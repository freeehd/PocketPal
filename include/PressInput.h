#pragma once
#include <stdint.h>
namespace pocketpal {
// Emits once per stable press; require a stable release first, including at boot.
class PressInput {
    bool raw=false, stable=false, armed=false, started=false;
    uint32_t changedAt=0;
public:
    bool update(bool pressed,uint32_t now){
        if(!started){started=true;raw=pressed;changedAt=now;return false;}
        if(pressed!=raw){raw=pressed;changedAt=now;}
        if(uint32_t(now-changedAt)<45)return false;
        if(!raw){stable=false;armed=true;return false;}
        if(stable)return false;
        stable=true;
        if(!armed)return false;
        armed=false;return true;
    }
};
}
