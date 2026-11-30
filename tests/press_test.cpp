#include "PressInput.h"
#include <cassert>
using pocketpal::PressInput;
int main(){
    PressInput p;
    assert(!p.update(false,0));assert(!p.update(false,45));
    assert(!p.update(true,50));assert(!p.update(false,60));
    assert(!p.update(true,70));assert(!p.update(true,114));
    assert(p.update(true,115));assert(!p.update(true,2000));
    assert(!p.update(false,2001));assert(!p.update(false,2046));
    assert(!p.update(true,2050));assert(p.update(true,2095));
    PressInput held;
    assert(!held.update(true,0));assert(!held.update(true,1000));
    assert(!held.update(false,1001));assert(!held.update(false,1046));
    assert(!held.update(true,1050));assert(held.update(true,1095));
    PressInput wrap;
    assert(!wrap.update(false,UINT32_MAX-100));assert(!wrap.update(false,UINT32_MAX-55));
    assert(!wrap.update(true,UINT32_MAX-20));assert(wrap.update(true,24));
}
