// PocketPal original pixel-art rig and timing sheets. No dependencies.
// node tools/generate-animation.mjs -- writes include/SpriteArt.h
const W=40,H=40;
const clipSpecs=[
["Idle","Breathing",[[1300,{}],[220,{breath:1}],[280,{breath:2}],[260,{breath:1}],[950,{}]]],
["Blink","Blink",[[110,{}],[65,{eye:"half"}],[90,{eye:"closed"}],[65,{eye:"half"}],[100,{}]]],
["Ear","Ear twitch",[[120,{}],[90,{earL:2}],[75,{earL:4,earR:1}],[90,{earL:1,earR:3}],[100,{earR:1}],[180,{}]]],
["Sniff","Sniffing",[[180,{}],[110,{head:1,nose:1}],[90,{head:1,nose:2,earL:1}],[110,{head:1,nose:1}],[90,{head:1,nose:2,earR:1}],[170,{}]]],
["Curious","Curious",[[180,{}],[110,{tilt:1,earL:2}],[200,{tilt:2,earL:3,eye:"wide"}],[440,{tilt:2,earL:3,eye:"wide"}],[150,{tilt:1,earR:1}],[210,{}]]],
["Happy","Happy",[[90,{}],[90,{squash:1,eye:"happy",paw:1}],[90,{stretch:1,eye:"happy",paw:2,earL:2},-2],[120,{eye:"happy",paw:2,earR:2},-3],[100,{squash:1,eye:"happy",paw:1}],[120,{eye:"happy",earL:2}],[360,{eye:"happy",paw:1}],[180,{}]]],
["Hop","Hop",[[130,{side:1},0,0],[85,{side:1,squash:2,earL:2},0,0],[65,{side:1,stretch:2,earR:2,feet:1},-2,8],[55,{side:1,stretch:1,earL:3,feet:2},-5,27],[65,{side:1,earL:3,earR:2,feet:2},-7,49],[65,{side:1,stretch:1,earL:2,feet:2},-5,72],[65,{side:1,stretch:2,earR:3,feet:1},-2,93],[90,{side:1,squash:2,earL:3},0,100],[120,{side:1,squash:1,earR:2},0,100],[120,{side:1},0,100]]],
["SleepDown","Settling down",[[140,{eye:"half"}],[130,{squash:1,eye:"closed",earL:2}],[130,{squash:2,eye:"closed",earL:3,earR:3}],[150,{lay:1,eye:"closed"}],[220,{lay:2,eye:"closed"}]]],
["Sleep","Sleeping",[[650,{lay:2,eye:"closed"}],[500,{lay:2,eye:"closed",breath:1}],[550,{lay:2,eye:"closed",breath:2}],[500,{lay:2,eye:"closed",breath:1}]]],
["Wake","Waking",[[160,{lay:2,eye:"closed"}],[130,{lay:1,eye:"half"}],[120,{squash:2,eye:"half",earL:3}],[140,{stretch:1,eye:"closed",paw:2}],[120,{eye:"wide",earR:2}],[200,{}]]],
["Eat","Eating",[[130,{prop:"carrot",paw:1}],[125,{prop:"carrot",paw:2,head:1,nose:1}],[110,{prop:"carrot",paw:2,eye:"half",nose:2}],[145,{prop:"carrot",paw:1,nose:1}],[120,{prop:"carrot",paw:2,head:1,nose:2}],[125,{prop:"carrot",paw:1,eye:"happy"}],[250,{prop:"carrot",paw:1}]]],
["Groom","Grooming",[[180,{}],[130,{groom:1,eye:"half"}],[110,{groom:2,eye:"closed",tilt:1}],[115,{groom:1,eye:"closed"}],[110,{groom:2,eye:"closed",earL:2}],[125,{groom:3,eye:"closed"}],[160,{groom:4,eye:"happy"}],[220,{}]]],
["Read","Reading",[[450,{prop:"book"}],[250,{prop:"book",head:1,eye:"half"}],[160,{prop:"book",page:1,paw:1}],[150,{prop:"book",page:2,paw:2}],[180,{prop:"book",page:3}],[500,{prop:"book",head:1}]]],
["Garden","Gardening",[[220,{prop:"plant"}],[160,{prop:"plant",paw:1,tilt:1}],[130,{prop:"plant",paw:2,water:1}],[130,{prop:"plant",paw:2,water:2}],[140,{prop:"plant",paw:1,water:3}],[300,{prop:"plant",eye:"happy"}]]],
["Stretch","Stretching",[[150,{eye:"half"}],[120,{squash:1,eye:"closed"}],[150,{stretch:2,paw:2,eye:"closed",earL:2}],[260,{stretch:2,paw:2,eye:"closed",earR:2}],[150,{stretch:1,eye:"half"}],[140,{squash:1}],[230,{}]]],
["Yawn","Yawning",[[180,{eye:"half"}],[140,{eye:"closed",mouth:1}],[230,{eye:"closed",mouth:2,stretch:1}],[140,{eye:"closed",mouth:1}],[130,{eye:"half",earL:2}],[210,{}]]],
["Wave","Waving",[[120,{}],[100,{wave:1,eye:"happy"}],[100,{wave:2,eye:"happy"}],[100,{wave:3,eye:"happy"}],[100,{wave:2,eye:"happy"}],[100,{wave:3,eye:"happy"}],[150,{wave:1,eye:"happy"}],[250,{}]]],
["Binky","Playful binky",[[140,{}],[100,{squash:2,eye:"happy",earL:2}],[65,{stretch:2,paw:2,eye:"happy",feet:1},-2],[65,{tilt:2,eye:"happy",paw:2,earL:3,feet:2},-5],[75,{tilt:-2,eye:"happy",paw:2,earR:3,feet:2},-7],[70,{stretch:1,eye:"happy",earR:2,feet:1},-4],[90,{squash:2,eye:"happy",earL:3},0],[140,{squash:1,eye:"happy",earR:2}],[260,{}]]],
["Loaf","Loafing",[[900,{lay:1,eye:"half"}],[400,{lay:1,eye:"half",breath:1}],[400,{lay:1,eye:"closed",breath:2}],[450,{lay:1,eye:"half",breath:1}]]],
["Look","Looking around",[[240,{side:1}],[180,{side:1,earR:2,nose:1}],[180,{}],[240,{side:-1}],[180,{side:-1,earL:2,nose:1}],[180,{}]]],
["Surprise","Surprised",[[170,{}],[80,{stretch:2,eye:"wide",earR:3,paw:1},-1],[130,{eye:"wide",mouth:1,paw:2},-2],[250,{eye:"wide",paw:1}],[120,{squash:1,eye:"half"}],[250,{}]]],
["Shy","Shy",[[180,{}],[120,{tilt:1,eye:"half",paw:1}],[150,{groom:3,eye:"closed",tilt:2}],[350,{groom:3,eye:"closed",tilt:2,earR:3}],[140,{groom:1,eye:"half"}],[250,{}]]],
["Sneeze","Tiny sneeze",[[160,{}],[150,{head:1,eye:"half",nose:1}],[190,{stretch:1,eye:"closed",mouth:1,earL:2}],[65,{squash:2,eye:"closed",sneeze:1}],[95,{sneeze:2,earR:3,eye:"wide"}],[160,{sneeze:3,eye:"half"}],[220,{}]]],
["Shake","Ear shake",[[120,{}],[75,{tilt:-2,earL:4,earR:1}],[75,{tilt:2,earR:4,earL:1}],[75,{tilt:-1,earL:3,earR:2}],[85,{tilt:1,earL:1,earR:3}],[100,{earL:2}],[200,{}]]],
["Dig","Digging",[[160,{side:1}],[100,{side:1,head:2,dig:1}],[90,{side:1,head:2,dig:2}],[90,{side:1,head:2,dig:3}],[90,{side:1,head:2,dig:2}],[90,{side:1,head:2,dig:3}],[160,{side:1,dig:4}],[220,{side:1}]]],
["Dance","Dancing",[[140,{eye:"happy"}],[100,{tilt:-2,paw:2,eye:"happy",dance:1},-1],[120,{tilt:-1,paw:2,eye:"happy",dance:2}],[100,{tilt:2,paw:2,eye:"happy",dance:3},-1],[120,{tilt:1,paw:2,eye:"happy",dance:4}],[100,{stretch:1,eye:"happy",paw:2},-2],[140,{squash:1,eye:"happy"}],[220,{eye:"happy"}]]],
["Listen","Listening",[[180,{}],[130,{listen:1,tilt:1}],[150,{listen:2,tilt:1,eye:"wide"}],[450,{listen:2,tilt:1}],[120,{listen:1,earR:2}],[200,{}]]],
["Tail","Tail wiggle",[[160,{}],[120,{side:-1,tail:1}],[110,{side:-1,tail:2}],[110,{side:-1,tail:3}],[110,{side:-1,tail:2}],[170,{side:-1}],[230,{}]]],
["Peek","Peekaboo",[[180,{squash:2,eye:"closed",paw:2}],[150,{squash:2,eye:"half",paw:2}],[100,{stretch:1,eye:"wide",paw:1}],[160,{eye:"happy",paw:1}],[250,{}],[140,{squash:1,eye:"half"}]]],
["Flop","Cozy flop",[[180,{eye:"half"}],[130,{tilt:2,squash:1,earL:2}],[120,{lay:1,eye:"half"}],[130,{lay:2,eye:"closed",flop:1}],[200,{lay:2,eye:"closed",flop:2}],[500,{lay:2,eye:"closed"}]]]
];
function raster(k={}){
 const a=Array.from({length:H},()=>Array(W).fill(0));
 const put=(x,y,c)=>{x=Math.round(x);y=Math.round(y);if(x>=0&&x<W&&y>=0&&y<H)a[y][x]=c};
 function ellipse(cx,cy,rx,ry,c){for(let y=Math.floor(cy-ry);y<=cy+ry;y++)for(let x=Math.floor(cx-rx);x<=cx+rx;x++)if(((x-cx)/rx)**2+((y-cy)/ry)**2<=1)put(x,y,c)}
 function oval(cx,cy,rx,ry,fill=2){ellipse(cx,cy,rx,ry,1);ellipse(cx,cy,rx-1,ry-1,fill)}
 function poly(ps,c){for(let y=0;y<H;y++)for(let x=0;x<W;x++){let inside=false;for(let i=0,j=ps.length-1;i<ps.length;j=i++){const [xi,yi]=ps[i],[xj,yj]=ps[j];if((yi>y)!=(yj>y)&&x<(xj-xi)*(y-yi)/(yj-yi)+xi)inside=!inside}if(inside)put(x,y,c)}}
 function rect(x,y,w,h,c){for(let j=0;j<h;j++)for(let i=0;i<w;i++)put(x+i,y+j,c)}
 function line(x,y,x2,y2,c){x=Math.round(x);y=Math.round(y);x2=Math.round(x2);y2=Math.round(y2);let dx=Math.abs(x2-x),dy=-Math.abs(y2-y),sx=x<x2?1:-1,sy=y<y2?1:-1,e=dx+dy;while(true){put(x,y,c);if(x===x2&&y===y2)break;let t=2*e;if(t>=dy){e+=dy;x+=sx}if(t<=dx){e+=dx;y+=sy}}}
 const q=k.squash||0,st=k.stretch||0,br=k.breath||0,tilt=k.tilt||0,side=k.side||0;
 if(k.lay){
  const low=k.lay===2,bodyY=low?31:29,bodyR=low?7:9;
  oval(31,bodyY+1,5,5);oval(23,bodyY,13,bodyR+(br===2?1:0));oval(12,low?29:26,10,low?8:10);
  // Both ears fold over the face with different curves.
  poly([[3,28],[1,24],[3,20],[7,17],[12,17],[17,20],[20,25],[19,28],[16,29],[13,26],[11,22],[7,27]],1);
  poly([[3,26],[2,24],[4,21],[8,18],[12,18],[16,21],[19,25],[18,27],[16,28],[14,25],[11,20],[6,26]],2);
  poly([[16,20],[19,17],[23,18],[27,21],[28,26],[25,28],[22,26],[20,22]],1);
  poly([[18,20],[20,18],[23,19],[26,22],[27,25],[25,27],[23,25],[20,21]],2);
  rect(7,low?30:28,3,1,1);rect(14,low?30:28,3,1,1);put(11,low?32:30,3);
  oval(8,36,4,2);oval(17,36,4,2);line(25,36,29,36,4);if(k.flop){oval(28,34-k.flop,5,3);put(33,29,4);}
 } else {
  const sx=side?2:0, hy=20+q-st+(k.head||0), hr=10-Math.floor(q/2)+Math.floor(st/2), hx=20+sx+tilt;
  const bodyX=side?17:20,bodyY=30+Math.floor(q/2)-Math.floor(st/2),bodyR=8-Math.floor(q/2)+Math.floor(st/2);
  oval(side?6:32,31-(k.tail||0),5+(k.tail===2?1:0),5);oval(bodyX,bodyY,12+q-st,bodyR+(br===2?1:0));
  // Ear polygons independently deform around their roots. Width and root stay anchored.
  function ear(root,dir,bend,other){
   const top=2+q-st+Math.floor(br/2)-(other?0:(k.listen||0)),rootY=hy-5;
   const raw=[[0,rootY],[1,top+9],[3,top+4],[6,top+1],[10,top],[13,top+2],[15,top+5+bend],[14,top+8+bend],[11,top+10+bend],[8,top+9+bend],[6,top+7],[5,rootY+1]];
   const map=p=>[root+dir*p[0],p[1]+(other?1:0)];
   poly(raw.map(map),1);
   const inner=[[1,rootY-1],[2,top+9],[4,top+4],[7,top+2],[10,top+1],[12,top+3],[14,top+5+bend],[13,top+8+bend],[11,top+9+bend],[8,top+7+bend],[6,top+5],[4,rootY]];
   poly(inner.map(map),2);
   poly([[2,rootY-1],[3,top+8],[5,top+5],[7,top+5],[8,top+7],[6,top+9],[5,rootY]].map(map),3);
  }
  ear(hx-2,-1,k.earL||0,false);ear(hx+2,1,k.earR||0,!!side);
  oval(hx,hy,side?12:14,hr);
  // Restrained eyes, tiny nose, two pixel cheek marks. No permanent mouth.
  const eyeY=hy+1,ex1=hx-5,ex2=hx+5;
  function eye(x){if(k.eye==="happy"){line(x-1,eyeY+1,x,eyeY-1,1);line(x,eyeY-1,x+2,eyeY+1,1)}
    else if(k.eye==="closed")rect(x-1,eyeY,3,1,1);
    else if(k.eye==="half")rect(x,eyeY,2,2,1);
    else rect(x,eyeY-1,2,k.eye==="wide"?4:3,1)}
  eye(ex1);if(!side)eye(ex2);else eye(hx+7);
  rect(hx+(side?8:-1),hy+4+(k.nose===2?1:0),2,1,3);
  line(hx-9,hy+5,hx-8,hy+4,3);line(hx-7,hy+6,hx-6,hy+5,3);
  if(!side){line(hx+7,hy+6,hx+8,hy+5,3);line(hx+9,hy+5,hx+10,hy+4,3)}
  if(k.mouth)oval(hx,hy+6,2,k.mouth,1);
  // Feet are pinned to baseline except on airborne poses; paws overlap head during grooming.
  if(k.dance){oval(bodyX-7-(k.dance%2),35-(k.dance<=2?2:0),5,3);oval(bodyX+7+(k.dance%2),35-(k.dance>=3?2:0),5,3)}
  else if(k.feet===2){oval(bodyX-8,35,5,2);oval(bodyX+8,34,5,2)}
  else{oval(bodyX-6-q,35,5,3);oval(bodyX+6+q,35,5,3)}
  const pawY=29-(k.paw||0)*2+q;
  if(k.dig){oval(hx+5,31-(k.dig%2)*3,4,3);oval(hx+10,34-(k.dig%2===0?3:0),4,3);put(35,36-k.dig,4);put(37,33+k.dig%3,1)}
  else if(k.groom){oval(hx-5,k.groom===2?hy+2:hy+6,4,3);oval(hx+5,k.groom>=3?hy+3:pawY,4,3)}
  else if(k.wave){oval(hx-6,pawY,4,3);oval(hx+10+(k.wave===3?1:0),hy+3-(k.wave%2)*3,4,3)}
  else {oval(bodyX-5,pawY,4,3);oval(bodyX+5,pawY,4,3)}
  if(k.prop==="carrot"){poly([[16,25],[24,27],[20,35],[17,35],[15,31]],1);poly([[17,27],[22,28],[19,33],[17,32]],3);line(19,26,17,23,1);line(20,26,22,23,1);put(20,30,4)}
  if(k.prop==="book"){poly([[10,28],[15,27],[20,29],[25,27],[30,28],[29,35],[20,37],[11,35]],1);poly([[12,29],[16,29],[19,30],[19,35],[13,34]],2);poly([[21,30],[25,29],[28,29],[27,34],[21,35]],2);if(k.page)line(20,30,20+k.page*2,27+k.page,4)}
  if(k.prop==="plant"){rect(17,31,8,6,1);rect(18,32,6,4,4);line(20,31,20,25,1);line(20,29,17,27,3);line(20,27,23,25,3);if(k.water){put(25,24+k.water*2,3);put(27,23+k.water*2,3)}}
  if(k.sneeze){put(hx+11+k.sneeze,hy+3,1);put(hx+13+k.sneeze,hy+1,1);put(hx+12+k.sneeze,hy+6,1)}
  if(side<0)for(let y=0;y<H;y++)a[y].reverse();
 }
 return a.flat();
}
function pack(a){let s="";for(let i=0;i<a.length;i+=2)s+=String.fromCharCode(65+a[i]*5+a[i+1]);return s}
function emit(){
 const frames=[],lookup=new Map(),clips=[];
 for(const [id,label,keys] of clipSpecs){
   const steps=keys.map(([ms,pose,lift=0,travel=0])=>{const p=pack(raster(pose));let index=lookup.get(p);if(index===undefined){index=frames.length;frames.push(p);lookup.set(p,index)}return {frame:index,ms,lift,travel}});
   clips.push({id,label,steps,total:steps.reduce((n,s)=>n+s.ms,0)});
 }
 if(frames.length>255)throw Error("too many frames");
 const json=JSON.stringify(clips.map(c=>({name:c.label,steps:c.steps.map(s=>[s.frame,s.ms,s.lift,s.travel]),total:c.total})));
 const header=["#pragma once","#include <stdint.h>","namespace pocketpal {","constexpr uint8_t SPRITE_SIDE=40;","constexpr uint16_t SPRITE_BYTES=800;","constexpr uint16_t SPRITE_COUNT="+frames.length+";","enum class Clip:uint8_t { "+clips.map(c=>c.id).join(",")+", Count };","struct AnimStep {uint8_t frame;uint16_t ms;int8_t lift;uint8_t travel;};","struct AnimClip {const AnimStep* steps;uint8_t count;uint16_t total;};","static const char* const SPRITES[SPRITE_COUNT]={",...frames.map(f=>'"'+f+'",'),"};",...clips.map(c=>"static const AnimStep STEPS_"+c.id+"[]={"+c.steps.map(s=>"{"+[s.frame,s.ms,s.lift,s.travel].join(",")+"}").join(",")+"};"),"static const AnimClip CLIPS[]={",...clips.map(c=>"{STEPS_"+c.id+","+c.steps.length+","+c.total+"},"),"};","static const char ANIMATION_JSON[] = R\"JSON("+json+")JSON\";","inline const AnimClip& clipData(Clip c){return CLIPS[uint8_t(c)<uint8_t(Clip::Count)?uint8_t(c):0];}","inline uint8_t spritePixel(const char* p,unsigned i){uint8_t v=uint8_t(p[i/2]-'A');return i%2?v%5:v/5;}","}",""].join("\n");
 return {header,frames,clips};
}

import {writeFileSync} from 'node:fs';
const result=emit();writeFileSync(new URL('../include/SpriteArt.h',import.meta.url),result.header);console.log(result.frames.length+' unique frames, '+result.clips.length+' clips');
