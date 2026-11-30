#include "GestureInput.h"
#include "Navigation.h"
#include "Adventure.h"
#include <cassert>
using namespace pocketpal;
int main(){
 GestureInput g;assert(g.update(false,0)==Gesture::None);g.update(false,35);g.update(true,50);g.update(true,85);g.update(false,100);g.update(false,135);assert(g.update(false,435)==Gesture::Tap);
 g.update(true,500);g.update(true,535);g.update(false,550);g.update(false,585);g.update(true,650);g.update(true,685);g.update(false,710);assert(g.update(false,745)==Gesture::Double);assert(g.update(false,1100)==Gesture::None);
 g.update(true,1200);g.update(true,1235);assert(g.update(true,1885)==Gesture::Hold);g.update(false,1900);assert(g.update(false,1935)==Gesture::None);assert(g.update(false,2300)==Gesture::None);
 GestureInput edge;edge.update(false,0);edge.update(false,35);edge.update(true,50);edge.update(true,85);edge.update(false,100);edge.update(false,135);edge.update(true,420);assert(edge.update(true,455)==Gesture::None);edge.update(false,470);assert(edge.update(false,505)==Gesture::Double);
 GestureInput boot;boot.update(true,0);assert(boot.update(true,1000)==Gesture::None);boot.update(false,1010);boot.update(false,1045);boot.update(true,1100);boot.update(true,1135);assert(boot.update(true,1785)==Gesture::Hold);
 GestureInput wrap;wrap.update(false,UINT32_MAX-100);wrap.update(false,UINT32_MAX-65);wrap.update(true,UINT32_MAX-50);wrap.update(true,UINT32_MAX-15);assert(wrap.update(true,634)==Gesture::Hold);
 Navigation n;n.enter(Page::Shop,1);n.next(3,2);n.confirm(3);n.back(4);assert(n.page==Page::Shop&&n.index==1);n.tick(45004);assert(n.page==Page::Home);
 Navigation path;path.push(Page::Root,1);path.next(4,2);path.push(Page::TodayGroup,3);path.next(4,4);path.push(Page::Habits,5);path.next(5,6);path.back(7);assert(path.page==Page::TodayGroup&&path.index==1);path.back(8);assert(path.page==Page::Root&&path.index==1);path.back(9);assert(path.page==Page::Home);
 path.push(Page::Focus,10,2);assert(path.index==2);path.back(11);assert(path.page==Page::Home);
 assert(windowStart(0,8)==0&&windowStart(3,8)==2&&windowStart(7,8)==5&&windowStart(1,2)==0);
 Pet p;Productivity w;Adventure a;assert(a.start(1,1000,5)&&a.loot==5);assert(!a.start(0,1001,0));assert(!a.collect(1899,p));
 uint8_t b[GAME_SAVE_SIZE];encodeGame(p,w,a,12,b);Adventure z;uint32_t seq;assert(decodeGame(b,sizeof(b),p,w,z,seq)&&seq==12&&z.deadline==1900);assert(z.collect(1900,p)&&p.coins==30&&z.items[5]==1);assert(!z.collect(1901,p));
 uint8_t old[WORLD_SAVE_SIZE];encodeWorld(p,w,13,old);assert(decodeGame(old,sizeof(old),p,w,z,seq)&&!z.active()&&z.items[5]==0);
 for(unsigned i=0;i<sizeof(b);i++){b[i]^=1;assert(!decodeGame(b,sizeof(b),p,w,z,seq));b[i]^=1;}
}
