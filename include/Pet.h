#pragma once
#include <stdint.h>

namespace pocketpal {
enum class Mood : uint8_t { Content, Happy, Sleepy, Hungry };
enum class Action : uint8_t { Feed, Pet, Play, Rest };
struct Pet {
    uint8_t happiness=65, energy=80, fullness=75, bond=0;
    uint32_t xp=0, coins=0, ageMinutes=0;
    static uint8_t clamp(int n) { return n<0?0:n>100?100:n; }
    static uint32_t add(uint32_t n, uint32_t delta) { return n>UINT32_MAX-delta?UINT32_MAX:n+delta; }
    bool valid() const { return happiness<=100 && energy<=100 && fullness<=100 && bond<=100; }
    void act(Action action) {
        switch(action) {
            case Action::Feed: fullness=clamp(fullness+20); happiness=clamp(happiness+3); break;
            case Action::Pet: happiness=clamp(happiness+12); bond=clamp(bond+1); break;
            case Action::Play: happiness=clamp(happiness+15); energy=clamp(energy-10); fullness=clamp(fullness-5); break;
            case Action::Rest: energy=clamp(energy+25); break;
        }
    }
    // Simulates powered-on time only until a trusted wall clock is implemented.
    void minute() {
        ageMinutes=add(ageMinutes,1);
        if(ageMinutes%10==0) {
            energy=energy<=30?clamp(energy+15):clamp(energy-2);
            fullness=fullness<=30?clamp(fullness+15):clamp(fullness-2);
            happiness=clamp(happiness>45?happiness-1:happiness);
        }
    }
    Mood mood() const {
        if(energy<=35) return Mood::Sleepy;
        if(fullness<=35) return Mood::Hungry;
        if(happiness>=80) return Mood::Happy;
        return Mood::Content;
    }
};
inline const char* moodName(Mood m) {
    switch(m) { case Mood::Happy:return "Happy"; case Mood::Sleepy:return "Sleepy"; case Mood::Hungry:return "Hungry"; default:return "Content"; }
}
}
