// Native tests for the gesture classifier (docs/MOTION_SENSE_PLAN.md invariant:
// "gesture recognition emits semantic events; nothing upstream consumes raw
// values"). Drives MotionCore with synthetic motion traces so the arming, gating
// and safety rules are proven on the host, not only on an enclosure.
#include "MotionCore.h"
#include <cassert>
#include <cmath>
using namespace pocketpal;

static const uint32_t DT=MotionCore::SampleIntervalMs;

// Synthesise an accelerometer reading whose reported relative angles match the
// arguments. rollDeg/pitchDeg are the tilt the classifier should see; gyro is the
// per-axis rate; mag scales the gravity vector (1.0 = still, >1.2 = being moved).
// A real lift also produces gyro spikes; the transient is modelled with `mag`
// because that is what the classifier's movement test reacts to here.
static MotionReading pose(float rollDeg,float pitchDeg,float gyro=0.0f,float mag=1.0f){
    MotionReading s;
    // Gravity in the device frame: rotate (0,0,1) about the screen y axis by
    // rollDeg, then about the screen x axis by pitchDeg. Unit length by
    // construction, so `mag` scales it without changing the pose.
    const float r=rollDeg*0.0174532925f,p=pitchDeg*0.0174532925f;
    s.ax=mag*std::sin(r);
    s.ay=mag*(-std::cos(r)*std::sin(p));
    s.az=mag*(std::cos(r)*std::cos(p));
    s.gx=gyro; s.gy=gyro; s.gz=gyro; s.valid=true;
    return s;
}

struct Sim {
    MotionCore c;
    uint32_t now=0;
    MotionEvent t(float roll,float pitch,float gyro=0.0f,float mag=1.0f){
        now+=DT; c.feed(pose(roll,pitch,gyro,mag),now); return c.takeEvent();
    }
    void hold(float roll,float pitch,unsigned samples,float gyro=0.0f,float mag=1.0f){
        for(unsigned i=0;i<samples;i++) t(roll,pitch,gyro,mag);
    }
    unsigned count(float roll,float pitch,unsigned samples,MotionEvent want,float gyro=0.0f,float mag=1.0f){
        unsigned hits=0; for(unsigned i=0;i<samples;i++) if(t(roll,pitch,gyro,mag)==want) ++hits; return hits;
    }
};

static bool isNavigationOrPreview(MotionEvent e){
    switch(e){
        case MotionEvent::TiltLeft: case MotionEvent::TiltRight:
        case MotionEvent::TiltForward: case MotionEvent::TiltBack:
        case MotionEvent::Pickup: case MotionEvent::PutDown:
        case MotionEvent::FlipOver: case MotionEvent::Unflip:
        case MotionEvent::Tap: case MotionEvent::DoubleTap: case MotionEvent::Shake:
            return true;
        default: return false;
    }
}

