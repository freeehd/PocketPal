// Native tests for the gesture classifier (docs/MOTION_SENSE_PLAN.md invariant:
// "gesture recognition emits semantic events; nothing upstream consumes raw
// values"). Drives MotionCore with synthetic motion traces so the arming, gating
// and safety rules are proven on the host, not only on an enclosure.
#include "MotionCore.h"
#include "MotionMount.h"
#include <cassert>
#include <cmath>
using namespace pocketpal;

static const uint32_t DT=MotionCore::SampleIntervalMs;

// Synthesise an accelerometer reading whose reported relative angles match the
// arguments. rollDeg/pitchDeg are the tilt the classifier should see; gyro is the
// per-axis rate; mag scales the gravity vector (1.0 = still, >1.2 = being moved).
// A real lift also produces gyro spikes; the transient is modelled with `mag`
// because that is what the classifier's movement test reacts to here.
//
// Device-frame axes: x right, y up the screen face (toward the top edge), z out
// of the screen. Screen flat and upright, gravity reads (0,0,+1).
// The pitch argument follows the classifier's sign convention: POSITIVE means
// the top edge tilts AWAY from the user (leaning back), NEGATIVE tips it TOWARD
// the user (forward, like nodding yes). In that gesture the gravity vector falls
// toward the bottom edge, i.e. ay grows POSITIVE - hence the +sin(p) below. An
// earlier revision used -sin(p), which encoded the opposite convention and made
// every forward/backward assertion read backwards against the firmware.
static MotionReading pose(float rollDeg,float pitchDeg,float gyro=0.0f,float mag=1.0f){
    MotionReading s;
    // Gravity in the device frame: rotate (0,0,1) about the screen y axis by
    // rollDeg, then about the screen x axis by pitchDeg. Unit length by
    // construction, so `mag` scales it without changing the pose.
    const float r=rollDeg*0.0174532925f,p=pitchDeg*0.0174532925f;
    s.ax=mag*std::sin(r);
    s.ay=mag*(std::cos(r)*std::sin(p));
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
    // A horizontally flipped MPU-6050 reverses the left/right logical axis.
    {
        const MotionVector3 mapped=mpu6050ToPocketPal({1.0f,2.0f,3.0f});
        assert(mapped.x==-2.0f);
        assert(mapped.y==-1.0f);
        assert(mapped.z==-3.0f);
    }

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

    // 4b. A diagonal lean is one clear intent: the dominant axis wins and the
    //     other axis cannot emit another action until the enclosure re-centres.
    { Sim s; s.hold(0,0,40); unsigned right=0,diagonal=0,forward=0;
      for(unsigned i=0;i<40;i++){ MotionEvent e=s.t(22,-15); if(e==MotionEvent::TiltRight)++right; if(e==MotionEvent::TiltForward||e==MotionEvent::TiltBack)++diagonal; }
      assert(right==1&&diagonal==0&&s.c.navigationAxis()==1);
      for(unsigned i=0;i<30;i++) assert(s.t(22,-15)==MotionEvent::None);
      s.hold(0,0,20); assert(!s.c.navigationAxisLocked());
      for(unsigned i=0;i<40;i++) if(s.t(0,-22)==MotionEvent::TiltForward)++forward;
      assert(forward==1); }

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

    // 10. tap is a sharp transient that DECAYS back to ~1 g and is followed by a
    //     short quiet window: a flick on the plush, not a sustained shove. The
    //     spike sample itself must NOT report an event yet (the candidate is still
    //     in flight), and neither may the samples inside the post-flick quiet
    //     window; the Tap arrives exactly once, when both have elapsed. A second
    //     flick inside the double-tap window resolves as DoubleTap - never as two
    //     Taps plus a menu jump.
    { Sim s; s.hold(0,0,40);
      assert(s.t(0,0,0.0f,2.0f)==MotionEvent::None);            // spike: candidate only
      assert(s.t(0,0)==MotionEvent::None);                      // decayed, still within TapDecayMs
      unsigned taps=0; for(unsigned i=0;i<8;i++) if(s.t(0,0)==MotionEvent::Tap) ++taps;
      assert(taps==1);                                          // one Tap, at the quiet edge
      assert(s.t(0,0,0.0f,2.0f)==MotionEvent::None);            // second flick starts
      assert(s.t(0,0)==MotionEvent::None);
      unsigned doubles=0,twice=0;
      for(unsigned i=0;i<8;i++){ MotionEvent e=s.t(0,0); if(e==MotionEvent::DoubleTap)++doubles; if(e==MotionEvent::Tap)++twice; }
      assert(doubles==1&&twice==0); }                           // resolves as DoubleTap, not two Taps

    // 10b. regression: being set down firmly or shoved is a SUSTAINED force and
    //      must never produce phantom taps alongside its real gesture.
    { Sim s; s.hold(0,0,40); unsigned taps=0;
      for(unsigned i=0;i<30;i++) if(s.t(0,0,0.0f,1.9f)==MotionEvent::Tap||s.t(0,0,0.0f,1.9f)==MotionEvent::DoubleTap) ++taps;
      assert(taps==0); }                                        // constant 1.9 g: no decay, no tap

    // 10c. regression: one deliberate tilt is ONE navigation step. Tilting into
    //      the in-hand range crosses the threshold with a tap-like transient; the
    //      shake-energy guard and the decay rule must keep that from adding a
    //      phantom Tap (or DoubleTap) beside the browse event it already caused.
    { Sim s; s.hold(0,0,40); unsigned nav=0,taps=0;
      for(unsigned i=0;i<3;i++) if(s.t(0,30,40.0f,1.5f)!=MotionEvent::None) ++nav;   // the lift into the tilt
      for(unsigned i=0;i<40;i++){ MotionEvent e=s.t(0,30); if(e==MotionEvent::TiltBack)++nav; if(e==MotionEvent::Tap||e==MotionEvent::DoubleTap)++taps; }
      assert(nav>=1&&taps==0); }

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

    // 15. pitch SIGN CONVENTION, locked by direct sensor geometry rather than by
    //     the pose() helper alone. The accelerometer reads the UP vector: flat and
    //     screen-up reads (0,0,+1). RAISING the top edge (leaning back) tilts that
    //     reading toward +y, so ay > 0 must report POSITIVE pitch and fire TiltBack;
    //     dipping the top edge TOWARD the user (forward, nodding yes) gives ay < 0,
    //     NEGATIVE pitch and TiltForward. Same parity as roll: raising the right
    //     edge reads ax > 0 = positive roll = TiltRight. An earlier revision of this
    //     test fed +sin for "forward" - inverted gravity - and was used to justify
    //     negating the classifier, which made real forward tilts emit TiltBack
    //     (a no-op at Home). pose(), the OLED P+/B readout and the Safari gauge all
    //     agree with the geometry below; do not flip the classifier to satisfy a
    //     trace generator.
    { MotionCore c; uint32_t now=0;
      auto feed=[&](float ax,float ay,float az){ MotionReading r;
          r.ax=ax;r.ay=ay;r.az=az;now+=MotionCore::SampleIntervalMs;c.feed(r,now); };
      for(int i=0;i<40;i++) feed(0,0,1);                       // neutral: screen up
      assert(c.baselineArmed());
      for(int i=0;i<15;i++) feed(0,-std::sin(0.4363f),std::cos(0.4363f));  // ~25 deg forward: top edge dips toward user
      assert(c.pitchAngle()<-10.0f);                           // forward reads negative
      bool fwd=false,back=false; MotionEvent e;
      while((e=c.takeEvent())!=MotionEvent::None){ if(e==MotionEvent::TiltForward)fwd=true; if(e==MotionEvent::TiltBack)back=true; }
      assert(fwd&&!back);
      for(int i=0;i<60;i++) feed(0,0,1);                       // return to neutral
      for(int i=0;i<15;i++) feed(0,std::sin(0.4363f),std::cos(0.4363f));   // ~25 deg back: top edge raised
      assert(c.pitchAngle()>10.0f);                            // leaning back reads positive
      fwd=back=false;
      while((e=c.takeEvent())!=MotionEvent::None){ if(e==MotionEvent::TiltForward)fwd=true; if(e==MotionEvent::TiltBack)back=true; }
      assert(back&&!fwd); }

    // 16a. Placement snap on PutDown: picking up and placing back on a slightly
    //      different desk slope (e.g. 11 deg) zeroes roll/pitch immediately on PutDown.
    { Sim s; s.hold(0,0,40);
      s.hold(0,0,3,0.0f,1.4f);
      assert(s.count(35,0,80,MotionEvent::Pickup)==1&&s.c.isLifted());
      s.hold(11,0,3,0.0f,1.3f);
      assert(s.count(11,0,80,MotionEvent::PutDown)==1&&!s.c.isLifted());
      assert(s.c.autoRecenterCount()>=1);
      assert(std::fabs(s.c.rollAngle())<1.0f&&std::fabs(s.c.pitchAngle())<1.0f); }

    // 16b. Angled stand / plush prop placement (> HeldDeg): setting the device onto
    //      a 32 deg stand initially looks like HeldDeg, so `lifted` latches; after
    //      3 s of desk-grade stillness (0 gyro tremor), it recognises placement,
    //      emits PutDown, clears `lifted`, and zeroes the neutral frame!
    { Sim s; s.hold(0,0,40);
      s.hold(0,0,3,0.0f,1.4f);
      assert(s.count(32,0,30,MotionEvent::Pickup)==1&&s.c.isLifted());
      // 170 samples = 3.4 s of rock-solid desk stillness at 32 deg:
      assert(s.count(32,0,170,MotionEvent::PutDown)==1);
      assert(!s.c.isLifted()&&s.c.autoRecenterCount()>=1);
      assert(std::fabs(s.c.rollAngle())<1.0f);
      // Relative gestures from the 32 deg stand now work symmetrically!
      assert(s.count(52,0,30,MotionEvent::TiltRight)==1); }

    // 16c. Hand-tremor rejection: holding the device in hand at 32 deg with natural
    //      micro-tremor (6 deg/s gyro) must NOT auto-recenter or emit PutDown!
    { Sim s; s.hold(0,0,40);
      s.hold(0,0,3,0.0f,1.4f);
      assert(s.count(32,0,30,MotionEvent::Pickup)==1&&s.c.isLifted());
      assert(s.count(32,0,220,MotionEvent::PutDown,6.0f)==0);
      assert(s.c.isLifted()&&s.c.autoRecenterCount()==0); }

    // 16d. A held tilt on a desk is not a placement. Tilting the enclosure to 18
    //      deg and holding it there (desk-grade stillness, no tremor) used to be
    //      adopted as the new neutral after 3 s, which silently killed the axis
    //      the user was steering. The baseline must stay put inside the quiet
    //      window that follows a navigation event.
    { Sim s; s.hold(0,0,40);
      // Desk calibration: the step arrives early in the ramp (threshold 9 deg), so
      // the whole ramp counts as one gesture.
      assert(s.count(18,0,34,MotionEvent::TiltRight)==1);
      s.count(18,0,200,MotionEvent::TiltRight);      // 4 s of steady hold, no repeats
      assert(std::fabs(s.c.rollAngle())>10.0f);      // axis still points where it did
      assert(s.c.autoRecenterCount()==0); }

    // 16e. Idle micro-drift trim (8 s): a subtle 4 deg plush/thermal drift inside
    //      exitDeg silently trims back to 0.0 deg after 8 s of desk stillness
    //      without emitting any phantom navigation or companion event.
    { Sim s; s.hold(0,0,40);
      const uint32_t beforeEv=s.c.eventCount();
      s.hold(4.0f,-2.5f,430); // 8.6 s of quiet rest inside exitDeg
      assert(s.c.eventCount()==beforeEv);
      assert(s.c.autoRecenterCount()>=1);
      assert(std::fabs(s.c.rollAngle())<0.5f&&std::fabs(s.c.pitchAngle())<0.5f); }
}
