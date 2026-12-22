#pragma once
#include <stdint.h>
namespace pocketpal {
enum class Effect:uint8_t {Silent,Tick,Click,Knock,Error,Heartbeat,Celebrate,Soft,Munch,Depart,Water,Craft,Bite,FocusDone,Reminder,TiltArm,TiltStep,TiltBlocked,Nav,Count};
enum class FeedbackSource:uint8_t {Button,Web,Ambient,Preview};
struct HapticSettings {
    bool enabled=true,web=true,ambient=true,quiet=true,instant=false;
    uint8_t intensity=100,profile=2,kick=20;
    uint16_t center=1500,amplitude=350;
    bool valid()const{return intensity>=10&&intensity<=100&&profile<=2&&(kick==20||kick==40||kick==60)&&center>=1400&&center<=1600&&amplitude>=50&&amplitude<=400;}
};
inline const char* effectName(Effect e){static const char* n[]={"Off","Tick","Click","Knock","Error","Heartbeat","Celebrate","Soft landing","Munch","Departure","Water","Craft","Fish bite","Focus complete","Reminder","Tilt ready","Tilt step","Tilt blocked","Section"};return unsigned(e)<unsigned(Effect::Count)?n[unsigned(e)]:"Unknown";}
struct Pulse {int8_t scale;uint16_t ms;};
struct Pattern {Pulse steps[6];uint8_t count,priority;};
inline Pattern pattern(Effect e){
    switch(e){
    case Effect::Tick:return {{{100,20},{0,40}},2,1};
    case Effect::Click:return {{{100,40},{0,60}},2,2};
    case Effect::Knock:return {{{100,40},{-100,20},{0,80}},3,3};
    case Effect::Error:return {{{100,20},{0,60},{-100,20},{0,60}},4,3};
    case Effect::Heartbeat:return {{{100,20},{0,60},{80,20},{0,80}},4,2};
    case Effect::Celebrate:return {{{85,20},{0,60},{100,20},{0,60},{-100,40},{0,80}},6,4};
    case Effect::Soft:return {{{75,20},{0,60}},2,1};
    case Effect::Munch:return {{{90,20},{0,60},{90,20},{0,60}},4,2};
    case Effect::Depart:return {{{85,20},{0,100},{45,20},{0,100}},4,2};
    case Effect::Water:return {{{75,20},{0,60},{100,20},{0,60}},4,2};
    case Effect::Craft:return {{{85,20},{0,100},{85,20},{0,100},{100,20},{0,120}},6,3};
    case Effect::Bite:return {{{100,20},{0,80},{-70,20},{0,120}},4,4};
    case Effect::FocusDone:return {{{100,40},{0,160},{65,20},{0,160},{100,40},{0,140}},6,5};
    case Effect::Reminder:return {{{100,40},{0,140},{100,40},{0,80}},4,4};
    default:return {{{0,0}},0,0};
    }
}
inline bool feedbackAllowed(const HapticSettings& s,FeedbackSource src,bool quiet,bool focus,Effect e){
    if(!s.enabled||e==Effect::Silent||e>=Effect::Count)return false;
    if(src==FeedbackSource::Preview)return !focus;
    if(src==FeedbackSource::Web&&!s.web)return false;
    if(src==FeedbackSource::Ambient&&(!s.ambient||focus||(s.quiet&&quiet)))return false;
    return true;
}
// Sole owner of PWM is a dedicated hardware task; portable scheduler receives monotonic ms.
// No queued stale clicks. Higher priority may interrupt only after current kick returns to neutral.
class HapticEngine {
    Pattern active{};uint8_t step=0;uint32_t at=0,last=0,window=0;unsigned used=0;
    bool running=false,initialized=false,windowSet=false;
    Effect waiting=Effect::Silent;uint32_t waitingAt=0;
    HapticSettings settings{};
    unsigned duration(Pulse p)const{return p.scale?unsigned(p.ms>settings.kick?p.ms:settings.kick):p.ms;}
    unsigned width(Pulse p)const{
        int gain=settings.profile==0?65:settings.profile==2?115:100;
        int d=int(settings.amplitude)*int(settings.intensity)*gain*int(p.scale)/1000000;
        int u=int(settings.center)+d;return unsigned(u<1100?1100:u>1900?1900:u);
    }
    template<class Driver> void neutral(Driver& d){d.write(settings.center);}
public:
    bool busy()const{return running;}
    template<class Driver> void configure(const HapticSettings& s,Driver& d){
        settings=s;running=false;waiting=Effect::Silent;initialized=false;d.off();
    }
    template<class Driver> bool request(Effect e,uint32_t now,Driver& d){
        if(!settings.enabled||e==Effect::Silent||e>=Effect::Count)return false;
        Pattern p=pattern(e);
        if(running&&active.steps[step].scale==0&&p.priority>active.priority){running=false;initialized=false;waiting=Effect::Silent;}
        if(running){if(p.priority>active.priority&&(waiting==Effect::Silent||p.priority>pattern(waiting).priority)){waiting=e;waitingAt=now;}return false;}
        if(initialized&&uint32_t(now-last)<30){if(p.priority>=4&&(waiting==Effect::Silent||p.priority>pattern(waiting).priority)){waiting=e;waitingAt=now;}return false;}
        if(!windowSet||uint32_t(now-window)>=5000){window=now;used=0;windowSet=true;}
        unsigned cost=0;for(unsigned i=0;i<p.count;i++)if(p.steps[i].scale)cost+=duration(p.steps[i]);
        if(used+cost>640)return false;
        used+=cost;
        active=p;step=0;at=now;running=true;initialized=true;
        d.write(width(p.steps[0]));return true;
    }
    template<class Driver> void tick(uint32_t now,Driver& d){
        if(!running)return;
        if(uint32_t(now-at)<duration(active.steps[step]))return;
        // Do not replay missed edges after a delayed scheduler wake.
        if(uint32_t(now-at)>duration(active.steps[step])+50){stop(now,d);return;}
        if(++step>=active.count){stop(now,d);return;}
        at=now;d.write(width(active.steps[step]));
    }
    template<class Driver> void stop(uint32_t now,Driver& d){
        running=false;last=now;neutral(d);
    }
    template<class Driver> void idle(uint32_t now,Driver& d){
        if(running)return;
        if(waiting!=Effect::Silent&&uint32_t(now-last)>=30){Effect e=waiting;waiting=Effect::Silent;if(uint32_t(now-waitingAt)<=850&&request(e,now,d))return;}
        if(initialized&&uint32_t(now-last)>=300)d.off();
    }
};
}
