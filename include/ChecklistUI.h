#pragma once
#include "Productivity.h"
namespace pocketpal {
enum class CheckState:uint8_t {Open,Done,OffDay};
inline unsigned checklistSlot(const Productivity& w,bool habits,unsigned ordinal){
    for(unsigned i=0;i<WORK_SLOTS;i++)if(habits?w.habits[i].title[0]:w.tasks[i].title[0]){if(!ordinal)return i;--ordinal;}
    return WORK_SLOTS;
}
inline unsigned checklistCount(const Productivity& w,bool habits){
    unsigned n=0;for(unsigned i=0;i<WORK_SLOTS;i++)if(habits?w.habits[i].title[0]:w.tasks[i].title[0])++n;return n;
}
inline CheckState checklistState(const Productivity& w,bool habits,unsigned slot){
    if(slot>=WORK_SLOTS)return CheckState::OffDay;
    if(!habits)return w.tasks[slot].title[0]?(w.tasks[slot].done?CheckState::Done:CheckState::Open):CheckState::OffDay;
    const Habit& h=w.habits[slot];if(!w.day||!scheduled(h,w.day))return CheckState::OffDay;
    return h.progress>=h.target?CheckState::Done:CheckState::Open;
}
inline unsigned meterPixels(unsigned width,uint32_t value,uint32_t total){return total?unsigned(uint64_t(width)*(value>total?total:value)/total):0;}
// Fixed-point quadratic ease-out, exact endpoints, no allocation or floating point.
inline unsigned uiEase(uint32_t elapsed,unsigned duration,unsigned distance){
    if(!duration||elapsed>=duration)return distance;
    uint64_t left=duration-elapsed;
    return unsigned(uint64_t(distance)*(uint64_t(duration)*duration-left*left)/(uint64_t(duration)*duration));
}
inline unsigned uiTween(unsigned from,unsigned to,uint32_t elapsed,unsigned duration){
    return from<=to?from+uiEase(elapsed,duration,to-from):from-uiEase(elapsed,duration,from-to);
}
}
