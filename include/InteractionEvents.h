#pragma once
#include "Haptics.h"
#include "Pet.h"
#include <cstring>
namespace pocketpal {
inline Effect careEffect(Action a){switch(a){case Action::Feed:return Effect::Munch;case Action::Pet:return Effect::Heartbeat;case Action::Play:return Effect::Celebrate;case Action::Rest:return Effect::Soft;}return Effect::Click;}
inline Effect actionEffect(const char* op,bool changed,bool ok,bool complete=false,bool special=false){
    if(!ok)return Effect::Error;
    if(!changed)return Effect::Soft;
    if(!std::strcmp(op,"habitProgress"))return complete?(special?Effect::Celebrate:Effect::Knock):Effect::Tick;
    if(!std::strcmp(op,"taskFinish")||!std::strcmp(op,"harvest")||!std::strcmp(op,"buy"))return Effect::Knock;
    if(!std::strcmp(op,"questClaim")||!std::strcmp(op,"weeklyClaim"))return Effect::Celebrate;
    if(!std::strcmp(op,"tripStart"))return Effect::Depart;
    if(!std::strcmp(op,"tripCollect")||!std::strcmp(op,"reel"))return special?Effect::Celebrate:Effect::Knock;
    if(!std::strcmp(op,"water"))return Effect::Water;
    if(!std::strcmp(op,"craft"))return Effect::Craft;
    if(!std::strcmp(op,"carrotFeed"))return Effect::Munch;
    if(!std::strcmp(op,"gameGuess"))return special?Effect::Error:complete?Effect::Celebrate:Effect::Click;
    if(!std::strcmp(op,"gameReset")||!std::strcmp(op,"taskRemove")||!std::strcmp(op,"habitRemove")||!std::strcmp(op,"focusCancel")||!std::strcmp(op,"plant"))return Effect::Soft;
    if(!std::strcmp(op,"focusPause"))return Effect::Heartbeat;
    if(!std::strcmp(op,"equip")||!std::strcmp(op,"craftToggle"))return complete?Effect::Knock:Effect::Soft;
    return Effect::Click;
}
}
