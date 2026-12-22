#pragma once

// Transport-free motion classifier.
//
// Deliberately has no Arduino or Wire dependency (like GestureInput.h and
// Navigation.h) so the entire gesture state machine can be driven by synthetic
// traces in tests/motion_test.cpp instead of only on the bench.
//
// Safety contract from docs/MOTION_SENSE_PLAN.md:
//  - Every event produced here is navigation or preview intent. Nothing in this
//    file can complete a task/habit, dismiss a reminder, or start/cancel focus.
//    The physical button stays the only confirmation path.
//  - Gating (active focus, setup mode) is COUNTED, never silent: a log must be
//    able to tell "no gesture was recognised" apart from "recognised but not
//    allowed right now". That distinction is why gestures looked dead before.
//  - Raw sensor values never escape upward; only MotionEvent leaves this class.

#include <math.h>
#include <stdint.h>

namespace pocketpal {

enum class MotionEvent : uint8_t {
    None, TiltLeft, TiltRight, TiltForward, TiltBack,
    Pickup, PutDown, FlipOver, Unflip, Tap, DoubleTap, Shake
};

struct MotionReading {
    float ax=0, ay=0, az=0;      // g, bias corrected
    float gx=0, gy=0, gz=0;      // deg/s, bias corrected
    float roll=0, pitch=0;       // deg, relative to the acquired neutral pose
    bool valid=false;
};

inline const char* motionEventName(MotionEvent e) {
    switch (e) {
        case MotionEvent::TiltLeft:    return "TiltLeft";
        case MotionEvent::TiltRight:   return "TiltRight";
        case MotionEvent::TiltForward: return "TiltForward";
        case MotionEvent::TiltBack:    return "TiltBack";
        case MotionEvent::Pickup:      return "Pickup";
        case MotionEvent::PutDown:     return "PutDown";
        case MotionEvent::FlipOver:    return "FlipOver";
        case MotionEvent::Unflip:      return "Unflip";
        case MotionEvent::Tap:         return "Tap";
        case MotionEvent::DoubleTap:   return "DoubleTap";
        case MotionEvent::Shake:       return "Shake";
        default:                       return "None";
    }
}

// Pickup/PutDown/FlipOver/Unflip are companion reactions: they acknowledge the
// physical handling of the device (a wave when picked up, a settle when put down,
// a sleep when turned face-down) and stay alive during focus, exactly as before.
// Every other event is navigation/preview/tap input and is suppressed by focus or
// setup mode.
inline bool isCompanionEvent(MotionEvent e) {
    return e==MotionEvent::Pickup||e==MotionEvent::PutDown||
           e==MotionEvent::FlipOver||e==MotionEvent::Unflip;
}

class MotionCore {
public:
    static constexpr uint32_t SampleIntervalMs=20;      // 50 Hz
    // Desk calibration. The enclosure lives on a desk and is tilted by pressing
    // an edge, which gives ~8-14 deg of usable travel, not the 30-45 deg of a
    // held-in-hand device. The old 14/7 pair needed a deliberate shove and then a
    // full return to centre; 9/5 reads as a nudge and re-arms quickly.
    static constexpr float TiltEnterDeg=9.0f;
    static constexpr float TiltExitDeg=5.0f;
    static constexpr float HeldDeg=24.0f;               // considered "in hand"
    static constexpr uint32_t NavGapMs=180, CompanionGapMs=300, TapGapMs=60, ShakeGapMs=700;
    static constexpr uint32_t SettleMs=120, NeutralRearmMs=100, PutDownMs=900, FlipMs=350, DoubleTapMs=320, IntentValidMs=400;
    // Smart recentering constants:
    //  - AutoLevelMs (3 s): adopts a newly settled desk pose within AutoLevelMaxDeg
    //    (e.g. placed on a plush stand, coaster, or laptop edge up to 65 deg), even
    //    if `lifted` was latched because the new resting angle exceeded HeldDeg.
    //  - IdleTrimMs (8 s): ultra-quiet micro-drift trim inside exitDeg so thermal
    //    drift or plush settling never leaves a lingering 2-5 deg offset.
    //  - Rock solid stillness gates (`RecenterMagTol`, `RecenterGyroTol`,
    //    `RecenterJitterTol`) distinguish a stationary desk/stand from human hands.
    static constexpr uint32_t AutoLevelMs=3000, IdleTrimMs=8000;
    // Auto-level must never steal the axis a user is deliberately steering. A
    // desktop enclosure is tilted by pressing an edge and holding, which is
    // desk-still by construction; without this quiet window the held pose becomes
    // the new neutral after 3 s and the same tilt stops moving the selection.
    // A device that was only placed on a stand emits no navigation events, so
    // placement still levels after AutoLevelMs.
    static constexpr uint32_t AutoLevelQuietMs=6000;
    static constexpr float AutoLevelMaxDeg=65.0f, IdleTrimMinDeg=0.8f;
    static constexpr float RecenterMagTol=0.06f, RecenterGyroTol=4.0f, RecenterJitterTol=0.008f;

