#pragma once
#include "SaveCodec.h"
namespace pocketpal {
constexpr unsigned WORK_SLOTS=8, TITLE_SIZE=25;
struct Habit {
    char title[TITLE_SIZE]={};
    uint8_t kind=0,days=127; // binary, count, minutes; Monday bit 0
    uint32_t target=1,progress=0,lastCompleted=0,streak=0;
    uint16_t dueHistory=0,doneHistory=0,reminder=1440; // bit 0 today; 1440 means off
    uint32_t remindedDay=0;
};
struct Task {char title[TITLE_SIZE]={};bool done=false;};
inline bool validTitle(const char* s){
    unsigned n=0;bool visible=false;
    for(;n<TITLE_SIZE&&s[n];++n){char c=s[n];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c==' '||c=='-'||c=='.'||c=='_'||c=='('||c==')'))return false;if(c!=' ')visible=true;}
    return n>0&&n<TITLE_SIZE&&visible;
}
inline unsigned weekday(uint32_t d){return (d+3)%7;} // epoch Thursday
inline bool scheduled(const Habit& h,uint32_t day){return h.title[0]&&(h.days&(1u<<weekday(day)));}
constexpr uint16_t HISTORY_MASK=0x3fff;
constexpr uint8_t SHOP_MASK=7;
inline uint32_t weekStart(uint32_t d){return d-weekday(d);}
inline uint32_t shopPrice(unsigned i){return i==0?50:i==1?75:i==2?100:0;}
struct Productivity {
    Habit habits[WORK_SLOTS];
    Task tasks[WORK_SLOTS];
    uint32_t day=0,revision=0,focusDeadline=0,focusMinutes=0;
    uint8_t habitRewards=0,taskRewards=0,focusRewards=0;
    bool questClaimed=false;
    uint32_t focusPaused=0,week=0;
    uint8_t weeklyDays=0,owned=0,equipped=0;
    bool weeklyClaimed=false;
    void changed(){++revision;}
    bool roll(uint32_t d){
        if(!d||d<=day)return false;
        const uint32_t gap=d-day;
        if(week!=weekStart(d)){week=weekStart(d);weeklyDays=0;weeklyClaimed=false;}
        for(auto& h:habits){
            h.dueHistory=gap>=14?0:uint16_t((uint32_t(h.dueHistory)<<gap)&HISTORY_MASK);
            h.doneHistory=gap>=14?0:uint16_t((uint32_t(h.doneHistory)<<gap)&HISTORY_MASK);
            // Record scheduled days across a powered-off gap, without inventing completions.
            if(day&&h.title[0])for(unsigned i=1;i<14&&i<gap;i++)if(scheduled(h,d-i))h.dueHistory|=uint16_t(1u<<i);
            if(scheduled(h,d))h.dueHistory|=1;
            h.progress=0;
        }
        day=d;habitRewards=taskRewards=focusRewards=0;questClaimed=false;
        changed();return true;
    }
    bool today(uint32_t d)const{return d&&d==day;}
    static void reward(Pet& p,uint32_t coins,uint32_t xp){p.coins=Pet::add(p.coins,coins);p.xp=Pet::add(p.xp,xp);}
    bool addHabit(const char* title,unsigned kind,unsigned days,uint32_t target){
        if(!validTitle(title)||kind>2||!days||days>127||!target||target>9999||(kind==0&&target!=1))return false;
        for(auto& h:habits)if(!h.title[0]){h=Habit{};std::strcpy(h.title,title);h.kind=uint8_t(kind);h.days=uint8_t(days);h.target=target;if(day&&scheduled(h,day))h.dueHistory=1;changed();return true;}
        return false;
    }
    bool removeHabit(unsigned i){if(i>=WORK_SLOTS||!habits[i].title[0])return false;habits[i]=Habit{};changed();return true;}
    bool progressHabit(unsigned i,uint32_t value,uint32_t d,Pet& p){
        if(!today(d)||i>=WORK_SLOTS)return false;
        Habit& h=habits[i];
        if(!scheduled(h,d)||value>h.target)return false;
        if(value==h.progress)return true;
        h.progress=value;h.dueHistory|=1;if(value==h.target)h.doneHistory|=1;else h.doneHistory&=uint16_t(~1u);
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
        questClaimed=true;if(weeklyDays<7)++weeklyDays;reward(p,40,50);changed();return true;
    }
    bool setReminder(unsigned i,uint32_t minute){
        if(i>=WORK_SLOTS||!habits[i].title[0]||minute>1440)return false;
        if(habits[i].reminder!=minute){habits[i].reminder=uint16_t(minute);changed();}return true;
    }
    int dueReminder(uint32_t d,unsigned minute){
        if(!today(d)||minute>=1440)return -1;
        for(unsigned i=0;i<WORK_SLOTS;i++){Habit& h=habits[i];if(scheduled(h,d)&&h.progress<h.target&&h.reminder<=minute&&h.remindedDay!=d){h.remindedDay=d;changed();return int(i);}}
        return -1;
    }
    bool correctHistory(unsigned i,unsigned offset,bool complete,uint32_t d){
        if(!today(d)||i>=WORK_SLOTS||offset<1||offset>=14||!habits[i].title[0])return false;
        Habit& h=habits[i];uint16_t bit=uint16_t(1u<<offset);
        if(!(h.dueHistory&bit))return false;
        uint16_t old=h.doneHistory;if(complete)h.doneHistory|=bit;else h.doneHistory&=uint16_t(~bit);
        if(old!=h.doneHistory)changed();
        return true;
    }
    bool claimWeekly(uint32_t d,Pet& p){
        if(!today(d)||weeklyClaimed||weeklyDays<5)return false;
        weeklyClaimed=true;reward(p,100,150);changed();return true;
    }
    bool buy(unsigned i,Pet& p){
        uint32_t price=shopPrice(i);if(!price)return false;
        uint8_t bit=uint8_t(1u<<i);if(owned&bit)return true;
        if(p.coins<price)return false;
        p.coins-=price;owned|=bit;equipped|=bit;changed();return true;
    }
    bool equip(unsigned i,bool on){
        if(!shopPrice(i))return false;
        uint8_t bit=uint8_t(1u<<i);if(!(owned&bit))return false;
        uint8_t old=equipped;if(on)equipped|=bit;else equipped&=uint8_t(~bit);if(old!=equipped)changed();return true;
    }
    bool pauseFocus(uint32_t now){
        if(!now||!focusDeadline||now>=focusDeadline)return false;
        focusPaused=focusDeadline-now;focusDeadline=0;changed();return true;
    }
    bool resumeFocus(uint32_t now,uint32_t d){
        if(!today(d)||!now||!focusPaused||now>UINT32_MAX-focusPaused)return false;
        focusDeadline=now+focusPaused;focusPaused=0;changed();return true;
    }
    bool startFocus(uint32_t now,uint32_t d,uint32_t minutes){
        if(!today(d)||!now||focusDeadline||focusPaused||minutes<1||minutes>120||now>UINT32_MAX-minutes*60)return false;
        focusMinutes=minutes;focusDeadline=now+minutes*60;changed();return true;
    }
    bool cancelFocus(){if(!focusDeadline&&!focusPaused)return false;focusDeadline=focusMinutes=focusPaused=0;changed();return true;}
    bool finishFocus(uint32_t now,uint32_t d,Pet& p){
        if(!today(d)||!focusDeadline||now<focusDeadline)return false;
        focusDeadline=focusMinutes=0;
        if(focusRewards<4){++focusRewards;reward(p,25,30);}
        changed();return true;
    }
    bool valid()const{
        if(habitRewards>8||taskRewards>8||focusRewards>4||focusMinutes>120||bool(focusDeadline||focusPaused)!=bool(focusMinutes)||(focusDeadline&&focusPaused)||focusPaused>focusMinutes*60||weeklyDays>7||owned>SHOP_MASK||(equipped&~owned))return false;
        for(const auto& h:habits)if(h.title[0]&&(!validTitle(h.title)||h.kind>2||!h.days||h.days>127||!h.target||h.target>9999||(h.kind==0&&h.target!=1)||h.progress>h.target||h.lastCompleted>day||h.reminder>1440||h.remindedDay>day||h.dueHistory>HISTORY_MASK||(h.doneHistory&~h.dueHistory)))return false;
        for(const auto& t:tasks)if(t.title[0]&&!validTitle(t.title))return false;
        return true;
    }
};
// V4 snapshot is a nested V3 pet record plus explicitly encoded productivity and outer CRC.
// Each habit 43 bytes, task 26 bytes, header 20 bytes. No raw ABI serialization.
constexpr size_t V4_WORLD_SIZE=56+20+WORK_SLOTS*(43+26)+4;
constexpr size_t WORLD_SAVE_SIZE=V4_WORLD_SIZE+16+WORK_SLOTS*10+4;
inline void encodeV4(const Pet& pet,const Productivity& w,uint32_t seq,uint8_t (&b)[V4_WORLD_SIZE]){
    uint8_t old[SAVE_SIZE];encodeSave(pet,seq,old);std::memcpy(b,old,SAVE_SIZE);
    uint8_t* q=b+SAVE_SIZE;
    write32(q,w.day);write32(q+4,w.revision);write32(q+8,w.focusDeadline);write32(q+12,w.focusDeadline?w.focusMinutes:0);
    q[16]=w.habitRewards;q[17]=w.taskRewards;q[18]=w.focusRewards;q[19]=w.questClaimed; q+=20;
    for(const auto& h:w.habits){std::memcpy(q,h.title,TITLE_SIZE);q[25]=h.kind;q[26]=h.days;write32(q+27,h.target);write32(q+31,h.progress);write32(q+35,h.lastCompleted);write32(q+39,h.streak);q+=43;}
    for(const auto& t:w.tasks){std::memcpy(q,t.title,TITLE_SIZE);q[25]=t.done;q+=26;}
    write32(q,saveCRC(b,V4_WORLD_SIZE-4));
}
inline bool decodeV4(const uint8_t* b,size_t n,Pet& pet,Productivity& w,uint32_t& seq){
    if(n!=V4_WORLD_SIZE||read32(b+n-4)!=saveCRC(b,n-4))return false;
    Pet p;uint32_t s=0;if(!decodeSave(b,SAVE_SIZE,p,s))return false;
    Productivity v;const uint8_t* q=b+SAVE_SIZE;
    v.day=read32(q);v.revision=read32(q+4);v.focusDeadline=read32(q+8);v.focusMinutes=read32(q+12);
    v.habitRewards=q[16];v.taskRewards=q[17];v.focusRewards=q[18];if(q[19]>1)return false;v.questClaimed=q[19]!=0;q+=20;
    for(auto& h:v.habits){std::memcpy(h.title,q,TITLE_SIZE);if(h.title[24])return false;h.kind=q[25];h.days=q[26];h.target=read32(q+27);h.progress=read32(q+31);h.lastCompleted=read32(q+35);h.streak=read32(q+39);q+=43;}
    for(auto& t:v.tasks){std::memcpy(t.title,q,TITLE_SIZE);if(t.title[24]||q[25]>1)return false;t.done=q[25]!=0;q+=26;}
    if(!v.valid())return false;
    v.week=v.day?weekStart(v.day):0;v.weeklyDays=v.questClaimed?1:0;
    for(auto& h:v.habits)if(v.day&&scheduled(h,v.day)){h.dueHistory=1;h.doneHistory=h.progress==h.target?1:0;}
    pet=p;w=v;seq=s;return true;
}
inline void put16(uint8_t* p,uint16_t n){p[0]=uint8_t(n);p[1]=uint8_t(n>>8);}
inline uint16_t get16(const uint8_t* p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
inline void encodeWorld(const Pet& pet,const Productivity& w,uint32_t seq,uint8_t (&b)[WORLD_SAVE_SIZE]){
    uint8_t old[V4_WORLD_SIZE];encodeV4(pet,w,seq,old);std::memcpy(b,old,sizeof(old));uint8_t* q=b+V4_WORLD_SIZE;
    write32(q,w.focusPaused);write32(q+4,w.focusMinutes);write32(q+8,w.week);
    q[12]=w.weeklyDays;q[13]=w.weeklyClaimed;q[14]=w.owned;q[15]=w.equipped;q+=16;
    for(const auto& h:w.habits){put16(q,h.dueHistory);put16(q+2,h.doneHistory);put16(q+4,h.reminder);write32(q+6,h.remindedDay);q+=10;}
    write32(q,saveCRC(b,WORLD_SAVE_SIZE-4));
}
inline bool decodeWorld(const uint8_t* b,size_t n,Pet& pet,Productivity& w,uint32_t& seq){
    if(n==V4_WORLD_SIZE)return decodeV4(b,n,pet,w,seq);
    if(n!=WORLD_SAVE_SIZE||read32(b+n-4)!=saveCRC(b,n-4))return false;
    Pet p;Productivity v;uint32_t s;if(!decodeV4(b,V4_WORLD_SIZE,p,v,s))return false;
    const uint8_t* q=b+V4_WORLD_SIZE;v.focusPaused=read32(q);v.focusMinutes=read32(q+4);v.week=read32(q+8);
    v.weeklyDays=q[12];if(q[13]>1)return false;v.weeklyClaimed=q[13]!=0;v.owned=q[14];v.equipped=q[15];q+=16;
    for(auto& h:v.habits){h.dueHistory=get16(q);h.doneHistory=get16(q+2);h.reminder=get16(q+4);h.remindedDay=read32(q+6);q+=10;}
    if(!v.valid()||(v.day&&v.week!=weekStart(v.day)))return false;
    pet=p;w=v;seq=s;return true;
}
}
