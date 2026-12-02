// Native tests for motion preferences and the UI wording that depends on them.
// The rule under test: the screen must never advertise a gesture that cannot
// work right now (no sensor, input off, still centring, or gated by focus).
#include "MotionUi.h"
#include "MotionCore.h"
#include <cassert>
#include <cstring>
using namespace pocketpal;

static unsigned len(const char* s){unsigned n=0;while(s[n])++n;return n;}

int main(){
    // 1. defaults are usable and valid without any stored record.
    MotionSettings d;assert(d.enabled&&d.sensitivity==1&&d.valid());

    // 2. round trip through the versioned record, including the disabled state.
    for(unsigned level=0;level<3;level++)for(unsigned on=0;on<2;on++){
        MotionSettings s;s.enabled=on!=0;s.sensitivity=uint8_t(level);
        uint8_t b[MOTION_PREFS_SIZE];encodeMotion(s,b);
        MotionSettings out;assert(decodeMotion(b,sizeof(b),out));
        assert(out.enabled==s.enabled&&out.sensitivity==s.sensitivity);
    }


    // Legacy version-1 Bold migrates to Balanced instead of keeping its old,
    // twitchy threshold after the redesigned controls are installed.
    { uint8_t old[MOTION_PREFS_SIZE]={1,2,1,0,0,0,0,0};
      write32(old+4,saveCRC(old,4));MotionSettings migrated;
      assert(decodeMotion(old,sizeof(old),migrated));
      assert(migrated.enabled&&migrated.sensitivity==1); }

    // 3. corruption, wrong length, unstamped record and out-of-range values are rejected.
    { MotionSettings s;uint8_t b[MOTION_PREFS_SIZE];encodeMotion(s,b);MotionSettings out;
      for(unsigned i=0;i<sizeof(b);i++){b[i]^=0x40;assert(!decodeMotion(b,sizeof(b),out));b[i]^=0x40;}
      assert(!decodeMotion(b,sizeof(b)-1,out));
      b[2]=0;assert(!decodeMotion(b,sizeof(b),out));
      encodeMotion(s,b);b[1]=9;assert(!decodeMotion(b,sizeof(b),out)); }

    // 4. sensitivity is monotonic: gentler means more tilt and more stillness,
    //    and the neutral re-arm band always stays inside the entry threshold.
    { MotionTuning g=motionTuning(0),n=motionTuning(1),b=motionTuning(2);
      assert(g.enterDeg>n.enterDeg&&n.enterDeg>b.enterDeg);
      assert(g.settleMs>n.settleMs&&n.settleMs>b.settleMs);
      assert(g.exitDeg<g.enterDeg&&n.exitDeg<n.enterDeg&&b.exitDeg<b.enterDeg);
      assert(std::strcmp(motionSensitivityName(0),"Gentle")==0);
      assert(std::strcmp(motionSensitivityName(1),"Balanced")==0);
      assert(std::strcmp(motionSensitivityName(2),"Quick")==0);
      assert(std::strcmp(motionSensitivityName(7),"Balanced")==0); }

    // 5. a bad preference can never make the classifier trigger on noise.
    { MotionCore c;c.setTuning(0.5f,0.1f,5);
      assert(c.enterThreshold()==MotionCore::TiltEnterDeg&&c.settleWindow()==MotionCore::SettleMs);
      c.setTuning(20.0f,25.0f,300);assert(c.exitThreshold()<c.enterThreshold()); }

    // 6. state precedence: absent beats off beats centring beats gated.
    assert(motionInputState(false,false,false,false)==MotionInputState::Absent);
    assert(motionInputState(true,false,true,true)==MotionInputState::Off);
    assert(motionInputState(true,true,false,true)==MotionInputState::Arming);
    assert(motionInputState(true,true,true,false)==MotionInputState::Gated);
    assert(motionInputState(true,true,true,true)==MotionInputState::Ready);

    // 7. hints only promise tilt when tilt will actually browse.
    for(unsigned i=0;i<5;i++){
        MotionInputState s=MotionInputState(i);
        const char* browse=motionBrowseHint(s);const char* dial=motionDialHint(s);
        const bool ready=s==MotionInputState::Ready;
        assert((std::strcmp(browse,"Tilt L/R")==0)==ready);
        assert((std::strstr(dial,"Tilt")!=nullptr)==ready);
        // 5x7 is 6px per glyph: the left footer slot must stay clear of "2 OK".
        assert(len(browse)<=8);
        assert(len(dial)<=21);
        assert(len(motionStateLabel(s))<=21);
    }

    // 8. the centring readout shows real progress and stays inside the strip.
    { char out[24];
      motionProgressLabel(MotionInputState::Arming,7,24,out,sizeof(out));
      assert(std::strcmp(out,"Centring 7/24")==0);
      motionProgressLabel(MotionInputState::Arming,0,0,out,sizeof(out));
      assert(std::strcmp(out,"Centring")==0);
      motionProgressLabel(MotionInputState::Gated,0,24,out,sizeof(out));
      assert(std::strcmp(out,"Focus paused")==0);
      motionProgressLabel(MotionInputState::Ready,24,24,out,sizeof(out));
      assert(std::strcmp(out,"Ready")==0); }
    // 9. the OLED lane clamps angles and keeps neutral centred.
    assert(motionSliderX(-30.0f,64,40,30.0f)==24);
    assert(motionSliderX(0.0f,64,40,30.0f)==64);
    assert(motionSliderX(30.0f,64,40,30.0f)==104);
    assert(motionSliderX(60.0f,64,40,30.0f)==104);
    // 10. progress is bounded and safely handles a zero-duration window.
    assert(motionHoldPercent(0,120)==0);
    assert(motionHoldPercent(60,120)==50);
    assert(motionHoldPercent(120,120)==100);
    assert(motionHoldPercent(1,0)==100);

}