    // A tap is a sharp acceleration TRANSIENT (a finger flick on the plush), not a
    // sustained force: the spike must decay back near 1 g within TapDecayMs, and
    // the enclosure must then stay quiet for TapStillMs.
    static constexpr float TapDeltaG=0.85f, TapDecayMs=140, TapStillMs=120;
    static constexpr float ShakeEnergy=115.0f;
    // Beyond this the enclosure is being inverted, not browsed: leave it to the
    // flip detector instead of emitting nonsense left/right events.
    static constexpr float NavMaxTiltDeg=100.0f;

private:
    struct Tier { uint32_t afterMs; float magTol; float gyroTol; uint8_t need; };
    enum : uint8_t { TierCount=3 };
    enum : uint16_t { kHistory=36 };

    static Tier tierAt(uint8_t i) {
        switch (i) {
            case 1:  return Tier{2500, 0.22f, 18.0f, 20};
            case 2:  return Tier{6000, 0.35f, 30.0f, 18};
            default: return Tier{   0, 0.12f,  8.0f, 24};
        }
    }

    uint32_t firstSampleAt=0, lastFeedAt=0, lastNavAt=0, lastCompanionAt=0, lastTapAt=0, lastShakeAt=0;
    uint32_t stillSince=0, rockStillSince=0, movementSince=0, lastMovementAt=0, neutralSince=0;
    float gravX=0, gravY=0, gravZ=1, tiltAngle=0, gravJitter=0;
    float baseX=0, baseY=0, baseZ=1, axisXx=1, axisXy=0, axisXz=0, axisYx=0, axisYy=1, axisYz=0;
    float prevMagnitude=0, shakeEnergy=0;
    uint32_t tapAt=0;
    uint32_t spikeSince=0, decayedAt=0;
    float spikePeak=0;
    float enterDeg=TiltEnterDeg, exitDeg=TiltExitDeg;
    uint32_t settleMs=SettleMs;
    uint8_t tapCount=0;
    int8_t tiltState=0, pitchState=0;
    uint8_t navAxis=0; // 0 centred, 1 roll selected, 2 pitch selected
    uint8_t tier=0, baselineCount=0, historyCount=0, historySlot=0;
    float baselineX=0, baselineY=0, baselineZ=0;
    bool stationarity[kHistory];
    bool armed=false, lifted=false, flipped=false, allowNav=true, allowCompanion=true, scrubLocked=false;
    enum : uint8_t { QueueSize=4 };
    MotionEvent queue[QueueSize];
    uint8_t qHead=0, qCount=0;
    MotionEvent deferred=MotionEvent::None;
    uint32_t deferredAt=0, deferredGap=0;
    MotionReading latest{};
    MotionEvent deliveredEvent=MotionEvent::None;
    uint32_t deliveredAt=0, autoRecenterAt=0;
    uint32_t samples=0, emitted=0, gated=0, coalesced=0, busFaults=0, expired=0, autoRecenters=0;
    uint32_t attemptPickup=0, attemptTilt=0, attemptPitch=0, attemptFlip=0, attemptTap=0, attemptShake=0;

    static float absf_(float v) { return v<0?-v:v; }
    static float fabsf_(float v) { return v<0?-v:v; }

    uint32_t* lastFor(MotionEvent e) {
        switch(e){
            case MotionEvent::Pickup: case MotionEvent::PutDown: return &lastCompanionAt;
            case MotionEvent::Tap:    case MotionEvent::DoubleTap: return &lastTapAt;
            case MotionEvent::Shake:  return &lastShakeAt;
            default: return &lastNavAt;
        }
    }

