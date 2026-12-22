#include "Life.h"
#include <cassert>
#include <cstring>
using namespace pocketpal;
int main(){
    Pet p;Life l;l.begin(0,42);assert(l.activity()==Activity::Idle);
    l.react(Action::Pet,100);assert(l.activity()==Activity::Cuddle&&l.animation()==Clip::Happy);l.tick(p,2000,false);assert(l.activity()==Activity::Cuddle);
    l.react(Action::Play,3000);assert(l.activity()==Activity::Play&&l.animation()==Clip::Binky);
    l.react(Action::Rest,4000);assert(l.animation()==Clip::SleepDown);l.tick(p,5300,false);assert(l.animation()==Clip::Sleep);
    l.react(Action::Feed,5500);assert(l.animation()==Clip::Eat);
    for(unsigned c=0;c<unsigned(Clip::Count);c++){
        const auto& clip=clipData(Clip(c));unsigned sum=0;for(unsigned i=0;i<clip.count;i++){const auto& k=clip.steps[i];sum+=k.ms;assert(k.frame<SPRITE_COUNT&&k.ms>0&&k.lift>=-7&&k.lift<=0&&k.travel<=100);}
        assert(sum==clip.total);bool varies=false;for(unsigned i=1;i<clip.count;i++)if(clip.steps[i].frame!=clip.steps[0].frame)varies=true;assert(varies);
        for(unsigned t=0;t<clip.total;t++){auto k=sampleClip(Clip(c),t);assert(k.frame<SPRITE_COUNT&&k.step<clip.count);}
    }
    assert(clipData(Clip::Sleep).steps[0].frame!=clipData(Clip::Loaf).steps[0].frame);
    auto& hop=clipData(Clip::Hop);assert(sampleClip(Clip::Hop,0).travel==0);assert(sampleClip(Clip::Hop,hop.total).travel==100);assert(sampleClip(Clip::Hop,400).lift<0);
    assert(sampleClip(Clip::Hop,0).lift==0&&sampleClip(Clip::Hop,hop.total).lift==0);
    int oldLift=0;for(unsigned t=0;t<hop.total;t++){int lift=sampleClip(Clip::Hop,t).lift;assert(lift-oldLift<=1&&oldLift-lift<=1);oldLift=lift;}
    assert(unsigned(Clip::Count)==50);
    unsigned prev=0;for(unsigned t=0;t<hop.total;t++){unsigned next=sampleClip(Clip::Hop,t).travel;assert(next>=prev);prev=next;}
    for(unsigned i=0;i<SPRITE_COUNT;i++){assert(std::strlen(SPRITES[i])==SPRITE_BYTES);for(unsigned j=0;j<SPRITE_SIDE*SPRITE_SIDE;j++)assert(spritePixel(SPRITES[i],j)<=4);}
    bool seen[14]={};int before=l.position(5500);for(uint32_t t=5600;t<1500000;t+=40){l.tick(p,t,false);seen[uint8_t(l.activity())]=true;int x=l.position(t);assert(x>=24&&x<=72);assert(x-before<=16&&before-x<=16);before=x;}
    unsigned count=0;for(bool v:seen)if(v)count++;assert(count>=8);
    l.preview(Clip::Groom,1500000);assert(l.activity()==Activity::Preview&&l.animation()==Clip::Groom);l.react(Action::Pet,1500100);assert(l.activity()==Activity::Cuddle);
    l.preview(Clip::Hop,2000000);assert(l.moveFrom()!=l.moveTo());l.react(Action::Feed,2000400);assert(l.activity()==Activity::Preview);l.tick(p,2000700,false);assert(l.activity()==Activity::Eat);
    p.ageMinutes=3*1440;p.xp=30;assert(!std::strcmp(growthStage(p),"Young"));
    l.begin(UINT32_MAX-1000,9);l.react(Action::Rest,UINT32_MAX-500);l.tick(p,1000,false);assert(l.activity()==Activity::Sleep);

    // Breath: bounded, continuous, and periodic so the idle sprite never sits still.
    {
        int prev = breathOffset(0);
        bool bounded = true, smooth = true, varies = false;
        for (uint32_t t = 0; t < 8400; t += 20) {
            const int v = breathOffset(t);
            if (v < 0 || v > 2) bounded = false;
            const int d = v - prev;
            if (d > 1 || d < -1) smooth = false;
            if (v != breathOffset(0)) varies = true;
            prev = v;
        }
        assert(bounded && smooth && varies);
        for (uint32_t t = 0; t < 4200; t += 137) assert(breathOffset(t) == breathOffset(t + 4200));
    }
}
