#pragma once

// Motion preferences and the small pieces of UI wording that depend on them.
//
// Kept free of Arduino so the settings codec, the sensitivity mapping and the
// input-hint rules are covered by tests/motion_ui_test.cpp rather than only by
// looking at the screen. Preferences live in their own versioned `motion-v1`
// record: the V8 gameplay save is not touched (docs/MOTION_SENSE_PLAN.md).

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include "SaveCodec.h"

namespace pocketpal {

struct MotionSettings {
    bool enabled=true;
    uint8_t sensitivity=1;              // 0 gentle, 1 normal, 2 bold
    bool valid()const{ return sensitivity<=2; }
};

enum : size_t { MOTION_PREFS_SIZE=8 };

inline void encodeMotion(const MotionSettings& s,uint8_t* b){
    for(size_t i=0;i<MOTION_PREFS_SIZE;i++) b[i]=0;
    b[0]=s.enabled?1:0; b[1]=s.sensitivity; b[2]=1;
    write32(b+4,saveCRC(b,4));
}
inline bool decodeMotion(const uint8_t* b,size_t n,MotionSettings& out){
    if(n!=MOTION_PREFS_SIZE||!b[2]||read32(b+4)!=saveCRC(b,4)) return false;
    MotionSettings s; s.enabled=(b[0]&1)!=0; s.sensitivity=b[1];
    if(!s.valid()) return false;
    out=s; return true;
}

// Deliberate tilt needed to browse, the neutral band that re-arms it, and how
// long the enclosure must be settled first. Gentler settings demand more tilt and
// more stillness; they never relax the "motion cannot commit work" rule.
struct MotionTuning { float enterDeg; float exitDeg; uint32_t settleMs; };
inline MotionTuning motionTuning(uint8_t level){
    switch(level){
        case 0:  return MotionTuning{18.0f, 9.0f, 400};
        case 2:  return MotionTuning{10.0f, 5.0f, 180};
        default: return MotionTuning{14.0f, 7.0f, 250};
    }
}
inline const char* motionSensitivityName(uint8_t level){
    return level==0?"Gentle":level==2?"Bold":"Normal";
}

// What the motion input can do right now. The UI must never imply a gesture will
// work when the sensor is missing, switched off, still centring, or gated by an
// active focus session - that mismatch is what made motion feel broken.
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
        case MotionInputState::Off:    return "Input off";
        case MotionInputState::Arming: return "Centring";
        case MotionInputState::Gated:  return "Focus hold";
        default:                       return "Tilt ready";
    }
}

// Menu footer hint. The 5x7 face is 6px per glyph, so the left slot has room for
// about six characters before the centred "2 OK" label.
inline const char* motionBrowseHint(MotionInputState s){
    return s==MotionInputState::Ready?"Tilt >":"1 Next";
}

// Focus setup doubles as the physical duration dial; say which control is live.
inline const char* motionDialHint(MotionInputState s){
    return s==MotionInputState::Ready?"Tilt +/-5m / 2x start":"1 dial / 2x start";
}

// One-line status for the Motion page, bounded to the 21 characters that fit the
// 128px strip at 5x7.
inline void motionProgressLabel(MotionInputState s,unsigned done,unsigned need,char* out,size_t n){
    if(s==MotionInputState::Arming&&need) snprintf(out,n,"Centring %u/%u",done,need);
    else snprintf(out,n,"%s",motionStateLabel(s));
}

} // namespace pocketpal