    enum class EmitResult : uint8_t { Delivered, Gated, Busy };

    EmitResult emit(MotionEvent e,uint32_t now,uint32_t gap) {
        const bool allowed=isCompanionEvent(e)?allowCompanion:(allowCompanion&&allowNav);
        if(!allowed){ ++gated; if(deferred==e) deferred=MotionEvent::None; return EmitResult::Gated; }
        for(uint8_t i=0;i<qCount;i++)
            if(queue[(uint8_t)((qHead+i)%QueueSize)]==e){ ++coalesced; return EmitResult::Busy; }
        uint32_t* clock=lastFor(e);
        if(qCount>=QueueSize||uint32_t(now-*clock)<gap){
            if(deferred==MotionEvent::None||deferred==e){ deferred=e; deferredGap=gap; deferredAt=now; }
            ++coalesced;
            return EmitResult::Busy;
        }
        queue[(uint8_t)((qHead+qCount)%QueueSize)]=e; ++qCount;
        *clock=now; ++emitted; deliveredEvent=e; deliveredAt=now;
        if(deferred==e) deferred=MotionEvent::None;
        return EmitResult::Delivered;
    }

    void flushDeferred(uint32_t now) {
        if(deferred==MotionEvent::None) return;
        if(uint32_t(now-deferredAt)>IntentValidMs){ deferred=MotionEvent::None; ++expired; return; }
        if(emit(deferred,now,deferredGap)!=EmitResult::Busy) deferred=MotionEvent::None;
    }

    void noteStationary(bool ok) {
        stationarity[historySlot]=ok;
        historySlot=(historySlot+1)%kHistory;
        if(historyCount<kHistory) ++historyCount;
    }

    // Orthonormal tangent frame at `(baseX, baseY, baseZ)`. Shared by initial
    // arming, placement snap, sloped-stand auto-leveling, and idle drift trim.
    bool buildFrame() {
        const float len=sqrtf(baseX*baseX+baseY*baseY+baseZ*baseZ);
        if(len<0.2f) return false;
        baseX/=len; baseY/=len; baseZ/=len;
        float hx=1, hy=0, hz=0;
        if(fabsf_(baseX)>0.9f){ hx=0; hy=1; hz=0; }
        const float hd=hx*baseX+hy*baseY+hz*baseZ;
        float px=hx-hd*baseX, py=hy-hd*baseY, pz=hz-hd*baseZ;
        const float pl=sqrtf(px*px+py*py+pz*pz);
        if(pl<0.05f) return false;
        px/=pl; py/=pl; pz/=pl;
        axisXx=px; axisXy=py; axisXz=pz;
        axisYx=baseY*pz-baseZ*py; axisYy=baseZ*px-baseX*pz; axisYz=baseX*py-baseY*px;
        return true;
    }

    // Adopt the current filtered gravity vector as the new zero-tilt baseline
    // without disarming or emitting any phantom navigation step.
    void adoptCurrentPoseAsNeutral(uint32_t now) {
        const float bx=baseX, by=baseY, bz=baseZ;
        baseX=gravX; baseY=gravY; baseZ=gravZ;
        if(!buildFrame()){ baseX=bx; baseY=by; baseZ=bz; return; }
        navAxis=0; tiltState=0; pitchState=0; neutralSince=0;
        tiltAngle=0; latest.roll=0; latest.pitch=0;
        stillSince=now; rockStillSince=now;
        ++autoRecenters; autoRecenterAt=now?now:1u;
    }

