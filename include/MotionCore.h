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
    static constexpr float TiltEnterDeg=14.0f;
    static constexpr float TiltExitDeg=7.0f;
    static constexpr float HeldDeg=24.0f;               // considered "in hand"
    static constexpr uint32_t NavGapMs=180, CompanionGapMs=300, TapGapMs=60, ShakeGapMs=700;
    static constexpr uint32_t SettleMs=120, NeutralRearmMs=100, PutDownMs=900, FlipMs=350, DoubleTapMs=320, IntentValidMs=400;
    // A tap is a sharp acceleration TRANSIENT (a finger flick on the plush), not a
    // sustained force: the spike must decay back near 1 g within TapDecayMs, and
    // the enclosure must then stay quiet for TapStillMs. The decay+quiet sequence
    // is what rejects phantom taps from being set down firmly or bumped; raising
    // the spike threshold instead would reject genuine gentle flicks on plush.
    // The candidate must SURVIVE the decay sample: stillness can only begin once
    // the force is gone, so consuming the candidate at first decay made the quiet
    // requirement unsatisfiable and no tap could ever fire.
    static constexpr float TapDeltaG=0.85f, TapDecayMs=140, TapStillMs=120;
    static constexpr float ShakeEnergy=115.0f;
    // Beyond this the enclosure is being inverted, not browsed: leave it to the
    // flip detector instead of emitting nonsense left/right events.
    static constexpr float NavMaxTiltDeg=100.0f;

