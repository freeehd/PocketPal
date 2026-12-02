#pragma once

// Motion preferences, pure UI wording helpers, and the 60 Hz kinetic UI rig.
//
// Kept free of Arduino and U8g2 so the settings codec, sensitivity mapping,
// input-hint rules, 2D gimbal geometry, and spring-damper settle guarantees are
// covered by tests/motion_ui_test.cpp on the host. Preferences live in their own
// versioned `motion-v1` record: the V8 gameplay save is never touched.
// MotionRig consumes only MotionCore's bounded pose and semantic event state.

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include "MotionCore.h"
#include "SaveCodec.h"

namespace pocketpal {

struct MotionSettings {
    bool enabled=true;
    uint8_t sensitivity=1;              // 0 gentle, 1 balanced, 2 quick
    bool valid()const{ return sensitivity<=2; }
};

enum : size_t { MOTION_PREFS_SIZE=8 };

inline void encodeMotion(const MotionSettings& s,uint8_t* b){
    for(size_t i=0;i<MOTION_PREFS_SIZE;i++) b[i]=0;
    b[0]=s.enabled?1:0; b[1]=s.sensitivity; b[2]=2;
    write32(b+4,saveCRC(b,4));
}
inline bool decodeMotion(const uint8_t* b,size_t n,MotionSettings& out){
    if(n!=MOTION_PREFS_SIZE||(b[2]!=1&&b[2]!=2)||read32(b+4)!=saveCRC(b,4)) return false;
    MotionSettings s; s.enabled=(b[0]&1)!=0; s.sensitivity=b[1];
    if(b[2]==1&&s.sensitivity==2) s.sensitivity=1;
    if(!s.valid()) return false;
    out=s; return true;
}

struct MotionTuning { float enterDeg; float exitDeg; uint32_t settleMs; };
inline MotionTuning motionTuning(uint8_t level){
    switch(level){
        case 0:  return MotionTuning{16.0f, 7.0f, 180};
        case 2:  return MotionTuning{9.0f, 4.0f, 100};
        default: return MotionTuning{12.0f, 5.0f, 120};
    }
}
inline const char* motionSensitivityName(uint8_t level){
    return level==0?"Gentle":level==2?"Quick":"Balanced";
}

enum class MotionInputState : uint8_t { Absent, Off, Arming, Ready, Gated };

inline MotionInputState motionInputState(bool transportReady,bool enabled,bool armed,bool navAllowed){
    if(!transportReady) return MotionInputState::Absent;
    if(!enabled) return MotionInputState::Off;
    if(!armed) return MotionInputState::Arming;
    if(!navAllowed) return MotionInputState::Gated;
    return MotionInputState::Ready;
}

inline const char* motionStateLabel(MotionInputState s){
    switch(s){
        case MotionInputState::Absent: return "No sensor";
        case MotionInputState::Off:    return "Motion off";
        case MotionInputState::Arming: return "Centring";
        case MotionInputState::Gated:  return "Focus paused";
        default:                       return "Ready";
    }
}

inline const char* motionBrowseHint(MotionInputState s){
    return s==MotionInputState::Ready?"Tilt L/R":"1 Next";
}

inline const char* motionDialHint(MotionInputState s){
    return s==MotionInputState::Ready?"Tilt +/-5m / 2x start":"1 dial / 2x start";
}

inline void motionProgressLabel(MotionInputState s,unsigned done,unsigned need,char* out,size_t n){
    if(s==MotionInputState::Arming&&need) snprintf(out,n,"Centring %u/%u",done,need);
    else snprintf(out,n,"%s",motionStateLabel(s));
}

inline int motionSliderX(float degrees,int center,int halfWidth,float fullScaleDeg){
    if(halfWidth<0) halfWidth=0;
    if(!(fullScaleDeg>0.0f)||degrees!=degrees) return center;
    if(degrees>fullScaleDeg) degrees=fullScaleDeg;
    if(degrees<-fullScaleDeg) degrees=-fullScaleDeg;
    const float offset=degrees*float(halfWidth)/fullScaleDeg;
    return center+int(offset+(offset>=0.0f?0.5f:-0.5f));
}
inline unsigned motionHoldPercent(uint32_t elapsed,uint32_t required){
    if(!required||elapsed>=required) return 100;
    return unsigned((uint64_t(elapsed)*100u)/required);
}

// Single-intent dominant direction matching MotionCore's axis priority:
// roll > 0 => Right, roll < 0 => Left, pitch > 0 => Back (north), pitch < 0 => Forward (south).
enum class MotionDominantDir : uint8_t { None, Left, Right, Forward, Back };

inline MotionDominantDir motionDominantDir(float rollDeg,float pitchDeg,float deadzoneDeg=3.5f){
    if(rollDeg!=rollDeg||pitchDeg!=pitchDeg) return MotionDominantDir::None;
    const float ar=rollDeg<0.0f?-rollDeg:rollDeg;
    const float ap=pitchDeg<0.0f?-pitchDeg:pitchDeg;
    const float peak=ar>=ap?ar:ap;
    if(peak<deadzoneDeg) return MotionDominantDir::None;
    if(ar>=ap) return rollDeg>=0.0f?MotionDominantDir::Right:MotionDominantDir::Left;
    return pitchDeg>=0.0f?MotionDominantDir::Back:MotionDominantDir::Forward;
}

// Analog pull tension (0..100%) from quiet neutral (1.5 deg) up to enterDeg.
inline unsigned motionTensionPercent(float rollDeg,float pitchDeg,float enterDeg){
    if(!(enterDeg>1.5f)||rollDeg!=rollDeg||pitchDeg!=pitchDeg) return 0;
    const float ar=rollDeg<0.0f?-rollDeg:rollDeg;
    const float ap=pitchDeg<0.0f?-pitchDeg:pitchDeg;
    const float peak=ar>=ap?ar:ap;
    if(peak<=1.5f) return 0;
    if(peak>=enterDeg) return 100;
    return unsigned(((peak-1.5f)*100.0f)/(enterDeg-1.5f)+0.5f);
}

// Circularly clamped 2D gimbal projection: roll -> +X, pitch > 0 (back) -> -Y, pitch < 0 (forward) -> +Y.
inline void motionOrbXY(float rollDeg,float pitchDeg,int cx,int cy,int maxRadius,float fullScaleDeg,int& outX,int& outY){
    outX=cx; outY=cy;
    if(maxRadius<=0||!(fullScaleDeg>0.0f)||rollDeg!=rollDeg||pitchDeg!=pitchDeg) return;
    float nx=rollDeg/fullScaleDeg;
    float ny=-pitchDeg/fullScaleDeg;
    const float lenSq=nx*nx+ny*ny;
    if(lenSq>1.0f){
        const float inv=1.0f/sqrtf(lenSq);
        nx*=inv; ny*=inv;
    }
    const float px=nx*float(maxRadius);
    const float py=ny*float(maxRadius);
    outX=cx+int(px+(px>=0.0f?0.5f:-0.5f));
    outY=cy+int(py+(py>=0.0f?0.5f:-0.5f));
}

inline int motionRadiusPx(float degrees,int maxRadius,float fullScaleDeg){
    if(maxRadius<=1||!(fullScaleDeg>0.0f)||!(degrees>0.0f)) return 1;
    if(degrees>=fullScaleDeg) return maxRadius;
    const int r=int((degrees*float(maxRadius))/fullScaleDeg+0.5f);
    return r<1?1:(r>maxRadius?maxRadius:r);
}

inline const char* motionEventBanner(MotionEvent e){
    switch(e){
        case MotionEvent::TiltLeft:    return "<< LEFT";
        case MotionEvent::TiltRight:   return "RIGHT >>";
        case MotionEvent::TiltForward: return "v OPEN";
        case MotionEvent::TiltBack:    return "^ BACK";
        case MotionEvent::Pickup:      return "* IN HAND";
        case MotionEvent::PutDown:     return "~ SETTLED";
        case MotionEvent::FlipOver:    return "zZ FLIPPED";
        case MotionEvent::Unflip:      return "* AWAKE";
        case MotionEvent::Tap:         return "! TAP";
        case MotionEvent::DoubleTap:   return "!! 2x TAP";
        case MotionEvent::Shake:       return "~~ SHAKE";
        default:                       return "";
    }
}

// Symplectic second-order spring with deterministic snap-to-rest so stationary
// frames produce zero sub-pixel oscillation on dirty-tile displays.
struct MotionSpring {
    float pos;
    float vel;
    MotionSpring():pos(0.0f),vel(0.0f){}
    void reset(float v=0.0f){ pos=v; vel=0.0f; }
    void kick(float impulse){ vel+=impulse; }
    float step(float target,float dtSec,float omega=18.0f,float zeta=0.74f){
        if(target!=target) target=0.0f;
        if(!(dtSec>0.0f)) return pos;
        if(dtSec>0.05f) dtSec=0.05f;
        const float force=omega*omega*(target-pos)-2.0f*zeta*omega*vel;
        vel+=force*dtSec;
        pos+=vel*dtSec;
        const float diff=target-pos;
        if(diff<0.04f&&diff>-0.04f&&vel<0.15f&&vel>-0.15f){
            pos=target;
            vel=0.0f;
        }
        return pos;
    }
    bool settled(float target=0.0f)const{
        const float diff=target-pos;
        return diff<0.05f&&diff>-0.05f&&vel<0.16f&&vel>-0.16f;
    }
};

class MotionRig {
public:
    enum : uint8_t { TrailLen=4 };

private:
    MotionSpring orbRoll, orbPitch;
    MotionSpring sceneRoll, scenePitch;
    MotionSpring pendulum;
    MotionSpring enterSpring, exitSpring;
    float trailR[TrailLen], trailP[TrailLen];
    float prevRoll;
    uint32_t lastAt, lastTrailAt, pulseAt, seenEvents;
    MotionEvent pulseEvent;
    bool initialized;

