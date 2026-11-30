#pragma once
#include "Productivity.h"
namespace pocketpal {
constexpr unsigned LOCATIONS=3, ITEMS=9;
inline const char* locationName(unsigned i){static const char* names[]={"Clover Meadow","Whispering Woods","Moonlight Lake"};return i<LOCATIONS?names[i]:"Burrow";}
inline const char* itemName(unsigned i){static const char* names[]={"Clover","Carrot seed","Daisy","Pinecone","Mushroom","Acorn","Pebble","Reed","Moon shell"};return i<ITEMS?names[i]:"Unknown";}
inline uint32_t tripMinutes(unsigned i){return i==0?5:i==1?15:i==2?30:0;}
inline uint32_t tripCoins(unsigned i){return i==0?15:i==1?30:i==2?60:0;}
inline uint32_t tripXP(unsigned i){return i==0?20:i==1?40:i==2?80:0;}
struct Adventure {
    uint32_t deadline=0,completed=0;
    uint8_t destination=0,loot=0,brightness=90;
    uint16_t items[ITEMS]={};
    bool active()const{return deadline!=0;}
    bool ready(uint32_t now)const{return active()&&now&&now>=deadline;}
    bool start(unsigned i,uint32_t now,uint32_t random){
        uint32_t minutes=tripMinutes(i);
        if(active()||!minutes||!now||now>UINT32_MAX-minutes*60)return false;
        deadline=now+minutes*60;destination=uint8_t(i);loot=uint8_t(i*3+random%3);return true;
    }
    bool collect(uint32_t now,Pet& p){
        if(!ready(now))return false;
        if(items[loot]<65535)++items[loot];
        Productivity::reward(p,tripCoins(destination),tripXP(destination));completed=Pet::add(completed,1);deadline=0;return true;
    }
    bool valid()const{return destination<LOCATIONS&&loot<ITEMS&&loot/3==destination&&(brightness==30||brightness==90||brightness==180);}
};
constexpr size_t GAME_SAVE_SIZE=WORLD_SAVE_SIZE+7+4+ITEMS*2+4;
inline void encodeGame(const Pet& p,const Productivity& w,const Adventure& a,uint32_t seq,uint8_t (&b)[GAME_SAVE_SIZE]){
    uint8_t old[WORLD_SAVE_SIZE];encodeWorld(p,w,seq,old);std::memcpy(b,old,sizeof(old));uint8_t* q=b+WORLD_SAVE_SIZE;
    write32(q,a.deadline);q[4]=a.destination;q[5]=a.loot;q[6]=a.brightness;write32(q+7,a.completed);q+=11;
    for(unsigned i=0;i<ITEMS;i++){put16(q,a.items[i]);q+=2;}write32(q,saveCRC(b,GAME_SAVE_SIZE-4));
}
inline bool decodeGame(const uint8_t* b,size_t n,Pet& p,Productivity& w,Adventure& a,uint32_t& seq){
    if(n==WORLD_SAVE_SIZE||n==V4_WORLD_SIZE){Adventure v;if(!decodeWorld(b,n,p,w,seq))return false;a=v;return true;}
    if(n!=GAME_SAVE_SIZE||read32(b+n-4)!=saveCRC(b,n-4))return false;
    Adventure v;const uint8_t* q=b+WORLD_SAVE_SIZE;v.deadline=read32(q);v.destination=q[4];v.loot=q[5];v.brightness=q[6];v.completed=read32(q+7);q+=11;
    for(unsigned i=0;i<ITEMS;i++){v.items[i]=get16(q);q+=2;}
    if(!v.valid()||!decodeWorld(b,WORLD_SAVE_SIZE,p,w,seq))return false;
    a=v;return true;
}
}
