#pragma once

// Portable 8-bit chiptune voice synthesizer and settings codec.
//
// Deliberately has no Arduino or ESP-IDF dependency (matching Haptics.h and
// MotionCore.h) so every melody, priority-interrupt rule, duty-cycle volume
// envelope, quiet/focus policy gate, and CRC preference codec is covered on the
// host by tests/chiptune_test.cpp.
//
// Preferences live in their own versioned 8-byte `sound-v1` record in NVS; the
// V8 gameplay save is never touched.

#include <stddef.h>
#include <stdint.h>
#include "Haptics.h"
#include "SaveCodec.h"

namespace pocketpal {

// Standard equal-tempered 8-bit chiptune pitches (Hz) in the sweet 500-2700 Hz
// pocket piezo band where small passive buzzers sound warm, crisp, and cute.
namespace Note {
    constexpr uint16_t Rest = 0;
    constexpr uint16_t G4 = 392, A4 = 440, B4 = 494;
    constexpr uint16_t C5 = 523, Cs5 = 554, D5 = 587, Ds5 = 622, E5 = 659, F5 = 698, Fs5 = 740, G5 = 784, Ab5 = 831, A5 = 880, Bb5 = 932, B5 = 988;
    constexpr uint16_t C6 = 1047, Cs6 = 1109, D6 = 1175, Ds6 = 1245, E6 = 1319, F6 = 1397, Fs6 = 1480, G6 = 1568, A6 = 1760, B6 = 1976;
    constexpr uint16_t C7 = 2093, D7 = 2349, E7 = 2637, G7 = 3136;
}

struct SoundSettings {
    bool enabled=true;
    bool web=true;
    bool ambient=true;
    bool quiet=true;        // mute ambient motion/alert chimes at night
    uint8_t volume=100;     // 25 (Soft), 50 (Cozy), 75 (Crisp), 100 (full output)
    uint8_t voice=0;        // 0 Pocket 8-bit, 1 Cozy Bell (+octave shimmer), 2 Low-Bit
    bool valid()const{
        return volume>=10&&volume<=100&&voice<=2;
    }
};

enum : size_t { SOUND_PREFS_SIZE=8 };

inline void encodeSound(const SoundSettings& s,uint8_t* b){
    for(size_t i=0;i<SOUND_PREFS_SIZE;i++) b[i]=0;
    b[0]=(s.enabled?1:0)|(s.web?2:0)|(s.ambient?4:0)|(s.quiet?8:0);
    b[1]=s.volume;
    b[2]=s.voice;
    b[3]=2; // schema version 2
    write32(b+4,saveCRC(b,4));
}

inline bool decodeSound(const uint8_t* b,size_t n,SoundSettings& out){
    if(n!=SOUND_PREFS_SIZE||(b[3]!=1&&b[3]!=2)||read32(b+4)!=saveCRC(b,4)) return false;
    SoundSettings s;
    s.enabled=(b[0]&1)!=0;
    s.web=(b[0]&2)!=0;
    s.ambient=(b[0]&4)!=0;
    s.quiet=(b[0]&8)!=0;
    s.volume=b[1];
    s.voice=b[2];
    if(b[3]==1&&s.volume==75) s.volume=100;
    if(!s.valid()) return false;
    out=s;
    return true;
}

inline const char* soundVoiceName(uint8_t voice){
    return voice==1?"Bell":voice==2?"LoBit":"8-Bit";
}

inline bool soundAllowed(const SoundSettings& s,FeedbackSource src,bool quietHours,bool focusActive,Effect e){
    if(!s.enabled||e==Effect::Silent||e>=Effect::Count) return false;
    if(src==FeedbackSource::Preview) return !focusActive;
    if(src==FeedbackSource::Web&&!s.web) return false;
    if(src==FeedbackSource::Ambient){
        if(!s.ambient) return false;
        if(s.quiet&&quietHours) return false;
        // During active focus, ambient motion/bite noises stay muted, EXCEPT the
        // completion chime (Effect::FocusDone) when the timer finishes!
        if(focusActive&&e!=Effect::FocusDone) return false;
    }
    return true;
}

struct ChipNote {
    uint16_t hz;
    uint16_t ms;
};

struct ChipTune {
    ChipNote steps[10];
    uint8_t count;
    uint8_t priority;
};

// Cute, expressive 8-bit PocketPal sound palette mapped 1-to-1 with every
// semantic interaction Effect across navigation, care, focus, and world play.
inline ChipTune chiptune(Effect e){
    using namespace Note;
    switch(e){
    // Crisp Game Boy / Tamagotchi UI cursor blip
    case Effect::Tick:
        return {{{E6,16}},1,1};
    // Happy two-note coin/confirm chirp (C6 -> G6)
    case Effect::Click:
        return {{{C6,24},{Rest,10},{G6,38}},3,2};
    // Tactile hollow wood-pop / portal entry (G5 -> C6 -> E6)
    case Effect::Knock:
        return {{{G5,22},{C6,22},{E6,36}},3,3};
    // Gentle descending "uh-oh" double-boop (Eb5 -> C5)
    case Effect::Error:
        return {{{Ds5,45},{Rest,22},{C5,80}},3,3};
    // Warm bunny purr / cuddle arpeggio (C5 -> E5 -> G5 -> C6)
    case Effect::Heartbeat:
        return {{{C5,32},{E5,32},{G5,36},{C6,58}},4,2};
    // Sparkly 8-bit victory fanfare (C6 -> E6 -> G6 -> C7!)
    case Effect::Celebrate:
        return {{{C6,45},{E6,45},{G6,45},{Rest,16},{C7,115}},5,4};
    // Cozy downward settle / back sigh (E5 -> C5)
    case Effect::Soft:
        return {{{E5,22},{C5,30}},2,1};
    // Crunchy carrot nibble-nibble-gulp!
    case Effect::Munch:
        return {{{A5,24},{Cs6,22},{Rest,24},{A5,24},{D6,36}},5,2};
    // Breezy adventure departure whistle (G5 -> A5 -> B5 -> D6)
    case Effect::Depart:
        return {{{G5,38},{A5,38},{B5,38},{D6,78}},4,3};
    // Rising water-droplet bloop (F5 -> A5 -> C6 -> F6)
    case Effect::Water:
        return {{{F5,24},{A5,24},{C6,26},{F6,44}},4,2};
    // Tink-tink-sparkle workshop craft anvil!
    case Effect::Craft:
        return {{{D6,26},{Rest,32},{D6,26},{Rest,32},{A6,72}},5,3};
    // Excited bobber splash alert! (E6 -> B6 -> E6 -> B6)
    case Effect::Bite:
        return {{{E6,34},{B6,40},{Rest,18},{E6,34},{B6,54}},5,4};
    // Cozy reading-session complete melody (C6 -> D6 -> E6 -> G6 -> E6 -> C7)
    case Effect::FocusDone:
        return {{{C6,55},{D6,55},{E6,55},{G6,75},{Rest,20},{E6,45},{C7,140}},7,5};
    // Tilt armed: a tiny dry contact tick, heard at the threshold BEFORE the step.
    // This is the guidance cue: "you are far enough, hold there".
    case Effect::TiltArm:
        return {{{A5,9},{Rest,5},{Cs6,11}},2,1};
    // Tilt committed: brighter and shorter than the button Tick so a step caused by
    // tilting never sounds like a button press.
    case Effect::TiltStep:
        return {{{B5,13}},1,1};
    // Tilt deliberately ignored (focus hold, setup): dull, low, obviously not a step.
    case Effect::TiltBlocked:
        return {{{A4,24},{Rest,22},{E5,34}},2,2};
    // Section change: entering or leaving a screen.
    case Effect::Nav:
        return {{{E5,16},{Rest,6},{B5,24}},2,2};
    // Gentle pocket-watch reminder chime (G6 -> E6 -> G6 -> C7)
    case Effect::Reminder:
        return {{{G6,48},{E6,48},{Rest,24},{G6,48},{C7,90}},5,4};
    default:
        return {{{0,0}},0,0};
    }
}

// Non-blocking 8-bit chiptune sequencer driven on the 5ms hardware feedback task.
class ChiptuneEngine {
    ChipTune active{};
    SoundSettings settings{};
    uint8_t step=0;
    uint32_t stepAt=0, lastNoteAt=0;
    bool playing=false;

