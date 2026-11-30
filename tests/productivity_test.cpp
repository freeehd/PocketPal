#include "Productivity.h"
#include <cassert>
using namespace pocketpal;
int main(){
    Pet p;Productivity w;assert(w.roll(20000));assert(!w.roll(19999));
    assert(w.addHabit("Read",1,127,5));assert(!w.addHabit("bad quote\"",0,127,1));
    assert(w.progressHabit(0,3,20000,p)&&p.coins==0);
    assert(w.progressHabit(0,5,20000,p)&&p.coins==10&&p.xp==15);
    assert(w.progressHabit(0,0,20000,p));assert(w.progressHabit(0,5,20000,p)&&p.coins==10);
    assert(w.claim(20000,p)&&p.coins==50);assert(!w.claim(20000,p));
    assert(w.addTask("Work"));assert(w.finishTask(0,20000,p)&&p.coins==55);assert(w.finishTask(0,20000,p)&&p.coins==55);
    assert(w.startFocus(1728000000,20000,25));assert(!w.finishFocus(1728001499,20000,p));
    uint8_t b[WORLD_SAVE_SIZE];encodeWorld(p,w,42,b);Pet q;Productivity z;uint32_t seq=0;
    assert(decodeWorld(b,sizeof(b),q,z,seq)&&seq==42&&samePet(p,q)&&z.focusDeadline==w.focusDeadline&&z.habits[0].progress==5&&z.questClaimed);
    assert(z.finishFocus(1728001500,20000,q)&&q.coins==80);assert(!z.finishFocus(1728001501,20000,q));
    assert(z.roll(20001));assert(!z.progressHabit(0,5,20000,q));assert(z.progressHabit(0,5,20001,q)&&z.habits[0].streak==2);
    for(unsigned i=0;i<12;i++){assert(z.removeHabit(0));assert(z.addHabit("Repeat",0,127,1));assert(z.progressHabit(0,1,20001,q));}
    assert(z.habitRewards==8);
    for(size_t i=0;i<sizeof(b);i++){b[i]^=1;assert(!decodeWorld(b,sizeof(b),q,z,seq));b[i]^=1;}
}
