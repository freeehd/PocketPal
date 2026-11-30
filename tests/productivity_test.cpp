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
    Pet f;Productivity a;assert(a.roll(20000));assert(a.startFocus(1728000000,20000,25));assert(a.pauseFocus(1728000300)&&a.focusPaused==1200);assert(!a.finishFocus(1729000000,20000,f));
    uint8_t paused[WORLD_SAVE_SIZE];encodeWorld(f,a,88,paused);assert(decodeWorld(paused,sizeof(paused),f,a,seq)&&a.focusPaused==1200&&a.focusMinutes==25);assert(a.resumeFocus(1728001000,20000)&&a.focusDeadline==1728002200);assert(a.finishFocus(1728002200,20000,f)&&f.coins==25);assert(!a.finishFocus(1728002201,20000,f));
    assert(a.addHabit("Study",0,127,1)&&a.setReminder(0,600));assert(a.dueReminder(20000,599)==-1);assert(a.dueReminder(20000,600)==0);assert(a.dueReminder(20000,601)==-1);assert(a.progressHabit(0,1,20000,f));assert(a.roll(20001)&&a.habits[0].doneHistory==2);auto balance=f.coins;assert(a.correctHistory(0,1,false,20001)&&f.coins==balance);assert(a.correctHistory(0,1,true,20001)&&f.coins==balance);
    auto start=weekStart(20001)+7;assert(a.roll(start));for(unsigned d=0;d<5;d++){a.roll(start+d);assert(a.progressHabit(0,1,start+d,f)&&a.claim(start+d,f));}assert(a.weeklyDays==5&&a.claimWeekly(start+4,f)&&!a.claimWeekly(start+4,f));assert(a.buy(0,f));balance=f.coins;assert(a.buy(0,f)&&f.coins==balance);assert(a.equip(0,false)&&a.equipped==0&&a.owned==1);assert(a.roll(start+7)&&a.weeklyDays==0&&!a.weeklyClaimed);
    uint8_t legacy[V4_WORLD_SIZE];encodeV4(f,a,77,legacy);Productivity migrated;assert(decodeWorld(legacy,sizeof(legacy),f,migrated,seq)&&seq==77&&migrated.owned==0&&migrated.habits[0].reminder==1440);
    for(size_t i=0;i<sizeof(b);i++){b[i]^=1;assert(!decodeWorld(b,sizeof(b),q,z,seq));b[i]^=1;}
}
