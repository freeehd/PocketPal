#pragma once
#include "Productivity.h"
#include "SmartReminders.h"
namespace pocketpal {
constexpr unsigned LOCATIONS=3, ITEMS=9;
inline const char* locationName(unsigned i){static const char* names[]={"Clover Meadow","Whispering Woods","Moonlight Lake"};return i<LOCATIONS?names[i]:"Burrow";}
inline const char* itemName(unsigned i){static const char* names[]={"Clover","Carrot seed","Daisy","Pinecone","Mushroom","Acorn","Pebble","Reed","Moon shell"};return i<ITEMS?names[i]:"Unknown";}
inline uint32_t tripMinutes(unsigned i){return i==0?5:i==1?15:i==2?30:0;}
inline uint32_t tripCoins(unsigned i){return i==0?15:i==1?30:i==2?60:0;}
inline uint32_t tripXP(unsigned i){return i==0?20:i==1?40:i==2?80:0;}
constexpr unsigned PLOTS=3,FISH=3,RECIPES=3;
inline const char* fishName(unsigned i){static const char* n[]={"Minnow","Goldfish","Moon koi"};return i<FISH?n[i]:"Unknown";}
inline const char* recipeName(unsigned i){static const char* n[]={"Flower wreath","Wooden stool","Shell chime"};return i<RECIPES?n[i]:"Unknown";}
inline const char* recipeCost(unsigned i){static const char* n[]={"2 daisy + 1 reed","2 pinecone + 1 acorn","2 shell + 1 reed"};return i<RECIPES?n[i]:"";}
struct Plot {uint32_t deadline=0;bool watered=false;};
struct Adventure {
    SmartReminders reminders;
    uint32_t deadline=0,completed=0;
    uint8_t destination=0,loot=0,brightness=90;
    uint16_t items[ITEMS]={};
    Plot plots[PLOTS];uint16_t carrots=0,fish[FISH]={};
    uint32_t fishingDeadline=0,gameDay=0;
    uint8_t fishingLoot=0,crafted=0,placed=0,gameWins=0,gamePhase=0,gameIndex=0,gamePattern=0;
    // gamePhase: 0 idle, 1 memorize, 2 recall, 3 won, 4 retry.
    bool plant(unsigned i,uint32_t now){
        if(i>=PLOTS||plots[i].deadline||!items[1]||!now||now>UINT32_MAX-600)return false;
        --items[1];plots[i].deadline=now+600;plots[i].watered=false;return true;
    }
    bool water(unsigned i,uint32_t now){
        if(i>=PLOTS||!now||!plots[i].deadline||now>=plots[i].deadline||plots[i].watered)return false;
        Plot& p=plots[i];uint32_t remain=p.deadline-now;p.deadline=now+(remain>120?remain/2:remain);p.watered=true;return true;
    }
    bool harvest(unsigned i,uint32_t now,Pet& p){
        if(i>=PLOTS||!now||!plots[i].deadline||now<plots[i].deadline||carrots>65533)return false;
        plots[i]=Plot{};carrots+=2;Productivity::reward(p,8,12);return true;
    }
    bool feedCarrot(Pet& p){if(!carrots)return false;--carrots;p.fullness=uint8_t(p.fullness>85?100:p.fullness+15);return true;}
    bool canCraft(unsigned i)const{
        if(i>=RECIPES||crafted&(1u<<i))return false;
        return i==0?items[2]>=2&&items[7]>=1:i==1?items[3]>=2&&items[5]>=1:items[8]>=2&&items[7]>=1;
    }
    bool craft(unsigned i){
        if(!canCraft(i))return false;
        if(i==0){items[2]-=2;--items[7];}else if(i==1){items[3]-=2;--items[5];}else{items[8]-=2;--items[7];}
        crafted|=uint8_t(1u<<i);placed|=uint8_t(1u<<i);return true;
    }
    bool toggleCraft(unsigned i){if(i>=RECIPES||!(crafted&(1u<<i)))return false;placed^=uint8_t(1u<<i);return true;}
    bool cast(uint32_t now,uint32_t random){
        if(!now||fishingDeadline||now>UINT32_MAX-120)return false;
        fishingDeadline=now+120;fishingLoot=uint8_t(random%10<5?0:random%10<9?1:2);return true;
    }
    bool reel(uint32_t now,Pet& p){
        if(!now||!fishingDeadline||now<fishingDeadline||fish[fishingLoot]==65535)return false;
        ++fish[fishingLoot];fishingDeadline=0;Productivity::reward(p,5,8);return true;
    }
    unsigned symbol(unsigned i)const{unsigned v=gamePattern;while(i--)v/=3;return v%3;}
    bool startGame(uint32_t day,uint32_t random){
        if(!day||day<gameDay||gamePhase==1||gamePhase==2)return false;
        if(day!=gameDay){gameDay=day;gameWins=0;}
        gamePattern=uint8_t(random%27);gameIndex=0;gamePhase=1;return true;
    }
    bool recall(){if(gamePhase!=1)return false;gamePhase=2;return true;}
    bool guess(unsigned i,uint32_t day,Pet& p){
        if(gamePhase!=2||i>2||!day||day<gameDay)return false;
        if(day!=gameDay){gameDay=day;gameWins=0;}
        if(i!=symbol(gameIndex)){gamePhase=4;return true;}
        if(++gameIndex==3){gamePhase=3;if(gameWins<3){++gameWins;Productivity::reward(p,6,8);}}
        return true;
    }
    bool resetGame(){if(!gamePhase)return false;gamePhase=0;gameIndex=0;return true;}
    bool extrasValid()const{
        if(fishingLoot>=FISH||crafted>7||(placed&~crafted)||gameWins>3||gamePhase>4||gameIndex>3||gamePattern>=27||(gamePhase==2&&gameIndex>=3))return false;
        for(const auto& p:plots)if(!p.deadline&&p.watered)return false;
        return true;
    }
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
constexpr size_t V6_GAME_SIZE=WORLD_SAVE_SIZE+7+4+ITEMS*2+4;
inline void encodeV6(const Pet& p,const Productivity& w,const Adventure& a,uint32_t seq,uint8_t (&b)[V6_GAME_SIZE]){
    uint8_t old[WORLD_SAVE_SIZE];encodeWorld(p,w,seq,old);std::memcpy(b,old,sizeof(old));uint8_t* q=b+WORLD_SAVE_SIZE;
    write32(q,a.deadline);q[4]=a.destination;q[5]=a.loot;q[6]=a.brightness;write32(q+7,a.completed);q+=11;
    for(unsigned i=0;i<ITEMS;i++){put16(q,a.items[i]);q+=2;}write32(q,saveCRC(b,V6_GAME_SIZE-4));
}
inline bool decodeV6(const uint8_t* b,size_t n,Pet& p,Productivity& w,Adventure& a,uint32_t& seq){
    if(n==WORLD_SAVE_SIZE||n==V4_WORLD_SIZE){Adventure v;if(!decodeWorld(b,n,p,w,seq))return false;a=v;return true;}
    if(n!=V6_GAME_SIZE||read32(b+n-4)!=saveCRC(b,n-4))return false;
    Adventure v;const uint8_t* q=b+WORLD_SAVE_SIZE;v.deadline=read32(q);v.destination=q[4];v.loot=q[5];v.brightness=q[6];v.completed=read32(q+7);q+=11;
    for(unsigned i=0;i<ITEMS;i++){v.items[i]=get16(q);q+=2;}
    if(!v.valid()||!decodeWorld(b,WORLD_SAVE_SIZE,p,w,seq))return false;
    a=v;return true;
}
constexpr size_t V7_GAME_SIZE=V6_GAME_SIZE+40+4;
inline void encodeV7(const Pet& p,const Productivity& w,const Adventure& a,uint32_t seq,uint8_t (&b)[V7_GAME_SIZE]){
    uint8_t old[V6_GAME_SIZE];encodeV6(p,w,a,seq,old);std::memcpy(b,old,sizeof(old));uint8_t* q=b+V6_GAME_SIZE;
    for(const auto& plot:a.plots){write32(q,plot.deadline);q[4]=plot.watered;q+=5;}
    put16(q,a.carrots);q+=2;for(unsigned i=0;i<FISH;i++){put16(q,a.fish[i]);q+=2;}
    write32(q,a.fishingDeadline);write32(q+4,a.gameDay);q+=8;
    q[0]=a.fishingLoot;q[1]=a.crafted;q[2]=a.placed;q[3]=a.gameWins;q[4]=a.gamePhase;q[5]=a.gameIndex;q[6]=a.gamePattern;q[7]=0;q[8]=0;q+=9;
    write32(q,saveCRC(b,V7_GAME_SIZE-4));
}
inline bool decodeV7(const uint8_t* b,size_t n,Pet& p,Productivity& w,Adventure& a,uint32_t& seq){
    if(n!=V7_GAME_SIZE)return decodeV6(b,n,p,w,a,seq);
    if(read32(b+n-4)!=saveCRC(b,n-4))return false;
    Adventure v;Pet pet;Productivity work;uint32_t s=0;
    if(!decodeV6(b,V6_GAME_SIZE,pet,work,v,s))return false;
    const uint8_t* q=b+V6_GAME_SIZE;
    for(auto& plot:v.plots){plot.deadline=read32(q);if(q[4]>1)return false;plot.watered=q[4]!=0;q+=5;}
    v.carrots=get16(q);q+=2;for(unsigned i=0;i<FISH;i++){v.fish[i]=get16(q);q+=2;}
    v.fishingDeadline=read32(q);v.gameDay=read32(q+4);q+=8;
    v.fishingLoot=q[0];v.crafted=q[1];v.placed=q[2];v.gameWins=q[3];v.gamePhase=q[4];v.gameIndex=q[5];v.gamePattern=q[6];
    if(q[7]||q[8]||!v.extrasValid())return false;
    p=pet;w=work;a=v;seq=s;return true;
}
constexpr size_t GAME_SAVE_SIZE=V7_GAME_SIZE+WORK_SLOTS*12+4;
inline void encodeGame(const Pet& p,const Productivity& w,const Adventure& a,uint32_t seq,uint8_t (&b)[GAME_SAVE_SIZE]){
    uint8_t old[V7_GAME_SIZE];encodeV7(p,w,a,seq,old);std::memcpy(b,old,sizeof(old));uint8_t* q=b+V7_GAME_SIZE;
    for(unsigned i=0;i<WORK_SLOTS;i++){write32(q,a.reminders.tasks[i].deadline);write32(q+4,a.reminders.tasks[i].notified);write32(q+8,a.reminders.habits[i].deadline);q+=12;}write32(q,saveCRC(b,GAME_SAVE_SIZE-4));
}
inline bool decodeGame(const uint8_t* b,size_t n,Pet& p,Productivity& w,Adventure& a,uint32_t& seq){
    if(n!=GAME_SAVE_SIZE)return decodeV7(b,n,p,w,a,seq);
    if(read32(b+n-4)!=saveCRC(b,n-4))return false;
    Adventure v;Pet pet;Productivity work;uint32_t s=0;if(!decodeV7(b,V7_GAME_SIZE,pet,work,v,s))return false;const uint8_t* q=b+V7_GAME_SIZE;
    for(unsigned i=0;i<WORK_SLOTS;i++){v.reminders.tasks[i].deadline=read32(q);v.reminders.tasks[i].notified=read32(q+4);v.reminders.habits[i].deadline=read32(q+8);q+=12;}
    if(!v.reminders.valid())return false;
    a=v;p=pet;w=work;seq=s;return true;
}
}
