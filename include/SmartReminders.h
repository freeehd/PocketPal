#pragma once
#include "Productivity.h"
namespace pocketpal {
struct ReminderSlot {uint32_t deadline=0,notified=0;};
struct SmartReminders {
    ReminderSlot tasks[WORK_SLOTS],habits[WORK_SLOTS];
    bool valid()const{for(const auto& r:tasks)if(r.notified&&(!r.deadline||r.notified!=r.deadline))return false;for(const auto& r:habits)if(r.notified)return false;return true;}
    void clearTask(unsigned i){if(i<WORK_SLOTS)tasks[i]=ReminderSlot{};}
    void clearHabit(unsigned i){if(i<WORK_SLOTS)habits[i]=ReminderSlot{};}
    bool setTask(const Productivity& w,unsigned i,uint32_t deadline){if(i>=WORK_SLOTS||!w.tasks[i].title[0]||w.tasks[i].done)return false;tasks[i].deadline=deadline;tasks[i].notified=0;return true;}
    bool pending(const Productivity& w,bool habit,unsigned i,uint32_t day)const{return i<WORK_SLOTS&&(habit?(w.today(day)&&scheduled(w.habits[i],day)&&w.habits[i].progress<w.habits[i].target):(w.tasks[i].title[0]&&!w.tasks[i].done));}
    int next(Productivity& w,uint32_t day,unsigned minute,uint32_t now){
        if(!now||!w.today(day)||minute>=1440)return -1;
        for(unsigned i=0;i<WORK_SLOTS;i++){auto& r=tasks[i];if(pending(w,false,i,day)&&r.deadline&&now>=r.deadline&&r.notified!=r.deadline){r.notified=r.deadline;return int(i);}}
        for(unsigned i=0;i<WORK_SLOTS;i++){auto& r=habits[i];auto& h=w.habits[i];if(!pending(w,true,i,day))continue;
            if(r.deadline){if(now<r.deadline)continue;r.deadline=0;h.remindedDay=day;return int(i+WORK_SLOTS);}
            if(h.reminder<=minute&&h.remindedDay!=day){h.remindedDay=day;return int(i+WORK_SLOTS);}}
        return -1;
    }
    bool snooze(const Productivity& w,int id,uint32_t day,uint32_t now){if(id<0||id>=int(2*WORK_SLOTS)||!now||now>UINT32_MAX-600)return false;bool habit=id>=int(WORK_SLOTS);unsigned i=unsigned(id)%WORK_SLOTS;if(!pending(w,habit,i,day))return false;auto& r=habit?habits[i]:tasks[i];r.deadline=now+600;r.notified=0;return true;}
    unsigned openTasks(const Productivity& w)const{unsigned n=0;for(unsigned i=0;i<WORK_SLOTS;i++)if(w.tasks[i].title[0]&&!w.tasks[i].done)++n;return n;}
};
}
