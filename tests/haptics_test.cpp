#include "InteractionEvents.h"
#include <cassert>
using namespace pocketpal;
struct Driver{unsigned us=0,writes=0;void write(unsigned u){assert(u>=1100&&u<=1900);us=u;++writes;}void off(){us=0;}};
int main(){
 HapticEngine e;Driver d;HapticSettings s;assert(s.valid());e.configure(s,d);assert(d.us==0);
 assert(e.request(Effect::Tick,0,d)&&d.us>1500);assert(!e.request(Effect::Tick,1,d));e.tick(20,d);assert(d.us==1500);e.tick(60,d);assert(!e.busy());e.idle(400,d);assert(d.us==0);
 assert(e.request(Effect::Click,401,d));e.request(Effect::FocusDone,402,d);e.tick(441,d);e.tick(501,d);e.idle(531,d);assert(e.busy());
 s.enabled=false;e.configure(s,d);assert(!e.request(Effect::Knock,700,d)&&d.us==0);s.enabled=true;e.configure(s,d);
 HapticEngine wrap;wrap.configure(s,d);assert(wrap.request(Effect::Knock,UINT32_MAX-15,d));wrap.tick(24,d);assert(d.us<1500);wrap.tick(44,d);assert(d.us==1500);wrap.tick(124,d);assert(!wrap.busy());
 assert(!feedbackAllowed(s,FeedbackSource::Ambient,true,false,Effect::Bite));assert(!feedbackAllowed(s,FeedbackSource::Ambient,false,true,Effect::Bite));assert(feedbackAllowed(s,FeedbackSource::Button,true,true,Effect::Tick));
 HapticEngine budget;budget.configure(s,d);unsigned accepted=0;for(unsigned now=0;now<4900;now+=5){if(now%200==0&&budget.request(Effect::Knock,now,d))++accepted;budget.tick(now,d);budget.idle(now,d);}assert(accepted<=10);
 HapticEngine late;late.configure(s,d);assert(late.request(Effect::Tick,0,d));late.tick(100,d);assert(!late.busy()&&d.us==1500);
 assert(actionEffect("taskFinish",false,true)==Effect::Soft);assert(actionEffect("habitProgress",true,true,true,true)==Effect::Celebrate);assert(actionEffect("gameGuess",true,true,false,true)==Effect::Error);assert(actionEffect("craft",true,false)==Effect::Error);
}
