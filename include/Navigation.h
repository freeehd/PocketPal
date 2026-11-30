#pragma once
#include "GestureInput.h"
namespace pocketpal {
enum class Page:uint8_t {Home,Root,Care,Focus,Habits,Tasks,Quests,World,Bag,Shop,Settings,Stats,Network,Studio,Help,Confirm};
class Navigation {
public:
    Page page=Page::Home,backPage=Page::Home;uint8_t index=0,backIndex=0;uint32_t changedAt=0,lastInput=0;
    void enter(Page p,uint32_t now){page=p;index=0;changedAt=lastInput=now;}
    void next(unsigned count,uint32_t now){if(count)index=uint8_t((index+1)%count);changedAt=lastInput=now;}
    void confirm(uint32_t now){backPage=page;backIndex=index;enter(Page::Confirm,now);}
    void back(uint32_t now){if(page==Page::Confirm){page=backPage;index=backIndex;changedAt=lastInput=now;}else enter(page==Page::Root?Page::Home:Page::Root,now);}
    void tick(uint32_t now){if(page!=Page::Home&&now-lastInput>=45000)enter(Page::Home,now);}
};
}