    static int clampInt(int v,int lo,int hi){ return v<lo?lo:(v>hi?hi:v); }
    static int roundInt(float v){ return int(v+(v>=0.0f?0.5f:-0.5f)); }

public:
    MotionRig(){ reset(); }

    void reset(){
        orbRoll.reset(0.0f); orbPitch.reset(0.0f);
        sceneRoll.reset(0.0f); scenePitch.reset(0.0f);
        pendulum.reset(0.0f);
        enterSpring.reset(MotionCore::TiltEnterDeg);
        exitSpring.reset(MotionCore::TiltExitDeg);
        for(uint8_t i=0;i<TrailLen;i++){ trailR[i]=0.0f; trailP[i]=0.0f; }
        prevRoll=0.0f; lastAt=0; lastTrailAt=0; pulseAt=0; seenEvents=0;
        pulseEvent=MotionEvent::None; initialized=false;
    }

    static float clampFloat(float v,float lo,float hi){ return v<lo?lo:(v>hi?hi:v); }

    void tick(MotionInputState st,const MotionCore& mc,uint32_t now){
        if(!initialized){
            initialized=true;
            lastAt=lastTrailAt=now;
            seenEvents=mc.eventCount();
            enterSpring.reset(mc.enterThreshold());
            exitSpring.reset(mc.exitThreshold());
        }
        uint32_t dtMs=uint32_t(now-lastAt);
        lastAt=now;
        if(dtMs==0u) dtMs=16u;
        if(dtMs>80u) dtMs=80u;
        const float dt=float(dtMs)*0.001f;

        enterSpring.step(mc.enterThreshold(),dt,20.0f,0.78f);
        exitSpring.step(mc.exitThreshold(),dt,20.0f,0.78f);

        const bool live=(st==MotionInputState::Ready||st==MotionInputState::Gated)&&mc.baselineArmed();
        const float rawR=live?mc.rollAngle():0.0f;
        const float rawP=live?mc.pitchAngle():0.0f;

        if(mc.eventCount()!=seenEvents){
            seenEvents=mc.eventCount();
            const MotionEvent ev=mc.lastEvent();
            if(ev!=MotionEvent::None){
                pulseEvent=ev;
                pulseAt=now?now:1u;
                if(ev==MotionEvent::TiltLeft)        { orbRoll.kick(-38.0f); pendulum.kick(9.5f); }
                else if(ev==MotionEvent::TiltRight)  { orbRoll.kick(38.0f);  pendulum.kick(-9.5f); }
                else if(ev==MotionEvent::TiltForward){ orbPitch.kick(-38.0f); }
                else if(ev==MotionEvent::TiltBack)   { orbPitch.kick(38.0f); }
                else if(ev==MotionEvent::Tap)        { pendulum.kick(prevRoll>=0.0f?13.0f:-13.0f); }
                else if(ev==MotionEvent::DoubleTap)  { pendulum.kick(17.0f); }
                else if(ev==MotionEvent::Shake)      { pendulum.kick(24.0f); }
                else if(ev==MotionEvent::Pickup)     { orbPitch.kick(-18.0f); pendulum.kick(8.0f); }
            }
        }

        orbRoll.step(rawR,dt,22.0f,0.72f);
        orbPitch.step(rawP,dt,22.0f,0.72f);

        // 1.6 deg quiet-desk deadband ensures Burrow offsets snap to 0 at rest.
        const float quietR=(rawR<1.6f&&rawR>-1.6f)?0.0f:rawR;
        const float quietP=(rawP<1.6f&&rawP>-1.6f)?0.0f:rawP;
        sceneRoll.step(quietR,dt,14.0f,0.84f);
        scenePitch.step(quietP,dt,14.0f,0.84f);

        const float dRoll=rawR-prevRoll;
        prevRoll=rawR;
        if(live&&(dRoll>1.2f||dRoll<-1.2f))
            pendulum.kick(clampFloat(-dRoll*0.55f,-12.0f,12.0f));
        pendulum.step(clampFloat(quietR*0.13f,-3.0f,3.0f),dt,12.5f,0.40f);

        if(uint32_t(now-lastTrailAt)>=32u){
            lastTrailAt=now;
            for(int i=int(TrailLen)-1;i>0;--i){
                trailR[i]=trailR[i-1];
                trailP[i]=trailP[i-1];
            }
            trailR[0]=orbRoll.pos;
            trailP[0]=orbPitch.pos;
        }
    }

