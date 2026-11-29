#pragma once
#include "Pet.h"
#include "SpriteArt.h"
namespace pocketpal {
enum class Activity:uint8_t { Idle, Explore, Groom, Read, Garden, Eat, Sleep, Curious, Cuddle, Play };
inline const char* activityName(Activity a){
    switch(a){case Activity::Explore:return "Exploring";case Activity::Groom:return "Grooming";case Activity::Read:return "Reading";case Activity::Garden:return "Gardening";case Activity::Eat:return "Eating";case Activity::Sleep:return "Sleeping";case Activity::Curious:return "Looking around";case Activity::Cuddle:return "Feeling loved";case Activity::Play:return "Playing";default:return "Relaxing";}
}
inline Pose activityPose(Activity a){
    switch(a){case Activity::Explore:case Activity::Play:return Pose::Hop;case Activity::Groom:return Pose::Groom;case Activity::Read:return Pose::Read;case Activity::Garden:return Pose::Garden;case Activity::Eat:return Pose::Eat;case Activity::Sleep:return Pose::Sleep;case Activity::Curious:return Pose::Curious;case Activity::Cuddle:return Pose::Happy;default:return Pose::Idle;}
}
class Life {
    uint32_t started=0,duration=0,seed=1;
    bool initialized=false;
    Activity current=Activity::Idle;
    uint32_t random(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
    void enter(Activity a,uint32_t now,uint32_t span){current=a;started=now;duration=span;initialized=true;}
public:
    void begin(uint32_t now,uint32_t entropy){seed=entropy?entropy:1;enter(Activity::Idle,now,2500);}
    Activity activity()const{return current;}
    uint32_t elapsed(uint32_t now)const{return now-started;}
    void greet(uint32_t now){enter(Activity::Cuddle,now,3500);}
    void react(Action a,uint32_t now){
        switch(a){case Action::Feed:enter(Activity::Eat,now,4500);break;case Action::Pet:enter(Activity::Cuddle,now,3000);break;case Action::Play:enter(Activity::Play,now,5000);break;case Action::Rest:enter(Activity::Sleep,now,12000);break;}
    }
    void tick(const Pet& pet,uint32_t now,bool night){
        if(!initialized)begin(now,1);
        if(elapsed(now)<duration)return;
        if(pet.energy<=35){enter(Activity::Sleep,now,14000);return;}
        if(pet.fullness<=35){enter(Activity::Eat,now,7000);return;}
        static const Activity choices[]={Activity::Idle,Activity::Explore,Activity::Groom,Activity::Read,Activity::Garden,Activity::Curious,Activity::Eat,Activity::Sleep};
        Activity a=night&&random()%3!=0?Activity::Sleep:choices[random()%8];
        if(!night&&random()%4==0){unsigned best=0;for(unsigned i=1;i<4;i++)if(pet.traits[i]>pet.traits[best])best=i;
            if(pet.traits[best]>=3){static const Activity favorites[]={Activity::Cuddle,Activity::Explore,Activity::Garden,Activity::Sleep};a=favorites[best];}}
        if(a==current&&!night)a=Activity::Idle==current?Activity::Curious:Activity::Idle;
        enter(a,now,a==Activity::Sleep?18000:5000+random()%7000);
    }
    uint8_t frame(uint32_t now)const{
        uint32_t t=elapsed(now);
        Pose p=activityPose(current);
        if(p==Pose::Idle&&t%4200<180)p=Pose::Blink;
        return spriteIndex(p,uint8_t((t/(p==Pose::Hop?230:600))&1));
    }
    int position(uint32_t now)const{
        if(current==Activity::Explore||current==Activity::Play){uint32_t t=elapsed(now)/100;int v=int(t%32);return 44+(v<16?v:32-v);}
        if(current==Activity::Garden)return 34;
        if(current==Activity::Read)return 55;
        if(current==Activity::Sleep)return 62;
        return 44;
    }
};
inline const char* growthStage(const Pet& p){
    if(p.ageMinutes>=30u*1440&&p.xp>=500)return "Mature";
    if(p.ageMinutes>=10u*1440&&p.xp>=150)return "Adult";
    if(p.ageMinutes>=3u*1440&&p.xp>=30)return "Young";
    return "Baby";
}
inline const char* personality(const Pet& p){
    unsigned best=0;for(unsigned i=1;i<4;i++)if(p.traits[i]>p.traits[best])best=i;
    if(p.traits[best]<3)return "Still discovering";
    static const char* names[]={"Affectionate","Explorer","Curious","Cozy"};return names[best];
}
}
