#include "InteractionEvents.h"
#include <cassert>
using namespace pocketpal;
struct Driver{unsigned us=0,writes=0;void write(unsigned u){assert(u>=1100&&u<=1900);us=u;++writes;}void off(){us=0;}};
int main(){
 HapticEngine e;Driver d;HapticSettings s;assert(s.valid());e.configure(s,d);assert(d.us==0);
 assert(e.request(Effect::Tick,0,d)&&d.us>1500);assert(!e.request(Effect::Tick,1,d));e.tick(20,d);assert(d.us==1500);e.tick(100,d);assert(!e.busy());e.idle(400,d);assert(d.us==0);
 assert(e.request(Effect::Click,401,d));e.request(Effect::FocusDone,402,d);e.tick(421,d);e.tick(521,d);e.idle(611,d);assert(e.busy());
 s.enabled=false;e.configure(s,d);assert(!e.request(Effect::Knock,700,d)&&d.us==0);s.enabled=true;e.configure(s,d);
 assert(e.request(Effect::Knock,UINT32_MAX-15,d));e.tick(24,d);assert(d.us==1500);e.tick(144,d);assert(!e.busy());
 assert(!feedbackAllowed(s,FeedbackSource::Ambient,true,false,Effect::Bite));assert(!feedbackAllowed(s,FeedbackSource::Ambient,false,true,Effect::Bite));assert(feedbackAllowed(s,FeedbackSource::Button,true,true,Effect::Tick));
 assert(actionEffect("taskFinish",false,true)==Effect::Soft);assert(actionEffect("habitProgress",true,true,true,true)==Effect::Celebrate);assert(actionEffect("gameGuess",true,true,false,true)==Effect::Error);assert(actionEffect("craft",true,false)==Effect::Error);
}