    float roll()const{ return orbRoll.pos; }
    float pitch()const{ return orbPitch.pos; }
    float enterDegVis()const{ return enterSpring.pos; }
    float exitDegVis()const{ return exitSpring.pos; }
    float trailRoll(unsigned idx)const{ return idx<TrailLen?trailR[idx]:orbRoll.pos; }
    float trailPitch(unsigned idx)const{ return idx<TrailLen?trailP[idx]:orbPitch.pos; }

    int skyDx()const{ return clampInt(roundInt(-sceneRoll.pos*0.12f),-2,2); }
    int skyDy()const{ return clampInt(roundInt(scenePitch.pos*0.08f),-1,1); }
    int roomDx()const{ return clampInt(roundInt(sceneRoll.pos*0.06f),-1,1); }
    int swayPx()const{ return clampInt(roundInt(pendulum.pos),-3,3); }

    MotionEvent lastEvent()const{ return pulseEvent; }
    uint32_t bannerElapsed(uint32_t now)const{ return pulseAt?uint32_t(now-pulseAt):0xFFFFFFFFu; }
    bool bannerActive(uint32_t now,uint32_t windowMs=850u)const{
        return pulseAt!=0u&&pulseEvent!=MotionEvent::None&&uint32_t(now-pulseAt)<windowMs;
    }
    bool rippleActive(uint32_t now,uint32_t windowMs=460u)const{
        return pulseAt!=0u&&pulseEvent!=MotionEvent::None&&uint32_t(now-pulseAt)<windowMs;
    }
    int rippleRadius(uint32_t now,int maxR,uint32_t windowMs=460u)const{
        if(!rippleActive(now,windowMs)||maxR<=2||!windowMs) return 0;
        const uint32_t dt=uint32_t(now-pulseAt);
        const uint32_t left=windowMs-dt;
        const uint64_t span=uint64_t(windowMs)*windowMs;
        const int eased=int((uint64_t(maxR-2)*(span-uint64_t(left)*left))/span);
        return 2+clampInt(eased,0,maxR-2);
    }
    bool atRest(uint32_t now)const{
        return sceneRoll.settled(0.0f)&&scenePitch.settled(0.0f)&&pendulum.settled(0.0f)&&!rippleActive(now);
    }
};

} // namespace pocketpal