private:
    // Neutral-pose acquisition tiers. Tier 0 is the original strict intent; the
    // later tiers exist because an uncalibrated MPU6050 clone can sit >8 deg/s at
    // rest and a desk is never perfectly still, in which case a "24 consecutive
    // stationary samples" rule never arms and NO gesture can ever fire.
    struct Tier { uint32_t afterMs; float magTol; float gyroTol; uint8_t need; };
    enum : uint8_t { TierCount=3 };
    enum : uint16_t { kHistory=36 };

    // Expressed as a function, not a static array, so this header stays safe to
    // include from more than one translation unit (no out-of-class definition).
    static Tier tierAt(uint8_t i) {
        switch (i) {
            case 1:  return Tier{2500, 0.22f, 18.0f, 20};
            case 2:  return Tier{6000, 0.35f, 30.0f, 18};
            default: return Tier{   0, 0.12f,  8.0f, 24};
        }
    }

    // One spacing clock per event class. A single shared clock used to let a
    // companion reaction (pickup) suppress the navigation intent (tilt) that the
    // same physical action produced, so tilting hard looked like nothing happened.
    // The tap clock is separate from the shake clock: a real shake is a series of
    // tap-like transients and used to emit Shake plus spurious Tap/DoubleTap
    // events for the same physical action - three different reactions at once.
    uint32_t firstSampleAt=0, lastNavAt=0, lastCompanionAt=0, lastTapAt=0, lastShakeAt=0;
    uint32_t stillSince=0, movementSince=0, lastMovementAt=0, neutralSince=0;
    float gravX=0, gravY=0, gravZ=1, tiltAngle=0;
    // Neutral pose is kept as a unit gravity vector plus two in-plane axes, and
    // tilt is measured against that frame. Computing roll/pitch as
    // atan2(gravY,gravZ) - the previous approach - is singular when the enclosure
    // passes through vertical, so standing it up to look at the screen snapped the
    // reported roll by ~180 degrees and produced phantom gestures.
    float baseX=0, baseY=0, baseZ=1, axisXx=1, axisXy=0, axisXz=0, axisYx=0, axisYy=1, axisYz=0;
    float prevMagnitude=0, shakeEnergy=0;
    uint32_t tapAt=0;
    // Tap candidate state: the peak magnitude of an in-flight transient and when
    // it started. A candidate becomes a Tap only after the signal DECAYS back to
    // near 1 g within TapDecayMs (a finger flick), never from a sustained force
    // such as landing on a desk or being shoved (see TapDeltaG above).
    uint32_t spikeSince=0, decayedAt=0;
    float spikePeak=0;
    // Live tuning, set from the saved sensitivity. Defaults are the documented
    // normal profile; the constants above stay as the reference values.
    float enterDeg=TiltEnterDeg, exitDeg=TiltExitDeg;
    uint32_t settleMs=SettleMs;
    uint8_t tapCount=0;
    // Must stay SIGNED: the tilt/pitch hysteresis states are -1/0/+1. As uint8_t a
    // "-1" state became 255, the edge test `next!=tiltState` never matched, and a
    // held tilt re-triggered a navigation attempt on every single sample.
    int8_t tiltState=0, pitchState=0;
    uint8_t navAxis=0; // 0 centred, 1 roll selected, 2 pitch selected
    uint8_t tier=0, baselineCount=0, historyCount=0, historySlot=0;
    float baselineX=0, baselineY=0, baselineZ=0;
    bool stationarity[kHistory];
    bool armed=false, lifted=false, flipped=false, allowNav=true, allowCompanion=true;
    enum : uint8_t { QueueSize=4 };
    MotionEvent queue[QueueSize];
    uint8_t qHead=0, qCount=0;
    MotionEvent deferred=MotionEvent::None;
    uint32_t deferredAt=0, deferredGap=0;
    MotionReading latest{};
    // Last delivered gesture, so OLED and Safari can acknowledge the exact moment
    // a tilt registered instead of leaving the user guessing whether it worked.
    MotionEvent deliveredEvent=MotionEvent::None;
    uint32_t deliveredAt=0;
    uint32_t samples=0, emitted=0, gated=0, coalesced=0, busFaults=0, expired=0;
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

    // Delivered / Gated (policy said no - drop it, do not retry) / Busy (queue or
    // spacing said not yet - retry next sample so the intent is not silently lost).
    enum class EmitResult : uint8_t { Delivered, Gated, Busy };

    EmitResult emit(MotionEvent e,uint32_t now,uint32_t gap) {
        const bool allowed=isCompanionEvent(e)?allowCompanion:(allowCompanion&&allowNav);
        if(!allowed){ ++gated; if(deferred==e) deferred=MotionEvent::None; return EmitResult::Gated; }
        // Never hold the same intent twice: a pose that stays put is not a repeat gesture.
        for(uint8_t i=0;i<qCount;i++)
            if(queue[(uint8_t)((qHead+i)%QueueSize)]==e){ ++coalesced; return EmitResult::Busy; }
        uint32_t* clock=lastFor(e);
        if(qCount>=QueueSize||uint32_t(now-*clock)<gap){
            // The shipped code latched its pose state before emit() could report a
            // refusal, so a gesture recognised while the queue was busy or inside
            // the spacing window was lost for good. Keep it briefly and deliver it
            // as soon as it fits instead.
            if(deferred==MotionEvent::None||deferred==e){ deferred=e; deferredGap=gap; deferredAt=now; }
            ++coalesced;
            return EmitResult::Busy;
        }
        queue[(uint8_t)((qHead+qCount)%QueueSize)]=e; ++qCount;
        *clock=now; ++emitted; deliveredEvent=e; deliveredAt=now;
        if(deferred==e) deferred=MotionEvent::None;
        return EmitResult::Delivered;
    }

    // A deferred intent is only worth delivering while it is still fresh; past
    // IntentValidMs it is dropped rather than surprising the user later.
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

    // Pick the widest tier whose wait has elapsed, then require `need` stationary
    // samples out of the most recent `need` (they must be recent, but a single
    // desk vibration no longer restarts the whole acquisition).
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
        const float bx=baselineX/n, by=baselineY/n, bz=baselineZ/n;
        const float len=sqrtf(bx*bx+by*by+bz*bz);
        if(len<0.2f){ baselineCount=0; baselineX=baselineY=baselineZ=0; return; }
        baseX=bx/len; baseY=by/len; baseZ=bz/len;
        // Orthonormal tangent frame at the neutral pose. Pick a helper axis that is
        // not nearly parallel to gravity so the projection never degenerates.
        float hx=1, hy=0, hz=0;
        if(fabsf_(baseX)>0.9f){ hx=0; hy=1; hz=0; }
        const float hd=hx*baseX+hy*baseY+hz*baseZ;
        float px=hx-hd*baseX, py=hy-hd*baseY, pz=hz-hd*baseZ;
        const float pl=sqrtf(px*px+py*py+pz*pz);
        if(pl<0.05f) return;
        px/=pl; py/=pl; pz/=pl;
        axisXx=px; axisXy=py; axisXz=pz;
        axisYx=baseY*pz-baseZ*py; axisYy=baseZ*px-baseX*pz; axisYz=baseX*py-baseY*px;
        armed=true; stillSince=now; latest.roll=0; latest.pitch=0;
    }

