#pragma once
#include "GestureInput.h"
namespace pocketpal {
enum class Page:uint8_t {Home,Root,Care,Focus,Habits,Tasks,Quests,World,Bag,Shop,Settings,Stats,Network,Studio,Help,Confirm,RabbitGroup,TodayGroup,WorldGroup,DeviceGroup,Garden,Craft,Fishing,Aquarium,Games,Workshop,LakeGroup,Haptics,Reminder,Motion,Sound};
class Navigation {
    struct Location {Page page;uint8_t index;};
    Location stack[6]{};uint8_t depth=0;
    void set(Page p,uint8_t i,uint32_t now){page=p;index=i;changedAt=lastInput=now;}
public:
    Page page=Page::Home;uint8_t index=0;uint32_t changedAt=0,lastInput=0;
    void enter(Page p,uint32_t now){depth=0;set(p,0,now);}
    void push(Page p,uint32_t now,uint8_t i=0){if(depth<6)stack[depth++]={page,index};set(p,i,now);}
    void next(unsigned count,uint32_t now){if(count)index=uint8_t((index+1)%count);changedAt=lastInput=now;}
    void confirm(uint32_t now){push(Page::Confirm,now);}
    void back(uint32_t now){if(depth){const Location l=stack[--depth];set(l.page,l.index,now);}else enter(Page::Home,now);}
    void tick(uint32_t now){if(page!=Page::Home&&now-lastInput>=45000)enter(Page::Home,now);}
};
inline unsigned windowStart(unsigned selected,unsigned count,unsigned visible=3){if(count<=visible)return 0;unsigned first=selected>0?selected-1:0;return first>count-visible?count-visible:first;}
}