int main(){
    // 1. a flat, still boot arms the neutral pose in the intended window and
    //    produces no events during acquisition.
    { Sim s; s.hold(0,0,24);
      assert(s.c.baselineArmed()&&s.c.armTier()==0&&s.c.eventCount()==0); }

    // 2. regression: an uncalibrated MPU-6050 clone resting at 12 deg/s used to
    //    fail "24 consecutive stationary samples" forever, so NO gesture could
    //    ever fire even though the transport reported ready.
    { Sim s; s.hold(0,0,300,12.0f);
      assert(s.c.baselineArmed()&&s.c.armTier()==1&&s.c.eventCount()==0); }

    // 3. regression: a single desk vibration no longer restarts acquisition.
    { Sim s; for(unsigned i=0;i<60;i++) s.t(0,0,0,i==30?1.5f:1.0f);
      assert(s.c.baselineArmed()); }

    // 4. the neutral pose is relative: booting tilted still navigates correctly.
    { Sim s; s.hold(18,0,40); assert(s.c.baselineArmed());
      assert(s.count(40,0,40,MotionEvent::TiltRight)==1);
      for(unsigned i=0;i<100;i++) assert(s.t(40,0)==MotionEvent::None);   // holding must not repeat
      s.hold(18,0,60);                                                    // neutral re-arm
      assert(s.count(40,0,40,MotionEvent::TiltRight)==1);
      s.hold(18,0,60);
      assert(s.count(-40,0,40,MotionEvent::TiltLeft)==1); }

    // 5. regression: lifting the rabbit and HOLDING it still used to be impossible
    //    after 1.2 s because pickup demanded recent movement.
    { Sim s; s.hold(0,0,40);
      s.hold(0,0,3,0.0f,1.4f);
      assert(s.count(35,0,150,MotionEvent::Pickup)==1);
      assert(s.c.isLifted());
      // regression: a tilt that also reads as a pickup must still deliver the
      // navigation intent - a depth-1 slot used to swallow one of them.
      assert(s.c.eventCount()>=2); }
    { Sim s; s.hold(0,0,40); s.hold(0,0,3,0.0f,1.4f);
      unsigned right=0, pickup=0;
      for(unsigned i=0;i<40;i++){ MotionEvent e=s.t(40,0); if(e==MotionEvent::TiltRight)++right; if(e==MotionEvent::Pickup)++pickup; }
      assert(right==1&&pickup==1);
      s.hold(35,0,3,0.0f,1.4f); s.hold(0,0,60);
      assert(s.c.baselineArmed()); }

    // 6. put-down is a separate, latched reaction.
    { Sim s; s.hold(0,0,40); s.hold(0,0,3,0.0f,1.4f);
      assert(s.count(35,0,150,MotionEvent::Pickup)==1&&s.c.isLifted());
      s.hold(35,0,3,0.0f,1.4f);
      assert(s.count(0,0,120,MotionEvent::PutDown)==1&&!s.c.isLifted()); }

    // 7. active focus suppresses navigation but keeps companion reactions, and
    //    both suppressions are counted rather than silently discarded.
    { Sim s; s.hold(0,0,40); s.c.setNavigationAllowed(false);
      s.hold(0,0,60);
      // A 20 deg tilt stays under the "in hand" threshold, so it can only be a
      // navigation event - during focus that must be blocked, and counted.
      assert(s.count(20,0,40,MotionEvent::TiltRight)==0);
      assert(s.c.eventCount()==0&&s.c.gateCount()>0);
      s.hold(0,0,60);
      // Companion reactions deliberately survive the focus gate.
      s.hold(0,0,3,0.0f,1.4f);
      assert(s.count(35,0,150,MotionEvent::Pickup)==1); }

    // 8. setup mode blocks everything (still visibly counted).
    { Sim u; u.hold(0,0,40); u.c.setCompanionAllowed(false); u.c.setNavigationAllowed(false);
      u.hold(0,0,3,0.0f,1.4f); unsigned any=0;
      for(unsigned i=0;i<200;i++) if(u.t(45,0)!=MotionEvent::None) ++any;
      assert(any==0&&u.c.gateCount()>0); }

    // 9. safety contract: across a wide synthetic sweep the classifier may only
    //    ever produce navigation/preview intent, never a committed action.
    { Sim s; s.hold(0,0,40); const float a[]={-90,-45,-25,0,25,45,90}; unsigned seen=0;
      for(unsigned i=0;i<7;i++) for(unsigned j=0;j<7;j++) for(unsigned k=0;k<12;k++){
          MotionEvent e=s.t(a[i],a[j],(k%3)*20.0f,1.0f+0.1f*float(k%2));
          if(e!=MotionEvent::None){ ++seen; assert(isNavigationOrPreview(e)); } }
      assert(seen>0); }

    // 10. tap then a second tap inside the window reads as a double tap.
    { Sim s; s.hold(0,0,40);
      assert(s.t(0,0,0.0f,1.9f)==MotionEvent::Tap);
      s.hold(0,0,1,0.0f,1.6f); s.hold(0,0,1,0.0f,1.35f); s.hold(0,0,1,0.0f,1.1f); s.hold(0,0,1,0.0f,1.0f);
      assert(s.t(0,0,0.0f,1.9f)==MotionEvent::DoubleTap); }

    // 11. shake is throttled to one semantic event per 700 ms even under
    //     continuous agitation, so a wobble cannot flood the queue.
    { Sim s; s.hold(0,0,40); unsigned shakes=s.count(0,0,100,MotionEvent::Shake,70.0f);
      assert(shakes>=2&&shakes<=4); }

    // 12. regression: being carried (never settled) must not browse menus.
    { Sim s; s.hold(0,0,40); unsigned nav=0;
      for(unsigned i=0;i<200;i++){ if(s.t(30,0,0.0f,i%2?1.25f:0.75f)!=MotionEvent::None) ++nav; }
      assert(nav==0); }

    // 13. sensitivity moves the deliberate-tilt threshold and the settle window,
    //     and nothing else: a 12 degree tilt browses on Bold and does not on Gentle.
    { Sim s; s.c.setTuning(10.0f,5.0f,180); s.hold(0,0,40);
      assert(s.count(12,0,40,MotionEvent::TiltRight)==1); }
    { Sim s; s.c.setTuning(18.0f,9.0f,400); s.hold(0,0,40);
      assert(s.count(12,0,60,MotionEvent::TiltRight)==0);
      // the safety gate is untouched by sensitivity
      s.c.setNavigationAllowed(false);
      assert(s.count(30,0,80,MotionEvent::TiltRight)==0&&s.c.gateCount()>0); }

    // 14. flip detection needs a sustained inverted, settled pose.
    { Sim s; s.hold(0,0,40); s.hold(0,0,3,0.0f,1.4f);
      assert(s.count(0,175,60,MotionEvent::FlipOver)==1);
      assert(s.c.isFlipped());
      s.hold(0,175,3,0.0f,1.4f);
      assert(s.count(0,0,60,MotionEvent::Unflip)==1); }
}