    uint16_t pitchFor(uint16_t baseHz)const{
        if(!baseHz) return 0;
        uint32_t hz=baseHz;
        if(settings.voice==1) hz=(hz*5u)/4u;      // Cozy Bell: sweet major-third crystalline lift
        else if(settings.voice==2) hz=(hz*3u)/4u; // LoBit: warm retro lower register
        if(hz<180u) hz=180u;
        if(hz>4200u) hz=4200u;
        return uint16_t(hz);
    }

    // At 8-bit PWM resolution, 128/255 gives the GPIO's full 3.3 V square-wave
    // swing and maximum fundamental for a passive piezo; more duty is not louder.
    uint8_t dutyFor()const{
        if(!settings.enabled) return 0;
        return uint8_t((uint16_t(settings.volume)*128u+50u)/100u);
    }

    template<class Driver>
    void applyStep(Driver& d){
        const ChipNote n=active.steps[step];
        if(n.hz==0) d.off();
        else d.tone(pitchFor(n.hz),dutyFor());
    }

public:
    bool busy()const{ return playing; }
    const SoundSettings& config()const{ return settings; }

    template<class Driver>
    void configure(const SoundSettings& s,Driver& d){
        settings=s;
        playing=false;
        step=0;
        d.off();
    }

    template<class Driver>
    bool request(Effect e,uint32_t now,Driver& d){
        if(!settings.enabled||e==Effect::Silent||e>=Effect::Count) return false;
        const ChipTune t=chiptune(e);
        if(!t.count) return false;
        if(playing){
            // Higher-priority melodies (e.g. Celebrate, FocusDone, Error) preempt ticks;
            // rapid equal-priority Tick blips may re-trigger after 22ms for snappy scrubbing!
            const bool rapidTick=(e==Effect::Tick&&t.priority==active.priority&&uint32_t(now-stepAt)>=22u);
            if(t.priority<=active.priority&&!rapidTick) return false;
        } else if(lastNoteAt&&e==Effect::Tick&&uint32_t(now-lastNoteAt)<18u){
            return false;
        }
        active=t;
        step=0;
        stepAt=now;
        playing=true;
        applyStep(d);
        return true;
    }

    template<class Driver>
    void tick(uint32_t now,Driver& d){
        if(!playing) return;
        const uint16_t dur=active.steps[step].ms;
        if(uint32_t(now-stepAt)<dur) return;
        // Guard against stale replay after a long task block.
        if(uint32_t(now-stepAt)>uint32_t(dur)+120u){
            stop(now,d);
            return;
        }
        if(++step>=active.count){
            stop(now,d);
            return;
        }
        stepAt=now;
        applyStep(d);
    }

    template<class Driver>
    void stop(uint32_t now,Driver& d){
        playing=false;
        lastNoteAt=now?now:1u;
        d.off();
    }
};

} // namespace pocketpal