public:
    // Relative tilt never fully unwraps roll past +-180, which is fine for the
    // short deliberate gestures this product allows.
    void begin(uint32_t now) {
        firstSampleAt=now; lastNavAt=0; lastCompanionAt=0; lastTapAt=0; lastShakeAt=0;
        stillSince=0; movementSince=0; lastMovementAt=0; neutralSince=0; navAxis=0;
        gravX=0; gravY=0; gravZ=1; tiltAngle=0;
        baseX=0; baseY=0; baseZ=1; axisXx=1; axisXy=0; axisXz=0; axisYx=0; axisYy=1; axisYz=0;
        prevMagnitude=0; shakeEnergy=0; tapAt=0; tapCount=0; tiltState=0; pitchState=0;
        spikeSince=0; decayedAt=0; spikePeak=0;
        enterDeg=TiltEnterDeg; exitDeg=TiltExitDeg; settleMs=SettleMs;
        tier=0; baselineCount=0; historyCount=0; historySlot=0;
        baselineX=0; baselineY=0; baselineZ=0;
        for(uint8_t i=0;i<kHistory;i++) stationarity[i]=false;
        armed=false; lifted=false; flipped=false; latest=MotionReading{};
        deferred=MotionEvent::None; deferredAt=0; deferredGap=0;
        for(uint8_t i=0;i<QueueSize;i++) queue[i]=MotionEvent::None;
        qHead=0; qCount=0;
        samples=0; emitted=0; gated=0; coalesced=0; busFaults=0; expired=0;
        deliveredEvent=MotionEvent::None; deliveredAt=0;
    }

    // Call once per SampleIntervalMs with bias-corrected units (g, deg/s).
    void feed(const MotionReading& s,uint32_t now) {
        ++samples;
        if(samples==1) firstSampleAt=now;
        // alpha 0.92 at 50 Hz gave a ~250 ms time constant, so a deliberate 22
        // degree tilt took roughly a second to cross TiltEnterDeg - far too slow
        // to feel like a gesture. 0.75 reaches a 12 degree threshold in ~3 samples
        // while still rejecting a single-sample desk vibration; the settled-pose
        // gate below remains the real defence against incidental movement.
        const float alpha=0.75f;
        if(samples==1){ gravX=s.ax; gravY=s.ay; gravZ=s.az; }
        else {
            gravX=alpha*gravX+(1.0f-alpha)*s.ax;
            gravY=alpha*gravY+(1.0f-alpha)*s.ay;
            gravZ=alpha*gravZ+(1.0f-alpha)*s.az;
        }
        const float norm=sqrtf(gravX*gravX+gravY*gravY+gravZ*gravZ);
        if(norm>0.2f){ gravX/=norm; gravY/=norm; gravZ/=norm; }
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

        // Tilt measured in the neutral frame. `angle` is the total deviation from
        // neutral (0..180, continuous through vertical); the two signed components
        // are that angle split by the direction of travel. Using two independent
        // atan2(component, dot) calls instead flips the reported roll to +-180 the
        // moment the enclosure passes through vertical, which reads as a phantom
        // gesture in both directions.
        const float dot=gravX*baseX+gravY*baseY+gravZ*baseZ;
        const float tX=gravX-dot*baseX, tY=gravY-dot*baseY, tZ=gravZ-dot*baseZ;
        const float sinAng=sqrtf(tX*tX+tY*tY+tZ*tZ);
        const float angle=atan2f(sinAng,dot)*57.2957795f;
        tiltAngle=angle;
        const float cx=tX*axisXx+tY*axisXy+tZ*axisXz;
        const float cy=tX*axisYx+tY*axisYy+tZ*axisYz;
        if(sinAng>0.02f){
            latest.roll=angle*(cx/sinAng);
            // SIGN CONVENTION (locked by sensor geometry in tests/motion_test.cpp
            // test 15, and shared by pose(), the OLED P+/B readout and the Safari
            // gauge): the accelerometer reads the UP vector, so RAISING the top
            // edge (leaning back) puts the reading on the +axisY side (cy > 0) and
            // reports POSITIVE pitch = TiltBack; dipping the top edge toward the
            // user (forward) gives cy < 0 = NEGATIVE pitch = TiltForward. This is
            // the same parity as roll above (raised right edge = ax > 0 =
            // TiltRight). Do NOT negate here: negation made real forward tilts
            // emit TiltBack, a no-op at Home, so gestures looked dead on the
            // bench. If a trace disagrees, fix the trace's gravity signs first.
            latest.pitch=angle*(cy/sinAng);
        } else { latest.roll=0; latest.pitch=0; }

        const bool moving=mag-1.0f>0.22f||mag-1.0f<-0.22f||
            absf_(s.gx)>45.0f||absf_(s.gy)>45.0f||absf_(s.gz)>45.0f;
        if(moving){ if(!movementSince) movementSince=now; lastMovementAt=now; stillSince=0; }
        else { movementSince=0; if(!stillSince) stillSince=now; }

        // Pickup: a deliberate tilt that HOLDS while the enclosure is settled.
        // The previous rule additionally required the last movement to be under
        // 1200 ms old, so lifting the rabbit and holding it still - the normal
        // human action - could never fire after 1.2 s.
        const bool held=absf_(latest.pitch)>HeldDeg||absf_(latest.roll)>HeldDeg;
        const bool settled=stillSince&&uint32_t(now-stillSince)>=settleMs;
        if(!lifted){
            if(held&&settled){ ++attemptPickup; if(emit(MotionEvent::Pickup,now,CompanionGapMs)!=EmitResult::Busy) lifted=true; }
        } else if(!held&&stillSince&&uint32_t(now-stillSince)>PutDownMs){
            if(emit(MotionEvent::PutDown,now,CompanionGapMs)!=EmitResult::Busy) lifted=false;
        }

        // ~110 degrees away from the resting pose reads as "turned over", whatever
        // way the enclosure happened to be lying when it booted.
        const float neutral=gravX*baseX+gravY*baseY+gravZ*baseZ;
        const bool upsideDown=neutral<-0.34f;
        if(upsideDown&&!flipped&&stillSince&&uint32_t(now-stillSince)>FlipMs){
            ++attemptFlip; if(emit(MotionEvent::FlipOver,now,CompanionGapMs)!=EmitResult::Busy) flipped=true;
        } else if(!upsideDown&&flipped&&neutral>-0.15f){
            if(emit(MotionEvent::Unflip,now,CompanionGapMs)!=EmitResult::Busy) flipped=false;
        }

        // A lean is one intent, not two independent axis events. The strongest
        // axis wins on a diagonal; the other axis is ignored until the enclosure
        // returns to its neutral zone for NeutralRearmMs.
        const float absRoll=absf_(latest.roll), absPitch=absf_(latest.pitch);
        if(navAxis){
            const bool neutral=absRoll<exitDeg&&absPitch<exitDeg&&!moving;
            if(neutral){
                if(!neutralSince) neutralSince=now;
                if(uint32_t(now-neutralSince)>=NeutralRearmMs){
                    navAxis=0; tiltState=0; pitchState=0; neutralSince=0;
                }
            }else neutralSince=0;
        }else if(settled&&tiltAngle<NavMaxTiltDeg){
            if(absRoll>=enterDeg||absPitch>=enterDeg){
                if(absRoll>=absPitch){
                    navAxis=1; tiltState=latest.roll>0?int8_t(1):int8_t(-1);
                    ++attemptTilt;
                    emit(tiltState>0?MotionEvent::TiltRight:MotionEvent::TiltLeft,now,NavGapMs);
                }else{
                    navAxis=2; pitchState=latest.pitch>0?int8_t(1):int8_t(-1);
                    ++attemptPitch;
                    emit(pitchState>0?MotionEvent::TiltBack:MotionEvent::TiltForward,now,NavGapMs);
                }
            }
        }

        // Tap: a sharp transient that DECAYS quickly, then a short quiet window.
        // The candidate is armed when |a| jumps past TapDeltaG and resolved later,
        // never at the spike itself:
        //  - back near 1 g within TapDecayMs -> it was a flick: KEEP the candidate
        //    until the enclosure has been quiet for TapStillMs, then emit
        //    Tap/DoubleTap exactly once. Stillness can only begin after the force
        //    is gone, so the quiet window is measured from decay, not from spike.
        //  - still far from 1 g when the window expires -> sustained force (set
        //    down hard, shoved, dropped): consume the candidate silently.
        // While shakeEnergy says the enclosure is being agitated no tap can fire,
        // so one shake is exactly one Shake event instead of shake+tap+double tap.
        const float dev=mag-1.0f;
        if(shakeEnergy>=ShakeEnergy*0.5f){
            if(spikeSince){ spikeSince=0; decayedAt=0; spikePeak=0; }
        } else {
            if(!spikeSince&&(dev>TapDeltaG||dev<-TapDeltaG)){ spikeSince=now; decayedAt=0; spikePeak=absf_(dev); }
            else if(spikeSince){
                if(absf_(dev)<0.30f){
                    if(!decayedAt) decayedAt=now;
                    // stillSince is 0 while moving and stamps the moment motion
                    // ENDED, so this asks "has the enclosure been quiet for
                    // TapStillMs", not "was it quiet that long before the spike".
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

    // Clamped so a bad preference can never make navigation trigger on noise or
    // make the neutral band wider than the entry threshold.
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
    void noteBusFault(){ ++busFaults; }

    // Diagnostics for the bench verification matrix.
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
