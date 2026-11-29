#include "Life.h"
#include <cassert>
#include <cstring>
using namespace pocketpal;
int main(){
    Pet p;Life l;l.begin(0,42);assert(l.activity()==Activity::Idle);
    l.react(Action::Pet,100);assert(l.activity()==Activity::Cuddle);l.tick(p,2000,false);assert(l.activity()==Activity::Cuddle);
    l.react(Action::Play,3000);assert(l.activity()==Activity::Play);
    assert(l.position(3300)>=44&&l.position(3300)<=60);
    p.energy=10;l.tick(p,8100,false);assert(l.activity()==Activity::Sleep);
    p.energy=80;p.fullness=10;l.tick(p,23000,false);assert(l.activity()==Activity::Eat);
    p.fullness=80;bool seen[10]={};for(uint32_t t=40000;t<1000000;t+=20000){l.tick(p,t,false);seen[uint8_t(l.activity())]=true;assert(l.frame(t)<SPRITE_COUNT);}
    unsigned count=0;for(bool v:seen)if(v)count++;assert(count>=5);
    for(unsigned i=0;i<SPRITE_COUNT;i++){assert(std::strlen(SPRITES[i])==1600);for(unsigned j=0;j<1600;j++)assert(SPRITES[i][j]>='0'&&SPRITES[i][j]<='4');}
    p.ageMinutes=3*1440;p.xp=30;assert(!std::strcmp(growthStage(p),"Young"));
    p.ageMinutes=30*1440;p.xp=500;assert(!std::strcmp(growthStage(p),"Mature"));
    l.begin(UINT32_MAX-1000,9);l.react(Action::Rest,UINT32_MAX-500);l.tick(p,1000,false);assert(l.activity()==Activity::Sleep);
}
