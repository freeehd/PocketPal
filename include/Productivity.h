#pragma once
#include "SaveCodec.h"
namespace pocketpal {
constexpr unsigned WORK_SLOTS=8, TITLE_SIZE=25;
struct Habit {
    char title[TITLE_SIZE]={};
    uint8_t kind=0,days=127; // binary, count, minutes; Monday bit 0
    uint32_t target=1,progress=0,lastCompleted=0,streak=0;
};
struct Task {char title[TITLE_SIZE]={};bool done=false;};
inline bool validTitle(const char* s){
    unsigned n=0;bool visible=false;
    for(;n<TITLE_SIZE&&s[n];++n){char c=s[n];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c==' '||c=='-'||c=='.'||c=='_'||c=='('||c==')'))return false;if(c!=' ')visible=true;}
    return n>0&&n<TITLE_SIZE&&visible;
}
inline unsigned weekday(uint32_t d){return (d+3)%7;} // epoch Thursday
inline bool scheduled(const Habit& h,uint32_t day){return h.title[0]&&(h.days&(1u<<weekday(day)));}
struct Productivity {
    Habit habits[WORK_SLOTS];
    Task tasks[WORK_SLOTS];
    uint32_t day=0,revision=0,focusDeadline=0,focusMinutes=0;
    uint8_t habitRewards=0,taskRewards=0,focusRewards=0;
    bool questClaimed=false;
    void changed(){++revision;}
    bool roll(uint32_t d){
        if(!d||d<=day)return false;
        day=d;habitRewards=taskRewards=focusRewards=0;questClaimed=false;
        for(auto& h:habits)h.progress=0;
        changed();return true;
    }
    bool today(uint32_t d)const{return d&&d==day;}
    static void reward(Pet& p,uint32_t coins,uint32_t xp){p.coins=Pet::add(p.coins,coins);p.xp=Pet::add(p.xp,xp);}
    bool addHabit(const char* title,unsigned kind,unsigned days,uint32_t target){
        if(!validTitle(title)||kind>2||!days||days>127||!target||target>9999||(kind==0&&target!=1))return false;
        for(auto& h:habits)if(!h.title[0]){h=Habit{};std::strcpy(h.title,title);h.kind=uint8_t(kind);h.days=uint8_t(days);h.target=target;changed();return true;}
        return false;
    }
    bool removeHabit(unsigned i){if(i>=WORK_SLOTS||!habits[i].title[0])return false;habits[i]=Habit{};changed();return true;}
    bool progressHabit(unsigned i,uint32_t value,uint32_t d,Pet& p){
        if(!today(d)||i>=WORK_SLOTS)return false;
        Habit& h=habits[i];
        if(!scheduled(h,d)||value>h.target)return false;
        if(value==h.progress)return true;
        h.progress=value;
        if(value==h.target&&h.lastCompleted!=d){
            uint32_t prev=d-1;for(unsigned n=0;n<7&&!scheduled(h,prev);n++)--prev;
            h.streak=h.lastCompleted&&h.lastCompleted==prev?Pet::add(h.streak,1):1;
            h.lastCompleted=d;
            if(habitRewards<8){++habitRewards;reward(p,10,15);}
        }
        changed();return true;
    }
    bool addTask(const char* title){
        if(!validTitle(title))return false;
        for(auto& t:tasks)if(!t.title[0]){t=Task{};std::strcpy(t.title,title);changed();return true;}
        return false;
    }
    bool removeTask(unsigned i){if(i>=WORK_SLOTS||!tasks[i].title[0])return false;tasks[i]=Task{};changed();return true;}
    bool finishTask(unsigned i,uint32_t d,Pet& p){
        if(!today(d)||i>=WORK_SLOTS||!tasks[i].title[0])return false;
        if(tasks[i].done)return true;
        tasks[i].done=true;if(taskRewards<8){++taskRewards;reward(p,5,10);}changed();return true;
    }
    unsigned due()const{unsigned n=0;for(const auto& h:habits)if(scheduled(h,day))++n;return n;}
    unsigned done()const{unsigned n=0;for(const auto& h:habits)if(scheduled(h,day)&&h.progress==h.target)++n;return n;}
    bool claim(uint32_t d,Pet& p){
        if(!today(d)||questClaimed||!due()||done()!=due())return false;
        questClaimed=true;reward(p,40,50);changed();return true;
    }
    bool startFocus(uint32_t now,uint32_t d,uint32_t minutes){
        if(!today(d)||!now||focusDeadline||minutes<1||minutes>120||now>UINT32_MAX-minutes*60)return false;
        focusMinutes=minutes;focusDeadline=now+minutes*60;changed();return true;
    }
    bool cancelFocus(){if(!focusDeadline)return false;focusDeadline=focusMinutes=0;changed();return true;}
    bool finishFocus(uint32_t now,uint32_t d,Pet& p){
        if(!today(d)||!focusDeadline||now<focusDeadline)return false;
        focusDeadline=focusMinutes=0;
        if(focusRewards<4){++focusRewards;reward(p,25,30);}
        changed();return true;
    }
    bool valid()const{
        if(habitRewards>8||taskRewards>8||focusRewards>4||focusMinutes>120||bool(focusDeadline)!=bool(focusMinutes))return false;
        for(const auto& h:habits)if(h.title[0]&&(!validTitle(h.title)||h.kind>2||!h.days||h.days>127||!h.target||h.target>9999||(h.kind==0&&h.target!=1)||h.progress>h.target||h.lastCompleted>day))return false;
        for(const auto& t:tasks)if(t.title[0]&&!validTitle(t.title))return false;
        return true;
    }
};
// V4 snapshot is a nested V3 pet record plus explicitly encoded productivity and outer CRC.
// Each habit 43 bytes, task 26 bytes, header 20 bytes. No raw ABI serialization.
constexpr size_t WORLD_SAVE_SIZE=56+20+WORK_SLOTS*(43+26)+4;
inline void encodeWorld(const Pet& pet,const Productivity& w,uint32_t seq,uint8_t (&b)[WORLD_SAVE_SIZE]){
    uint8_t old[SAVE_SIZE];encodeSave(pet,seq,old);std::memcpy(b,old,SAVE_SIZE);
    uint8_t* q=b+SAVE_SIZE;
    write32(q,w.day);write32(q+4,w.revision);write32(q+8,w.focusDeadline);write32(q+12,w.focusMinutes);
    q[16]=w.habitRewards;q[17]=w.taskRewards;q[18]=w.focusRewards;q[19]=w.questClaimed; q+=20;
    for(const auto& h:w.habits){std::memcpy(q,h.title,TITLE_SIZE);q[25]=h.kind;q[26]=h.days;write32(q+27,h.target);write32(q+31,h.progress);write32(q+35,h.lastCompleted);write32(q+39,h.streak);q+=43;}
    for(const auto& t:w.tasks){std::memcpy(q,t.title,TITLE_SIZE);q[25]=t.done;q+=26;}
    write32(q,saveCRC(b,WORLD_SAVE_SIZE-4));
}
inline bool decodeWorld(const uint8_t* b,size_t n,Pet& pet,Productivity& w,uint32_t& seq){
    if(n!=WORLD_SAVE_SIZE||read32(b+n-4)!=saveCRC(b,n-4))return false;
    Pet p;uint32_t s=0;if(!decodeSave(b,SAVE_SIZE,p,s))return false;
    Productivity v;const uint8_t* q=b+SAVE_SIZE;
    v.day=read32(q);v.revision=read32(q+4);v.focusDeadline=read32(q+8);v.focusMinutes=read32(q+12);
    v.habitRewards=q[16];v.taskRewards=q[17];v.focusRewards=q[18];if(q[19]>1)return false;v.questClaimed=q[19]!=0;q+=20;
    for(auto& h:v.habits){std::memcpy(h.title,q,TITLE_SIZE);if(h.title[24])return false;h.kind=q[25];h.days=q[26];h.target=read32(q+27);h.progress=read32(q+31);h.lastCompleted=read32(q+35);h.streak=read32(q+39);q+=43;}
    for(auto& t:v.tasks){std::memcpy(t.title,q,TITLE_SIZE);if(t.title[24]||q[25]>1)return false;t.done=q[25]!=0;q+=26;}
    if(!v.valid())return false;
    pet=p;w=v;seq=s;return true;
}
}
