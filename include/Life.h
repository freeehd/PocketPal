#pragma once
#include <math.h>
#include "Pet.h"
#include "SpriteArt.h"
namespace pocketpal {
enum class Activity:uint8_t { Idle, Explore, Groom, Read, Garden, Eat, Sleep, Curious, Cuddle, Play, Stretch, Yawn, Loaf, Preview };
inline const char* activityName(Activity a){
    switch(a){case Activity::Explore:return "Exploring";case Activity::Groom:return "Grooming";case Activity::Read:return "Reading";case Activity::Garden:return "Gardening";case Activity::Eat:return "Eating";case Activity::Sleep:return "Sleeping";case Activity::Curious:return "Looking around";case Activity::Cuddle:return "Feeling loved";case Activity::Play:return "Playing";case Activity::Stretch:return "Stretching";case Activity::Yawn:return "Yawning";case Activity::Loaf:return "Loafing";case Activity::Preview:return "Preview";default:return "Relaxing";}
}
// Continuous 0..2 px breath. The approved clips change pose roughly once a
// second, which reads as a frozen sprite; this keeps the silhouette moving
// between keys without new art and without touching any clip timing.
inline int breathOffset(uint32_t ms){
    const float phase=float(ms%4200u)/4200.0f;
    const float s=sinf(phase*6.2831853f);
    return s>0.55f?2:(s>-0.20f?1:0);
}

struct MotionSample {uint8_t frame;int8_t lift;uint8_t travel;uint8_t step;};
inline MotionSample sampleClip(Clip clip,uint32_t ms){
    const AnimClip& c=clipData(clip);
    if(ms>=c.total)ms=c.total-1;
    for(uint8_t i=0;i<c.count;i++){
        const AnimStep& k=c.steps[i];
        if(ms<k.ms){
            int travel=k.travel,lift=k.lift;
            if(i+1<c.count){
                const AnimStep& next=c.steps[i+1];
                travel+=(int(next.travel)-travel)*int(ms)/int(k.ms);
                int d=(int(next.lift)-lift)*int(ms);
                lift+=(d>=0?d+int(k.ms)/2:d-int(k.ms)/2)/int(k.ms);
            }
            return {k.frame,int8_t(lift),uint8_t(travel),i};
        }
        ms-=k.ms;
    }
    const AnimStep& k=c.steps[c.count-1];return {k.frame,k.lift,k.travel,uint8_t(c.count-1)};
}
class Life {
    uint32_t started=0,span=0,clipAt=0,seed=1,serial=0;
    bool initialized=false,moving=false,previewing=false,pendingCare=false,focusWanted=false,focusReading=false;
    Action queuedCare=Action::Pet;
    Activity current=Activity::Idle;
    Clip clip=Clip::Idle,previewClip=Clip::Idle;
    int anchor=44,from=44,to=44,destination=44;
    uint32_t random(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
    static int bounded(int x){return x<24?24:x>72?72:x;}
    void setClip(Clip c,uint32_t now){clip=c;clipAt=now;++serial;}
    void hopToward(uint32_t now){
        from=anchor;int delta=destination-anchor;
        to=anchor+(delta>16?16:delta< -16?-16:delta);
        moving=from!=to;setClip(Clip::Hop,now);
    }
    Clip idleVariant(){static const Clip variants[]={Clip::Idle,Clip::Idle,Clip::Blink,Clip::Ear,Clip::Sniff,Clip::Look,Clip::Listen,Clip::Shake,Clip::Tail,Clip::Sneeze,Clip::Peek,Clip::DoubleBlink,Clip::EarLeft,Clip::EarRight,Clip::Drowse,Clip::WatchWindow,Clip::BackGlance};return variants[random()%(sizeof(variants)/sizeof(variants[0]))];}
    Clip primary(Activity a){
        switch(a){case Activity::Groom:return Clip::Groom;case Activity::Read:return Clip::Read;case Activity::Garden:return Clip::Garden;case Activity::Eat:return Clip::Eat;case Activity::Sleep:return Clip::SleepDown;case Activity::Curious:{static const Clip variants[]={Clip::Curious,Clip::Surprise,Clip::Listen};return variants[random()%3];}case Activity::Cuddle:return Clip::Happy;case Activity::Play:return Clip::Binky;case Activity::Stretch:return Clip::Stretch;case Activity::Yawn:return Clip::Yawn;case Activity::Loaf:return Clip::SoftSettle;case Activity::Explore:return Clip::Sniff;default:return idleVariant();}
    }
    void startActivity(Activity a,uint32_t now,uint32_t duration,int target){
        anchor=position(now);from=to=anchor;moving=false;previewing=false;
        bool wasSleeping=clip==Clip::Sleep||clip==Clip::SleepDown||clip==Clip::Loaf||clip==Clip::Flop||clip==Clip::Dream||clip==Clip::LoafAlert||clip==Clip::LoafBlink||clip==Clip::SleepSigh||clip==Clip::SoftSettle;
        current=a;started=now;span=duration;destination=bounded(target);initialized=true;
        if(wasSleeping&&a!=Activity::Sleep&&a!=Activity::Loaf){bool loaf=clip==Clip::Loaf||clip==Clip::LoafAlert||clip==Clip::LoafBlink||clip==Clip::SoftSettle;setClip(loaf?Clip::SlowRise:Clip::Wake,now);return;}
        if(destination!=anchor){hopToward(now);return;}
        if(wasSleeping&&a==Activity::Sleep){setClip(Clip::Sleep,now);return;}
        setClip(primary(a),now);
    }
    void nextClip(uint32_t now){
        if(moving){anchor=to;moving=false;from=to=anchor;if(previewing){if(elapsed(now)<span){destination=anchor>=48?anchor-16:anchor+16;hopToward(now);return;}previewing=false;current=Activity::Idle;started=now;span=1000;setClip(Clip::Idle,now);return;}if(anchor!=destination){hopToward(now);return;}setClip(primary(current),now);return;}
        if(previewing){setClip(previewClip,now);return;}
        if((clip==Clip::Wake||clip==Clip::SlowRise)&&anchor!=destination){hopToward(now);return;}
        if(current==Activity::Sleep){if(clip==Clip::Sleep&&random()%5==0)setClip(random()%2?Clip::Dream:Clip::SleepSigh,now);else setClip(Clip::Sleep,now);return;}
        if(current==Activity::Cuddle){static const Clip v[]={Clip::Nuzzle,Clip::HappySway,Clip::CuddleRest,Clip::Wave,Clip::Shy};setClip(v[random()%5],now);return;}
        if(current==Activity::Play){static const Clip v[]={Clip::TinyHop,Clip::Binky,Clip::HappySway,Clip::Dance};setClip(v[random()%4],now);return;}
        if(current==Activity::Explore){setClip(clip==Clip::Sniff?(random()%2?Clip::Look:Clip::Dig):Clip::Sniff,now);return;}
        if(current==Activity::Groom){setClip(clip==Clip::Groom?Clip::PawWash:Clip::Groom,now);return;}
        if(current==Activity::Eat){setClip(clip==Clip::Eat?Clip::SnackPause:Clip::Eat,now);return;}
        if(current==Activity::Loaf){setClip(clip==Clip::Loaf?(random()%2?Clip::LoafAlert:Clip::LoafBlink):Clip::Loaf,now);return;}
        if(current==Activity::Read){setClip(clip==Clip::Read?Clip::PageTurn:Clip::Read,now);return;}
        if(current==Activity::Garden){setClip(clip==Clip::Garden?Clip::WaterPause:Clip::Garden,now);return;}
        setClip(primary(current),now);
    }
public:
    void begin(uint32_t now,uint32_t entropy){seed=entropy?entropy:1;anchor=from=to=destination=44;moving=false;previewing=false;pendingCare=false;focusWanted=focusReading=false;initialized=true;current=Activity::Idle;started=now;span=4500;setClip(Clip::Idle,now);}
    Activity activity()const{return current;}
    uint32_t elapsed(uint32_t now)const{return now-started;}
    Clip animation()const{return clip;}
    uint32_t animationSerial()const{return serial;}
    uint32_t phase(uint32_t now)const{uint32_t t=now-clipAt;uint32_t total=clipData(clip).total;return t<total?t:total-1;}
    MotionSample sample(uint32_t now)const{return sampleClip(clip,phase(now));}
    uint8_t frame(uint32_t now)const{return sample(now).frame;}
    int position(uint32_t now)const{return moving?from+(to-from)*int(sample(now).travel)/100:anchor;}
    int moveFrom()const{return moving?from:anchor;}
    int moveTo()const{return moving?to:anchor;}
    bool facingLeft()const{return moving&&to>from;}
    void greet(uint32_t now){if(focusWanted)return;startActivity(Activity::Cuddle,now,4500,position(now));}
    // A completed focus session gets a distinct playful celebration rather
    // than the generic greeting used for routine affection/rewards.
    void focusComplete(uint32_t now){
        focusWanted=false;focusReading=false;pendingCare=false;
        startActivity(Activity::Play,now,6500,position(now));
    }
    // Completion reactions are intentionally brief and distinct by work type.
    void workComplete(bool habit,uint32_t now){
        if(focusWanted)return;
        startActivity(habit?Activity::Cuddle:Activity::Play,now,habit?3000:4200,position(now));
    }
    // A due reminder is a brief attention cue, never a persistent needy state.
    void reminderDue(uint32_t now){
        if(focusWanted)return;
        startActivity(Activity::Curious,now,1700,position(now));setClip(Clip::Listen,now);
    }
    void react(Action a,uint32_t now){
        if(focusWanted)return;
        // Care stats are applied by the caller immediately; finish airborne motion before changing pose.
        if(sample(now).lift<0){queuedCare=a;pendingCare=true;return;}
        pendingCare=false;int x=position(now);
        switch(a){case Action::Feed:startActivity(Activity::Eat,now,4500,x);break;case Action::Pet:startActivity(Activity::Cuddle,now,3600,x);break;case Action::Play:startActivity(Activity::Play,now,5500,x);break;case Action::Rest:startActivity(Activity::Sleep,now,16000,x);break;}
        // Direct touch must be acknowledged immediately, even if the rabbit was asleep.
        if(a!=Action::Rest&&(clip==Clip::Wake||clip==Clip::SlowRise)){setClip(primary(current),now);}
    }
    // 0 while a preview is running, 0xFFFFFFFF when nothing is previewing. The
    // renderer uses this for the anticipation crouch before a care reaction.
    uint32_t previewAge(uint32_t now)const{return previewing?uint32_t(now-started):0xFFFFFFFFu;}
    void preview(Clip c,uint32_t now){
        if(focusWanted)return;
        pendingCare=false;anchor=position(now);from=to=destination=anchor;moving=false;previewing=true;current=Activity::Preview;started=now;span=6000;previewClip=c;if(c==Clip::Hop){destination=anchor>=48?anchor-16:anchor+16;hopToward(now);}else setClip(c,now);
    }
    void setFocus(bool active,uint32_t now){
        focusWanted=active;
        if(!active&&focusReading){focusReading=false;startActivity(Activity::Idle,now,1200,position(now));}
    }
    // Pausing is intentionally different from ending a session: the rabbit
    // looks up from its book, then settles back into its ordinary behaviour.
    void setFocusPaused(bool paused,uint32_t now){
        if(!paused)return;
        focusWanted=false;
        if(focusReading){focusReading=false;startActivity(Activity::Curious,now,1900,position(now));setClip(Clip::Listen,now);}
    }
    void tick(const Pet& pet,uint32_t now,bool night){
        if(!initialized)begin(now,1);
        if(focusWanted){
            if(!focusReading){if(sample(now).lift<0)return;pendingCare=false;anchor=position(now);from=to=destination=anchor;moving=previewing=false;current=Activity::Read;focusReading=true;started=now;setClip(Clip::Read,now);}
            else if(now-clipAt>=clipData(clip).total)setClip(clip==Clip::Read?Clip::PageTurn:Clip::Read,now);
            return;
        }
        if(pendingCare&&sample(now).lift==0){Action a=queuedCare;pendingCare=false;react(a,now);return;}
        // Finish the current short clip before selecting a new autonomous action.
        if(now-clipAt<clipData(clip).total)return;
        if(moving||elapsed(now)<span){nextClip(now);return;}
        if(pet.energy<=35){startActivity(Activity::Sleep,now,14000,68);return;}
        if(pet.fullness<=35){startActivity(Activity::Eat,now,7000,position(now));return;}
        static const Activity choices[]={Activity::Idle,Activity::Explore,Activity::Groom,Activity::Read,Activity::Garden,Activity::Curious,Activity::Eat,Activity::Sleep,Activity::Stretch,Activity::Yawn,Activity::Loaf};
        Activity a=night&&random()%3!=0?Activity::Sleep:choices[random()%11];
        if(!night&&random()%4==0){unsigned best=0;for(unsigned i=1;i<4;i++)if(pet.traits[i]>pet.traits[best])best=i;if(pet.traits[best]>=3){static const Activity favorites[]={Activity::Cuddle,Activity::Explore,Activity::Garden,Activity::Sleep};a=favorites[best];}}
        if(a==current&&!night)a=Activity::Idle==current?Activity::Curious:Activity::Idle;
        int target=position(now);
        if(a==Activity::Explore)target=target<48?68:26;
        else if(a==Activity::Garden)target=26;
        else if(a==Activity::Sleep)target=68;
        else if(a==Activity::Read)target=48;
        startActivity(a,now,a==Activity::Sleep?18000:6500+random()%6000,target);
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
