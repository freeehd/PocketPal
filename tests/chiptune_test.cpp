#include "Chiptune.h"
#include <cassert>
#include <cstring>
using namespace pocketpal;

struct FakeBuzzer {
    uint16_t hz=0;
    uint8_t duty=0;
    unsigned tones=0, offs=0;
    void tone(uint16_t f,uint8_t d){ assert(f>=180&&f<=4200&&d>0&&d<=128); hz=f; duty=d; ++tones; }
    void off(){ hz=0; duty=0; ++offs; }
};

int main(){
    // 1. Default settings are valid and usable without NVS.
    SoundSettings def;
    assert(def.enabled&&def.volume==100&&def.voice==0&&def.valid());

    // 2. Round-trip persistence & corruption rejection for sound-v1.
    for(unsigned vol=25;vol<=100;vol+=25)for(unsigned v=0;v<3;v++)for(unsigned en=0;en<2;en++){
        SoundSettings s; s.enabled=en!=0; s.volume=uint8_t(vol); s.voice=uint8_t(v);
        s.web=(v%2)==0; s.ambient=(vol%50)==0; s.quiet=en==1;
        uint8_t b[SOUND_PREFS_SIZE]; encodeSound(s,b);
        SoundSettings out; assert(decodeSound(b,sizeof(b),out));
        assert(out.enabled==s.enabled&&out.volume==s.volume&&out.voice==s.voice);
        assert(out.web==s.web&&out.ambient==s.ambient&&out.quiet==s.quiet);
    }
    { SoundSettings s; uint8_t b[SOUND_PREFS_SIZE]; encodeSound(s,b); SoundSettings out;
      for(unsigned i=0;i<sizeof(b);i++){ b[i]^=0x20; assert(!decodeSound(b,sizeof(b),out)); b[i]^=0x20; }
      assert(!decodeSound(b,sizeof(b)-1,out)); }
    { SoundSettings old; old.volume=75; uint8_t b[SOUND_PREFS_SIZE]; encodeSound(old,b);
      b[3]=1; write32(b+4,saveCRC(b,4)); SoundSettings out;
      assert(decodeSound(b,sizeof(b),out)&&out.volume==100);
      old.volume=50; encodeSound(old,b); b[3]=1; write32(b+4,saveCRC(b,4));
      assert(decodeSound(b,sizeof(b),out)&&out.volume==50); }

    // 3. Every semantic Effect (except Silent) maps to a valid multi-note or blip chiptune.
    for(unsigned i=1;i<unsigned(Effect::Count);i++){
        ChipTune t=chiptune(Effect(i));
        assert(t.count>=1&&t.count<=10&&t.priority>=1);
    }

    // 4. Sequencer steps through notes + rests and shuts GPIO down cleanly at end.
    ChiptuneEngine eng; FakeBuzzer bz; eng.configure(def,bz);
    assert(!eng.busy()&&bz.hz==0);
    assert(eng.request(Effect::Click,100,bz)&&eng.busy()&&bz.hz==Note::C6&&bz.duty==128);
    eng.tick(124,bz); assert(eng.busy()&&bz.hz==0);          // 10ms rest between notes
    eng.tick(134,bz); assert(eng.busy()&&bz.hz==Note::G6);   // second note
    eng.tick(172,bz); assert(!eng.busy()&&bz.hz==0);         // finished -> off()

    // 5. Higher-priority fanfare preempts a lower-priority UI tick immediately.
    assert(eng.request(Effect::Tick,200,bz)&&bz.hz==Note::E6);
    assert(eng.request(Effect::Celebrate,205,bz)&&bz.hz==Note::C6);
    eng.stop(210,bz); assert(!eng.busy()&&bz.hz==0);
    SoundSettings half; half.volume=50; eng.configure(half,bz);
    assert(eng.request(Effect::Click,220,bz)&&bz.duty==64);

    // 6. Focus & Quiet policy: ambient motion ticks mute during active focus,
    //    while FocusDone still plays its completion melody!
    assert(!soundAllowed(def,FeedbackSource::Ambient,false,true,Effect::Tick));
    assert(soundAllowed(def,FeedbackSource::Ambient,false,true,Effect::FocusDone));
    assert(!soundAllowed(def,FeedbackSource::Ambient,true,false,Effect::Tick));
    assert(soundAllowed(def,FeedbackSource::Button,true,true,Effect::Click));
}
