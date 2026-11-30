#include "Life.h"
#include <cassert>
using namespace pocketpal;
int main(){Pet p;Life l;l.begin(0,1);l.setFocus(true,1);l.tick(p,1,true);assert(l.activity()==Activity::Read&&l.animation()==Clip::Read);l.react(Action::Play,2);l.greet(3);l.preview(Clip::Dance,4);for(uint32_t now=5;now<7200000;now+=100){l.tick(p,now,true);assert(l.activity()==Activity::Read&&(l.animation()==Clip::Read||l.animation()==Clip::PageTurn));}l.setFocus(false,7200000);l.greet(7200001);assert(l.activity()==Activity::Cuddle);}
