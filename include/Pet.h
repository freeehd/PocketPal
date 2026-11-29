#pragma once
#include <stdint.h>
#include <cstring>

namespace pocketpal {
enum class Mood : uint8_t { Content, Happy, Sleepy, Hungry };
enum class Action : uint8_t { Feed, Pet, Play, Rest };
struct Pet {
    uint8_t happiness=65, energy=80, fullness=75, bond=0;
    uint32_t xp=0, coins=0, ageMinutes=0;
    uint16_t traits[4]={}; // affection, activity, curiosity, coziness
    char name[17]="Mochi";
    int16_t utcOffset=0; bool zoneSet=false;
    static bool validName(const char* n){unsigned i=0;for(;i<17&&n[i];++i){char c=n[i];if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c==' '||c=='-'))return false;}return i>0&&i<17;}
    void trait(unsigned i){if(i<4&&traits[i]<65535)++traits[i];}
    void earn(uint32_t amount,unsigned i){xp=add(xp,amount);trait(i);}
    static uint8_t clamp(int n) { return n<0?0:n>100?100:n; }
    static uint32_t add(uint32_t n, uint32_t delta) { return n>UINT32_MAX-delta?UINT32_MAX:n+delta; }
    bool valid() const { return happiness<=100 && energy<=100 && fullness<=100 && bond<=100 && validName(name) && utcOffset>=-720 && utcOffset<=840; }
    void act(Action action) {
        const uint8_t h=happiness,e=energy,f=fullness,b=bond;
        switch(action) {
            case Action::Feed: fullness=clamp(fullness+20); happiness=clamp(happiness+3); break;
            case Action::Pet: happiness=clamp(happiness+12); bond=clamp(bond+1); break;
            case Action::Play: happiness=clamp(happiness+15); energy=clamp(energy-10); fullness=clamp(fullness-5); break;
            case Action::Rest: energy=clamp(energy+25); break;
        }
        if(h!=happiness||e!=energy||f!=fullness||b!=bond){
            switch(action){case Action::Feed:earn(1,2);break;case Action::Pet:earn(2,0);break;case Action::Play:earn(3,1);break;case Action::Rest:earn(1,3);break;}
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