    void acquireBaseline(float mag,float gyroMax,uint32_t now) {
        uint8_t wanted=0;
        for(uint8_t i=0;i<TierCount;i++) if(uint32_t(now-firstSampleAt)>=tierAt(i).afterMs) wanted=i;
        if(wanted!=tier){ tier=wanted; baselineCount=0; baselineX=baselineY=baselineZ=0; }
        const Tier t=tierAt(tier);
        const bool ok=mag-1.0f>-t.magTol&&mag-1.0f<t.magTol&&gyroMax<t.gyroTol;
        noteStationary(ok);
        if(!ok){ return; }
        baselineX+=gravX; baselineY+=gravY; baselineZ+=gravZ;
        if(++baselineCount<t.need) return;
        const float n=float(baselineCount);
        baseX=baselineX/n; baseY=baselineY/n; baseZ=baselineZ/n;
        if(!buildFrame()){ baselineCount=0; baselineX=baselineY=baselineZ=0; return; }
        armed=true; stillSince=now; rockStillSince=now; latest.roll=0; latest.pitch=0;
    }

public:
    void begin(uint32_t now) {
        firstSampleAt=now; lastNavAt=0; lastCompanionAt=0; lastTapAt=0; lastShakeAt=0;
        stillSince=0; rockStillSince=0; movementSince=0; lastMovementAt=0; neutralSince=0; navAxis=0;
        gravX=0; gravY=0; gravZ=1; tiltAngle=0; gravJitter=0;
        baseX=0; baseY=0; baseZ=1; axisXx=1; axisXy=0; axisXz=0; axisYx=0; axisYy=1; axisYz=0;
        prevMagnitude=0; shakeEnergy=0; tapAt=0; tapCount=0; tiltState=0; pitchState=0;
        spikeSince=0; decayedAt=0; spikePeak=0;
        enterDeg=TiltEnterDeg; exitDeg=TiltExitDeg; settleMs=SettleMs;
        tier=0; baselineCount=0; historyCount=0; historySlot=0;
        baselineX=0; baselineY=0; baselineZ=0;
        for(uint8_t i=0;i<kHistory;i++) stationarity[i]=false;
        armed=false; lifted=false; flipped=false; scrubLocked=false; latest=MotionReading{};
        deferred=MotionEvent::None; deferredAt=0; deferredGap=0;
        for(uint8_t i=0;i<QueueSize;i++) queue[i]=MotionEvent::None;
        qHead=0; qCount=0;
        samples=0; emitted=0; gated=0; coalesced=0; busFaults=0; expired=0; autoRecenters=0;
        deliveredEvent=MotionEvent::None; deliveredAt=0; autoRecenterAt=0;
    }

