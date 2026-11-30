#include "ChecklistUI.h"
#include <cassert>
using namespace pocketpal;
int main(){
 Productivity w;Pet p;assert(checklistCount(w,false)==0&&checklistCount(w,true)==0);assert(checklistSlot(w,false,0)==WORK_SLOTS);
 assert(w.roll(20000));assert(w.addTask("First")&&w.addTask("Second")&&w.addTask("Third"));
 assert(w.removeTask(1));assert(checklistCount(w,false)==2&&checklistSlot(w,false,1)==2&&checklistSlot(w,false,2)==WORK_SLOTS);
 assert(checklistState(w,false,0)==CheckState::Open);assert(w.finishTask(0,20000,p));assert(checklistState(w,false,0)==CheckState::Done);assert(checklistState(w,false,2)==CheckState::Open);
 assert(w.addHabit("Read",2,127,3));assert(checklistState(w,true,0)==CheckState::Open);assert(w.progressHabit(0,2,20000,p));assert(checklistState(w,true,0)==CheckState::Open);assert(w.progressHabit(0,3,20000,p));assert(checklistState(w,true,0)==CheckState::Done);
 unsigned mask=127u^(1u<<weekday(20000));assert(w.addHabit("Off",0,mask,1));assert(checklistState(w,true,1)==CheckState::OffDay);
 assert(uiEase(0,160,32)==0&&uiEase(160,160,32)==32&&uiEase(200,160,32)==32);
 unsigned prev=0;for(unsigned i=0;i<=160;i++){unsigned v=uiEase(i,160,32);assert(v>=prev&&v<=32);prev=v;}
 assert(uiTween(0,3,320,320)==3&&uiTween(3,0,320,320)==0);
 assert(meterPixels(49,0,0)==0&&meterPixels(49,3,2)==49);unsigned from=meterPixels(49,1,3),to=meterPixels(49,2,3);assert(uiTween(from,to,100,320)>from&&uiTween(from,to,100,320)<to);
}
