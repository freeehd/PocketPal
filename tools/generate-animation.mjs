// Approved artwork atlas: extracted from the user-selected sheet, 40x40.
// No ellipses, polygons or procedural anatomy. Only pixel poses and small pose edits.
const W=40,H=40;
function build(poses){
 const raw=Object.fromEntries(Object.entries(poses).map(([k,rows])=>[k,rows.join("").split("").map(Number)]));
 const copy=k=>raw[k].slice(),put=(a,x,y,c)=>{if(x>=0&&x<40&&y>=0&&y<40)a[y*40+x]=c};
 const rect=(a,x,y,w,h,c)=>{for(let j=0;j<h;j++)for(let i=0;i<w;i++)put(a,x+i,y+j,c)};
 function mirror(a){return a.map((_,i)=>a[Math.floor(i/40)*40+39-i%40]);}
 // Preserve contact baseline (row 38); only stretch upper body by 1-2 pixels.
 function height(a,delta){if(!delta)return a.slice();let top=0;while(top<38&&!a.slice(top*40,top*40+40).some(Boolean))top++;const old=39-top,nh=old+delta,nt=39-nh,b=Array(1600).fill(0);for(let y=nt;y<39;y++){let sy=top+Math.min(old-1,Math.floor((y-nt)*old/nh));for(let x=0;x<40;x++)b[y*40+x]=a[sy*40+x];}return b;}
 function lean(a,d){const b=Array(1600).fill(0);for(let y=0;y<40;y++){const dx=y<30?Math.round(d*(30-y)/20):0;for(let x=0;x<40;x++)if(a[y*40+x])put(b,x+dx,y,a[y*40+x]);}return b;}
 function expression(a,kind){ // front idle eye coordinates, deliberately minimal.
   for(const x of [15,23]){rect(a,x-1,24,4,3,2);if(kind==="blink")rect(a,x-1,25,3,1,1);else if(kind==="half")rect(a,x,25,2,1,1);else if(kind==="wide")rect(a,x,23,2,3,1);else rect(a,x,24,2,2,1);}
   return a;
 }
 function prop(a,kind,p=0){ // pixel props, not character anatomy
  if(kind==="book"){
    const rows=["1111110111111","1222221122221","1224221124221","1222221122221","1242221122421","1222221122221","1111111111111"];
    rows.forEach((r,y)=>[...r].forEach((c,x)=>{if(c!=="0")put(a,13+x,31+y,+c)}));
    if(p)for(let y=31;y<36;y++)put(a,19+(p===1?1:2),y,4);
  }else if(kind==="plant"){
    ["0011100","0112110","1121211","0121210","0012100","0011100","1111111","1444441","1444441","0111110"].forEach((r,y)=>[...r].forEach((c,x)=>{if(c!=="0")put(a,16+x,28+y,+c)}));
    if(p){put(a,25,28+p,3);put(a,27,26+p,3);}
  }return a;
 }
 function frame(key){
   const [name,...mods]=key.split(":");let a=copy(name);
   for(const m of mods){
    if(m==="up")a=height(a,1);else if(m==="up2")a=height(a,2);else if(m==="down")a=height(a,-1);else if(m==="down2")a=height(a,-2);
    else if(m==="left")a=lean(a,-1);else if(m==="right")a=lean(a,1);else if(m==="flip")a=mirror(a);
    else if(["blink","half","wide","open"].includes(m))a=expression(a,m);
    else if(m.startsWith("book"))a=prop(a,"book",Number(m.slice(4))||0);
    else if(m.startsWith("plant"))a=prop(a,"plant",Number(m.slice(5))||0);
    else if(m==="yawn"){rect(a,19,28,2,2,1);}
    else if(m==="chew"){put(a,18,23,4);put(a,19,24,3);}
    else if(m==="sniff"){put(a,19,26,3);put(a,20,26,3);}
    else throw Error("unknown edit "+m);
   }return a;
 }
 // Each entry: source pose with local pixel edit, hold ms, vertical lift, horizontal travel.
 // Rest poses have their own artwork. Hop keys are independent reference poses.
 const specs=[
 ["Idle","Breathing",[["idle",1600],["idle:up",300],["idle:up2",360],["idle:up",300],["idle",1100]]],
 ["Blink","Blink",[["idle",140],["idle:half",65],["idle:blink",100],["idle:half",65],["idle",180]]],
 ["Ear","Ear twitch",[["idle",180],["idle:left",90],["curious",120],["idle:right",90],["idle",200]]],
 ["Sniff","Sniffing",[["idle",200],["idle:sniff",110],["idle:sniff:down",100],["idle:sniff",110],["idle",200]]],
 ["Curious","Curious",[["idle",180],["idle:right",130],["curious",550],["curious:left",180],["idle",240]]],
 ["Happy","Happy",[["idle",110],["happy:down",100],["happy",160,-1],["happy:up",140,-2],["happy:down",120],["happy",500],["idle",220]]],
 ["Hop","Hop",[["crouch",130],["crouch:down",85],["air:up",65,-2,8],["air:up2",55,-5,27],["air",65,-7,49],["air:down",65,-5,72],["air:down2",65,-2,93],["land:down",90,0,100],["land",120,0,100],["crouch",120,0,100]]],
 ["SleepDown","Settling down",[["idle:half",240],["idle:blink:down2",160],["crouch:down",180],["loaf:down",200],["sleep",400]]],
 ["Sleep","Sleeping",[["sleep",900],["sleep:up",440],["sleep:up2",600],["sleep:up",440],["sleep",900]]],
 ["Wake","Waking",[["sleep",220],["sleep:up",180],["loaf",220],["crouch",160],["idle:half",160],["idle",300]]],
 ["Eat","Eating",[["eat",220],["eat:chew",120],["eat:down",130],["eat:chew",120],["eat:up",150],["eat",420]]],
 ["Groom","Grooming",[["idle",180],["groom",220],["groom:left",140],["groom",140],["groom:right",140],["groom",220],["idle",260]]],
 ["Read","Reading",[["idle:book",700],["idle:half:book",260],["idle:book1",190],["idle:book2",160],["idle:book",700]]],
 ["Garden","Gardening",[["idle:plant",340],["idle:plant:left",180],["idle:plant1",160],["idle:plant2",160],["idle:plant3",160],["idle:plant",420]]],
 ["Stretch","Stretching",[["idle:half",160],["crouch",130],["hero",320],["hero:down",220],["idle",300]]],
 ["Yawn","Yawning",[["idle:half",160],["idle:blink:yawn",220],["idle:blink:yawn:up",340],["idle:half",180],["idle",300]]],
 ["Wave","Waving",[["idle",180],["happy",140],["groom:flip",120],["happy",120],["groom:flip:right",120],["happy",250],["idle",220]]],
 ["Binky","Playful binky",[["idle",140],["crouch:down",100],["air:up",65,-2],["air:left",65,-5],["air:right",75,-7],["air:down",70,-4],["land:down",90],["land",140],["happy",300]]],
 ["Loaf","Loafing",[["loaf",1400],["loaf:up",480],["loaf:up2",540],["loaf:up",480],["loaf",1000]]],
 ["Look","Looking around",[["idle",260],["curious",300],["side:flip",330],["back",250],["side",330],["idle",220]]],
 ["Surprise","Surprised",[["idle",180],["idle:wide:up",120,-1],["air",150,-2],["idle:wide",400],["idle",240]]],
 ["Shy","Shy",[["idle",180],["idle:half",160],["groom",400],["groom:left",250],["idle",220]]],
 ["Sneeze","Tiny sneeze",[["idle",180],["idle:sniff",200],["idle:blink:yawn",220],["land:down",70],["idle:wide",160],["idle",280]]],
 ["Shake","Ear shake",[["idle",150],["idle:left",80],["idle:right",80],["idle:left",80],["idle:right",90],["idle",240]]],
 ["Dig","Digging",[["side",180],["crouch",120],["crouch:down",100],["crouch",100],["crouch:down",100],["curious",260]]],
 ["Dance","Dancing",[["happy",160],["happy:left",120,-1],["happy:right",120],["air:right",120,-2],["land",120],["happy:left",120],["happy",260]]],
 ["Listen","Listening",[["idle",200],["idle:right",160],["curious",650],["curious:left",180],["idle",260]]],
 ["Tail","Tail wiggle",[["side",200],["back",180],["back:left",120],["back:right",120],["back:left",120],["back",180],["side",200]]],
 ["Peek","Peekaboo",[["idle:blink:down",240],["idle:half",120],["idle:wide:up",120],["happy",420],["idle",200]]],
 ["Flop","Cozy flop",[["idle:half",220],["crouch",160],["loaf",220],["sleep:up",180],["sleep",700]]]
 ];
 const frames=[],lookup=new Map(),clips=[];
 for(const [id,label,keys] of specs){
   const steps=keys.map(([key,ms,lift=0,travel=0])=>{const a=frame(key);let p="";for(let i=0;i<1600;i+=2)p+=String.fromCharCode(65+a[i]*5+a[i+1]);let index=lookup.get(p);if(index===undefined){index=frames.length;frames.push(p);lookup.set(p,index)}return {frame:index,ms,lift,travel};});
   if(new Set(steps.map(s=>s.frame)).size<2)throw Error("static clip "+id);
   clips.push({id,label,steps,total:steps.reduce((n,s)=>n+s.ms,0)});
 }
 const json=JSON.stringify(clips.map(c=>({name:c.label,steps:c.steps.map(s=>[s.frame,s.ms,s.lift,s.travel]),total:c.total})));
 const header=["#pragma once","#include <stdint.h>","namespace pocketpal {","constexpr uint8_t SPRITE_SIDE=40;","constexpr uint16_t SPRITE_BYTES=800;","constexpr uint16_t SPRITE_COUNT="+frames.length+";","enum class Clip:uint8_t { "+clips.map(c=>c.id).join(",")+", Count };","struct AnimStep {uint8_t frame;uint16_t ms;int8_t lift;uint8_t travel;};","struct AnimClip {const AnimStep* steps;uint8_t count;uint16_t total;};","static const char* const SPRITES[SPRITE_COUNT]={",...frames.map(f=>'"'+f+'",'),"};",...clips.map(c=>"static const AnimStep STEPS_"+c.id+"[]={"+c.steps.map(s=>"{"+[s.frame,s.ms,s.lift,s.travel].join(",")+"}").join(",")+"};"),"static const AnimClip CLIPS[]={",...clips.map(c=>"{STEPS_"+c.id+","+c.steps.length+","+c.total+"},"),"};","static const char ANIMATION_JSON[] = R\"JSON("+json+")JSON\";","inline const AnimClip& clipData(Clip c){return CLIPS[uint8_t(c)<uint8_t(Clip::Count)?uint8_t(c):0];}","inline uint8_t spritePixel(const char* p,unsigned i){uint8_t v=uint8_t(p[i/2]-'A');return i%2?v%5:v/5;}","// A lit silhouette contour keeps the plush shape readable against the unlit OLED.","inline bool spriteLit(const char* p,int x,int y){uint8_t c=spritePixel(p,y*40+x);if(c==2||c==4)return true;if(c!=1)return false;for(int dy=-2;dy<=2;dy++){int w=2-(dy<0?-dy:dy);for(int dx=-w;dx<=w;dx++){int xx=x+dx,yy=y+dy;if(xx<0||xx>=40||yy<0||yy>=40||!spritePixel(p,yy*40+xx))return true;}}return false;}","}",""].join("\n");
 return {header,frames,clips};
}

import {readFileSync,writeFileSync} from 'node:fs';
const poses=JSON.parse(readFileSync(new URL('../assets/rabbit-poses.json',import.meta.url),'utf8'));const result=build(poses);writeFileSync(new URL('../include/SpriteArt.h',import.meta.url),result.header);console.log(result.frames.length+' unique frames, '+result.clips.length+' clips');
