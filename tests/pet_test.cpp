#include "Pet.h"
#include <cassert>
#include <iostream>
using namespace pocketpal;
int main(){Pet p;assert(p.valid());assert(p.mood()==Mood::Content);p.act(Action::Pet);p.act(Action::Pet);assert(p.mood()==Mood::Happy);assert(p.bond==2);for(int i=0;i<100;i++){p.act(Action::Feed);p.act(Action::Play);}assert(p.valid());assert(p.energy==0);assert(p.mood()==Mood::Sleepy);for(int i=0;i<100;i++)p.act(Action::Rest);assert(p.energy==100);for(int i=0;i<10080;i++)p.minute();assert(p.valid());assert(p.energy>0&&p.fullness>0);assert(p.ageMinutes==10080);p.ageMinutes=UINT32_MAX;p.minute();assert(p.ageMinutes==UINT32_MAX);p.happiness=101;assert(!p.valid());std::cout<<"Pet simulation tests passed\n";}