    // Call once per SampleIntervalMs with bias-corrected units (g, deg/s).
    void feed(const MotionReading& s,uint32_t now) {
        ++samples;
        if(samples==1) firstSampleAt=now;
        const float prevGx=gravX, prevGy=gravY, prevGz=gravZ;
        // Frame-rate independent smoothing: 0.75 at the nominal 20 ms sample period
        // (time constant 69.6 ms). A stalled loop — HTTP request, Wi-Fi retry — used
        // to stretch this constant and move every threshold crossing with system
        // load, which is one reason gestures felt different from one minute to the
        // next. Same behaviour at 20 ms, stable behaviour at any spacing.
        float alpha=0.75f;
        if(samples>1&&lastFeedAt){
            float dt=float(uint32_t(now-lastFeedAt));
            if(dt<1.0f)dt=1.0f;
            if(dt>100.0f)dt=100.0f;
            alpha=expf(-dt/69.6f);
        }
        lastFeedAt=now;
        if(samples==1){ gravX=s.ax; gravY=s.ay; gravZ=s.az; }
        else {
            gravX=alpha*gravX+(1.0f-alpha)*s.ax;
            gravY=alpha*gravY+(1.0f-alpha)*s.ay;
            gravZ=alpha*gravZ+(1.0f-alpha)*s.az;
        }
        const float norm=sqrtf(gravX*gravX+gravY*gravY+gravZ*gravZ);
        if(norm>0.2f){ gravX/=norm; gravY/=norm; gravZ/=norm; }
        if(samples==1) gravJitter=0.0f;
        else {
            const float stepDelta=absf_(gravX-prevGx)+absf_(gravY-prevGy)+absf_(gravZ-prevGz);
            gravJitter=0.80f*gravJitter+0.20f*stepDelta;
        }

        const float mag=sqrtf(s.ax*s.ax+s.ay*s.ay+s.az*s.az);
        float gyroMax=absf_(s.gx);
        if(absf_(s.gy)>gyroMax) gyroMax=absf_(s.gy);
        if(absf_(s.gz)>gyroMax) gyroMax=absf_(s.gz);

        latest.ax=s.ax; latest.ay=s.ay; latest.az=s.az;
        latest.gx=s.gx; latest.gy=s.gy; latest.gz=s.gz; latest.valid=true;

        if(!armed){
            latest.roll=0; latest.pitch=0;
            acquireBaseline(mag,gyroMax,now);
            prevMagnitude=mag;
            return;
        }

        // Tilt measured in the neutral frame.
        const float dot=gravX*baseX+gravY*baseY+gravZ*baseZ;
        const float tX=gravX-dot*baseX, tY=gravY-dot*baseY, tZ=gravZ-dot*baseZ;
        const float sinAng=sqrtf(tX*tX+tY*tY+tZ*tZ);
        const float angle=atan2f(sinAng,dot)*57.2957795f;
        tiltAngle=angle;
        const float cx=tX*axisXx+tY*axisXy+tZ*axisXz;
        const float cy=tX*axisYx+tY*axisYy+tZ*axisYz;
        if(sinAng>0.02f){
            latest.roll=angle*(cx/sinAng);
            latest.pitch=angle*(cy/sinAng);
        } else { latest.roll=0; latest.pitch=0; }

        const bool moving=mag-1.0f>0.22f||mag-1.0f<-0.22f||
            absf_(s.gx)>45.0f||absf_(s.gy)>45.0f||absf_(s.gz)>45.0f;
        if(moving){
            if(!movementSince) movementSince=now;
            lastMovementAt=now; stillSince=0; rockStillSince=0;
        } else {
            movementSince=0;
            if(!stillSince) stillSince=now;
        }

        // Desk-grade stillness (stricter than gesture settle): distinguishes an
        // immobile surface/stand from natural micro-tremor while held in a hand.
        const bool deskStill=!moving&&absf_(mag-1.0f)<RecenterMagTol&&
            gyroMax<RecenterGyroTol&&gravJitter<RecenterJitterTol&&spikeSince==0;
        if(deskStill){ if(!rockStillSince) rockStillSince=now; }
        else rockStillSince=0;

        // Pickup & PutDown:
        //  1) Standard PutDown when placed back near the previous baseline (< HeldDeg).
        //  2) Sloped-stand / angled-surface placement: if `lifted` was latched
        //     because the new surface sits > HeldDeg (up to AutoLevelMaxDeg),
        //     3 s of desk-grade stillness confirms it was placed down, emits
        //     PutDown, and zeroes the neutral frame to the new surface!
        const bool held=absf_(latest.pitch)>HeldDeg||absf_(latest.roll)>HeldDeg;
        const bool settled=stillSince&&uint32_t(now-stillSince)>=settleMs;
        if(!lifted){
            if(held&&settled){ ++attemptPickup; if(emit(MotionEvent::Pickup,now,CompanionGapMs)!=EmitResult::Busy) lifted=true; }
        } else if(!held&&stillSince&&uint32_t(now-stillSince)>PutDownMs){
            if(emit(MotionEvent::PutDown,now,CompanionGapMs)!=EmitResult::Busy){
                lifted=false;
                // Placement recenter: snap neutral to the exact surface angle on PutDown.
                if(!flipped&&deskStill&&tiltAngle>IdleTrimMinDeg&&tiltAngle<AutoLevelMaxDeg)
                    adoptCurrentPoseAsNeutral(now);
            }
        } else if(held&&!flipped&&!scrubLocked&&rockStillSince&&
                          uint32_t(now-rockStillSince)>=AutoLevelMs&&tiltAngle<AutoLevelMaxDeg){
            if(emit(MotionEvent::PutDown,now,CompanionGapMs)!=EmitResult::Busy){
                lifted=false;
                adoptCurrentPoseAsNeutral(now);
            }
        }

        // Smart idle & off-level recentering while resting un-lifted on a surface:
        //  - Tier A (AutoLevelMs = 3 s): off-level pose outside exitDeg (up to 65 deg)
        //    becomes the new neutral so gestures never stay locked out after a shift.
        //  - Tier B (IdleTrimMs = 8 s): subtle drift inside exitDeg (> 0.8 deg) trims
        //    silently to exact 0.0 deg so parallax and gauges stay dead-centre.
        // Desk note: only micro-drift INSIDE the exit band is trimmed. A larger
        // off-level pose while the device is resting is the user's hand on the
        // enclosure, not a placement, so it is never adopted as the new neutral.
        // Time-based re-zeroing of an in-band tilt was what made the axis appear to
        // move on its own, mid-browse.
        if(!lifted&&!flipped&&!scrubLocked&&rockStillSince){
            const uint32_t quietMs=uint32_t(now-rockStillSince);
            if(quietMs>=IdleTrimMs&&tiltAngle>=IdleTrimMinDeg&&tiltAngle<exitDeg){
                adoptCurrentPoseAsNeutral(now);
            }
        }

        // ~110 degrees away from the resting pose reads as "turned over".
        const float neutral=gravX*baseX+gravY*baseY+gravZ*baseZ;
        const bool upsideDown=neutral<-0.34f;
        if(upsideDown&&!flipped&&stillSince&&uint32_t(now-stillSince)>FlipMs){
            ++attemptFlip; if(emit(MotionEvent::FlipOver,now,CompanionGapMs)!=EmitResult::Busy) flipped=true;
        } else if(!upsideDown&&flipped&&neutral>-0.15f){
            if(emit(MotionEvent::Unflip,now,CompanionGapMs)!=EmitResult::Busy) flipped=false;
        }

        // Single-intent dominant axis navigation with neutral re-arm.
        const float absRoll=absf_(latest.roll), absPitch=absf_(latest.pitch);
        if(navAxis){
            const bool inNeutral=absRoll<exitDeg&&absPitch<exitDeg&&!moving;
            if(inNeutral){
                if(!neutralSince) neutralSince=now;
                if(uint32_t(now-neutralSince)>=NeutralRearmMs){
                    navAxis=0; tiltState=0; pitchState=0; neutralSince=0;
                }
            }else neutralSince=0;
        }else if(settled&&tiltAngle<NavMaxTiltDeg){
            // Axis arbitration with a margin. On a desk, tilting `right` by pressing
            // the right edge also pitches a little; whichever axis happened to win by
            // a hair used to take the step, so the same push sometimes moved the list
            // sideways and sometimes jumped a page. Demand a clear winner and wait.
            if(absRoll>=enterDeg||absPitch>=enterDeg){
                const bool rollWins=absRoll>absPitch*1.20f+0.5f;
                const bool pitchWins=absPitch>absRoll*1.20f+0.5f;
                if(rollWins){
                    navAxis=1; tiltState=latest.roll>0?int8_t(1):int8_t(-1);
                    ++attemptTilt;
                    emit(tiltState>0?MotionEvent::TiltRight:MotionEvent::TiltLeft,now,NavGapMs);
                }else if(pitchWins){
                    navAxis=2; pitchState=latest.pitch>0?int8_t(1):int8_t(-1);
                    ++attemptPitch;
                    emit(pitchState>0?MotionEvent::TiltBack:MotionEvent::TiltForward,now,NavGapMs);
                }
            }
        }

        // Tap: sharp acceleration transient that decays quickly, followed by stillness.
        const float dev=mag-1.0f;
        if(shakeEnergy>=ShakeEnergy*0.5f){
            if(spikeSince){ spikeSince=0; decayedAt=0; spikePeak=0; }
        } else {
            if(!spikeSince&&(dev>TapDeltaG||dev<-TapDeltaG)){ spikeSince=now; decayedAt=0; spikePeak=absf_(dev); }
            else if(spikeSince){
                if(absf_(dev)<0.30f){
                    if(!decayedAt) decayedAt=now;
                    const bool quiet=stillSince&&uint32_t(now-stillSince)>=TapStillMs;
                    if(quiet){
                        ++attemptTap;
                        if(tapCount&&uint32_t(now-tapAt)<=DoubleTapMs){ tapCount=0; emit(MotionEvent::DoubleTap,now,TapGapMs); }
                        else { tapCount=1; tapAt=now; emit(MotionEvent::Tap,now,NavGapMs); }
                        spikeSince=0; decayedAt=0; spikePeak=0;
                    } else if(uint32_t(now-decayedAt)>TapStillMs+40u){ spikeSince=0; decayedAt=0; spikePeak=0; }
                } else if(uint32_t(now-spikeSince)>TapDecayMs){ spikeSince=0; decayedAt=0; spikePeak=0; }
                else if(absf_(dev)>spikePeak) spikePeak=absf_(dev);
            }
        }
        if(tapCount&&uint32_t(now-tapAt)>DoubleTapMs) tapCount=0;

        shakeEnergy=0.82f*shakeEnergy+0.18f*(absf_(s.gx)+absf_(s.gy)+absf_(s.gz));
        if(shakeEnergy>ShakeEnergy){ ++attemptShake; if(emit(MotionEvent::Shake,now,ShakeGapMs)==EmitResult::Delivered) shakeEnergy=0; }
        else if(uint32_t(now-lastShakeAt)>ShakeGapMs&&shakeEnergy<ShakeEnergy*0.25f) shakeEnergy=0;
        flushDeferred(now);
        prevMagnitude=mag;
    }

