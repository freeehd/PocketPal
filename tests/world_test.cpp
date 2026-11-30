#include "Adventure.h"
#include <cassert>
using namespace pocketpal;
int main(){
 Pet p;Productivity w;Adventure a;a.items[1]=1;assert(a.plant(0,100)&&a.items[1]==0);assert(!a.plant(1,100));assert(a.water(0,200)&&a.plots[0].deadline==450);assert(!a.water(0,201));assert(!a.harvest(0,449,p));assert(a.harvest(0,450,p)&&a.carrots==2&&p.coins==8);assert(!a.harvest(0,451,p));assert(a.feedCarrot(p)&&a.carrots==1);
 a.items[2]=2;a.items[7]=1;assert(a.craft(0)&&a.items[2]==0&&a.items[7]==0&&a.placed==1);assert(!a.craft(0));assert(a.toggleCraft(0)&&a.placed==0);
 assert(a.cast(500,9));assert(!a.reel(619,p));assert(a.reel(620,p)&&a.fish[2]==1);assert(!a.reel(621,p));
 for(unsigned i=0;i<5;i++){assert(a.startGame(20000,5));assert(a.recall());assert(a.guess(2,20000,p));assert(a.guess(1,20000,p));assert(a.guess(0,20000,p));assert(a.gamePhase==3);}assert(a.gameWins==3&&p.coins==31);
 assert(a.startGame(20001,0)&&a.gameWins==0&&a.recall());assert(a.guess(1,20001,p)&&a.gamePhase==4);
 a.items[1]=1;assert(a.plant(1,800));assert(a.cast(900,6));
 uint8_t b[GAME_SAVE_SIZE];encodeGame(p,w,a,22,b);Adventure z;uint32_t seq;assert(decodeGame(b,sizeof(b),p,w,z,seq)&&seq==22&&z.plots[1].deadline==1400&&z.fishingDeadline==1020&&z.carrots==1&&z.fish[2]==1&&z.crafted==1&&z.gamePhase==4);
 uint8_t old[V6_GAME_SIZE];encodeV6(p,w,a,23,old);assert(decodeGame(old,sizeof(old),p,w,z,seq)&&seq==23&&z.carrots==0&&!z.fishingDeadline&&z.items[1]==a.items[1]);
 for(unsigned i=0;i<sizeof(b);i++){b[i]^=1;assert(!decodeGame(b,sizeof(b),p,w,z,seq));b[i]^=1;}
}