    MotionEvent takeEvent() {
        if(!qCount) return MotionEvent::None;
        MotionEvent e=queue[qHead]; qHead=(uint8_t)((qHead+1)%QueueSize); --qCount; return e;
    }
    bool hasEvent()const{ return qCount!=0; }
    uint8_t queued()const{ return qCount; }

    void setTuning(float enter,float exit,uint32_t settle){
        if(!(enter>2.0f&&enter<45.0f)) enter=TiltEnterDeg;
        if(!(exit>1.0f&&exit<enter)) exit=enter*0.5f;
        if(settle<80||settle>1200) settle=SettleMs;
        enterDeg=enter; exitDeg=exit; settleMs=settle;
    }
    float enterThreshold()const{ return enterDeg; }
    float exitThreshold()const{ return exitDeg; }
    uint32_t settleWindow()const{ return settleMs; }
    void setNavigationAllowed(bool v){ allowNav=v; }
    void setCompanionAllowed(bool v){ allowCompanion=v; }
    // Suppresses auto-recentering while the UI is actively hold-scrubbing a dial/list.
    void setScrubbing(bool v){ scrubLocked=v; }
    bool isScrubbing()const{ return scrubLocked; }
    void noteBusFault(){ ++busFaults; }

    const MotionReading& reading()const{ return latest; }
    bool baselineArmed()const{ return armed; }
    bool navigationAllowed()const{ return allowNav; }
    bool navigationAxisLocked()const{ return navAxis!=0; }
    uint8_t navigationAxis()const{ return navAxis; }
    uint32_t neutralFor(uint32_t now)const{ return neutralSince?uint32_t(now-neutralSince):0; }
    static constexpr uint32_t neutralRearmWindow(){ return NeutralRearmMs; }
    bool companionAllowed()const{ return allowCompanion; }
    uint8_t armTier()const{ return tier; }
    uint8_t baselineProgress()const{ return baselineCount; }
    uint8_t baselineNeed()const{ return tierAt(tier).need; }
    bool isLifted()const{ return lifted; }
    bool isFlipped()const{ return flipped; }
    int8_t tiltAxisState()const{ return tiltState; }
    int8_t pitchAxisState()const{ return pitchState; }
    float rollAngle()const{ return latest.roll; }
    float tiltFromNeutral()const{ return tiltAngle; }
    float pitchAngle()const{ return latest.pitch; }
    uint32_t sampleCount()const{ return samples; }
    uint32_t eventCount()const{ return emitted; }
    MotionEvent lastEvent()const{ return deliveredEvent; }
    uint32_t lastEventAt()const{ return deliveredAt; }
    uint32_t autoRecenterCount()const{ return autoRecenters; }
    uint32_t lastAutoRecenterAt()const{ return autoRecenterAt; }
    uint32_t rockStillFor(uint32_t now)const{ return rockStillSince?uint32_t(now-rockStillSince):0; }
    uint32_t gateCount()const{ return gated; }
    uint32_t coalesceCount()const{ return coalesced; }
    uint32_t faultCount()const{ return busFaults; }
    uint32_t attempt(unsigned which)const{
        switch(which){
            case 0: return attemptPickup; case 1: return attemptTilt; case 2: return attemptPitch;
            case 3: return attemptFlip;   case 4: return attemptTap;  default: return attemptShake; }
    }
    const char* lastAttemptName()const{ return ""; }
    bool hasDeferred()const{ return deferred!=MotionEvent::None; }
    uint32_t expiredCount()const{ return expired; }
    uint32_t stillFor(uint32_t now)const{ return stillSince?uint32_t(now-stillSince):0; }
    uint32_t movingFor(uint32_t now)const{ return movementSince?uint32_t(now-movementSince):0; }
};

} // namespace pocketpal
