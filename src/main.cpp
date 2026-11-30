#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <U8g2lib.h>
#include <Wire.h>
#include <esp_system.h>
#include <esp_wifi.h>
#ifndef POCKETPAL_WIFI_CHANNEL
#define POCKETPAL_WIFI_CHANNEL 1
#endif
#ifndef POCKETPAL_WIFI_TX_POWER
#define POCKETPAL_WIFI_TX_POWER WIFI_POWER_8_5dBm
#endif
#include <qrcode.h>
#include "Pet.h"
#include "SaveCodec.h"
#include "Productivity.h"
#include "Adventure.h"
#include "Navigation.h"
#include "Life.h"
#include "SpriteBlitter.h"
#include <time.h>
#ifndef POCKETPAL_I2C_HZ
#define POCKETPAL_I2C_HZ 400000UL
#endif
#ifndef POCKETPAL_FRAME_US
#define POCKETPAL_FRAME_US 16667u
#endif
static_assert(POCKETPAL_FRAME_US>0,"frame period must be positive");
uint32_t nextFrameUs=0,missedFrames=0;
#include <cstring>
#include "PressInput.h"
#ifndef POCKETPAL_FSR_SENSE
#define POCKETPAL_FSR_SENSE 0
#endif
#ifndef POCKETPAL_FSR_RETURN
#define POCKETPAL_FSR_RETURN 1
#endif
static_assert(POCKETPAL_FSR_SENSE != POCKETPAL_FSR_RETURN, "FSR pins must differ");

#include "Portal.h"
#ifndef POCKETPAL_SDA
#define POCKETPAL_SDA 8
#endif
#ifndef POCKETPAL_SCL
#define POCKETPAL_SCL 9
#endif
static_assert(POCKETPAL_FSR_SENSE != POCKETPAL_SDA && POCKETPAL_FSR_SENSE != POCKETPAL_SCL && POCKETPAL_FSR_RETURN != POCKETPAL_SDA && POCKETPAL_FSR_RETURN != POCKETPAL_SCL, "FSR pins must not overlap OLED");
using namespace pocketpal;
U8G2_SH1106_128X64_NONAME_F_HW_I2C display(U8G2_R0,U8X8_PIN_NONE,POCKETPAL_SCL,POCKETPAL_SDA);
WebServer server(80);
Preferences prefs;
Pet pet;
Productivity work;
Adventure adventure;
Navigation nav;
Life life;
char reminderText[TITLE_SIZE]={};uint32_t reminderAt=0;
uint32_t utcNow(){time_t t=time(nullptr);return t>=1700000000&&int64_t(t)<=UINT32_MAX?uint32_t(t):0;}
uint32_t localDay(){uint32_t t=utcNow();return t&&pet.zoneSet?uint32_t((int64_t(t)+int64_t(pet.utcOffset)*60)/86400):0;}
const char* presence="Unknown";
uint32_t presenceAt=0;
bool clockStarted=false;
int localHour(){time_t t=time(nullptr);if(t<1700000000||!pet.zoneSet)return -1;int64_t minutes=int64_t(t)/60+pet.utcOffset;return int((minutes%1440+1440)%1440/60);}
bool nightTime(){int h=localHour();return h>=0&&(h<7||h>=21);}
String apPassword, ssid, wifiPass, apName;
// Public development defaults for local web login only.
static const char WEB_USER[] = "sahoor";
static const char WEB_PASSWORD[] = "1209";
bool setupMode=false, apReady=false, dirty=false, restarting=false, prefsOK=false, acted=false;
uint32_t disconnectedAt=0; bool disconnected=false;
uint32_t lastDiagnostic=0;
uint32_t lastMinute=0,lastSave=0,lastAction=0,restartAt=0,lastRetry=0;
uint32_t reactionAt=0; Action reaction=Action::Pet; bool reacting=false;
QRCode wifiQR;
uint8_t wifiQRBytes[128];
bool qrReady=false, manualSetupView=false, showQR=true;
uint32_t setupViewAt=0;
GestureInput fsr;
void navigate(Gesture g,uint32_t now);
int activeSaveSlot=-1;
uint32_t saveGeneration=0;
bool saveFault=false;
bool savePet(const char* reason);
void buildWifiQR(){
    // Both fields are generated locally: fixed ASCII SSID and hex password.
    // Version 3-L allows up to 53 bytes in byte mode.
    char payload[64];
    int len=snprintf(payload,sizeof(payload),"WIFI:T:WPA;S:%s;P:%s;;",apName.c_str(),apPassword.c_str());
    qrReady=len>0 && len<=53 && qrcode_getBufferSize(3)<=sizeof(wifiQRBytes)
        && qrcode_initText(&wifiQR,wifiQRBytes,3,ECC_LOW,payload)==0;
    Serial.printf("[setup] Wi-Fi QR %s\n",qrReady?"ready":"unavailable; use text");
}
void drawSetupQR(){
    // Standard dark modules on a light field, including a 4-module quiet zone.
    constexpr uint8_t scale=1, quiet=4, x0=2, y0=13;
    const uint8_t side=(wifiQR.size+2*quiet)*scale;
    display.setDrawColor(1);display.drawBox(x0,y0,side,side);
    display.setDrawColor(0);
    for(uint8_t y=0;y<wifiQR.size;y++)for(uint8_t x=0;x<wifiQR.size;x++)
        if(qrcode_getModule(&wifiQR,x,y))display.drawBox(x0+(x+quiet)*scale,y0+(y+quiet)*scale,scale,scale);
    display.setDrawColor(1);
    display.drawStr(0,8,"SCAN TO JOIN WI-FI");
    display.drawStr(43,20,apName.c_str());
    display.drawStr(43,32,"iPhone Camera");
    display.drawStr(43,44,"Tap for password");
    display.drawStr(0,63,"Then: 192.168.4.1");
}
bool applyAction(Action action,uint32_t now){
    if(acted&&uint32_t(now-lastAction)<900)return false;
    acted=true;lastAction=now;Pet previous=pet;pet.act(action);reaction=action;reactionAt=now;reacting=true;life.react(action,now);
    if(!samePet(previous,pet))dirty=true;
    if(dirty)savePet("interaction");
    return true;
}
void pollFSR(uint32_t now){
    Gesture g=fsr.update(digitalRead(POCKETPAL_FSR_SENSE)==LOW,now);
    if(g==Gesture::None)return;
    if(setupMode){
        nav.enter(Page::Home,now);
        if(apReady&&qrReady){
            if(!manualSetupView)showQR=uint32_t(now-setupViewAt)%28000<20000;
            showQR=!showQR;manualSetupView=true;
        }
        Serial.println("[fsr] Setup screen tap");
    }else navigate(g,now);
}
// Legacy ABI is kept only for importing the original preview save.
struct LegacySave { uint32_t magic; uint8_t happiness,energy,fullness,bond; uint32_t xp,coins,ageMinutes; };
static_assert(sizeof(LegacySave)==20,"legacy layout");
const char* const SAVE_KEYS[]={"pet-v6-a","pet-v6-b"};
const char* const V5_KEYS[]={"pet-v5-a","pet-v5-b"};
const char* const V4_KEYS[]={"pet-v4-a","pet-v4-b"};
const char* const V3_KEYS[]={"pet-v3-a","pet-v3-b"};
const char* const V2_KEYS[]={"pet-v2-a","pet-v2-b"};
bool readSave(const char* key,Pet& out,uint32_t& seq){
    if(!prefs.isKey(key))return false;
    uint8_t bytes[SAVE_SIZE];
    size_t n=prefs.getBytesLength(key);
    if((n!=SAVE_SIZE&&n!=V2_SAVE_SIZE)||prefs.getBytes(key,bytes,n)!=n||!decodeSave(bytes,n,out,seq)){
        Serial.printf("[save] Invalid slot %s; ignoring\n",key);return false;
    }
    return true;
}
bool readWorld(const char* key,Pet& p,Productivity& w,Adventure& a,uint32_t& seq){
    if(!prefs.isKey(key))return false;
    uint8_t b[GAME_SAVE_SIZE];
    size_t n=prefs.getBytesLength(key);
    if((n!=sizeof(b)&&n!=WORLD_SAVE_SIZE&&n!=V4_WORLD_SIZE)||prefs.getBytes(key,b,n)!=n||!decodeGame(b,n,p,w,a,seq)){
        Serial.printf("[save] Invalid combined slot %s\n",key);return false;
    }return true;
}
bool savePet(const char* reason){
    lastSave=millis();
    if(!prefsOK){saveFault=true;Serial.println("[save] FAILED: NVS unavailable");return false;}
    const int slot=activeSaveSlot==0?1:0;
    const uint32_t next=saveGeneration+1;
    uint8_t bytes[GAME_SAVE_SIZE],verify[GAME_SAVE_SIZE];
    encodeGame(pet,work,adventure,next,bytes);
    const char* key=SAVE_KEYS[slot];
    if(prefs.putBytes(key,bytes,sizeof(bytes))!=sizeof(bytes)
       ||prefs.getBytesLength(key)!=sizeof(bytes)
       ||prefs.getBytes(key,verify,sizeof(verify))!=sizeof(verify)
       ||memcmp(bytes,verify,sizeof(bytes))!=0){
        saveFault=true;dirty=true;Serial.printf("[save] FAILED reason=%s slot=%s; will retry\n",reason,key);return false;
    }
    activeSaveSlot=slot;saveGeneration=next;dirty=false;saveFault=false;
    Serial.printf("[save] OK reason=%s slot=%s gen=%lu bond=%u age=%lu happiness=%u energy=%u fullness=%u\n",reason,key,(unsigned long)next,unsigned(pet.bond),(unsigned long)pet.ageMinutes,unsigned(pet.happiness),unsigned(pet.energy),unsigned(pet.fullness));
    return true;
}
void loadPet(){
    Pet a,b;uint32_t sa=0,sb=0;
    Productivity wa,wb;Adventure aa,ab;
    const bool va=readWorld(SAVE_KEYS[0],a,wa,aa,sa),vb=readWorld(SAVE_KEYS[1],b,wb,ab,sb);
    if(va||vb){
        activeSaveSlot=vb&&(!va||newerSave(sb,sa))?1:0;
        pet=activeSaveSlot==0?a:b;work=activeSaveSlot==0?wa:wb;adventure=activeSaveSlot==0?aa:ab;saveGeneration=activeSaveSlot==0?sa:sb;
        Serial.printf("[save] RESTORED slot=%s gen=%lu bond=%u age=%lu happiness=%u energy=%u fullness=%u\n",SAVE_KEYS[activeSaveSlot],(unsigned long)saveGeneration,unsigned(pet.bond),(unsigned long)pet.ageMinutes,unsigned(pet.happiness),unsigned(pet.energy),unsigned(pet.fullness));
        return;
    }
    const bool v5a=readWorld(V5_KEYS[0],a,wa,aa,sa),v5b=readWorld(V5_KEYS[1],b,wb,ab,sb);
    if(v5a||v5b){bool takeB=v5b&&(!v5a||newerSave(sb,sa));pet=takeB?b:a;work=takeB?wb:wa;adventure=takeB?ab:aa;saveGeneration=takeB?sb:sa;dirty=true;savePet("v6-migration");return;}
    const bool v4a=readWorld(V4_KEYS[0],a,wa,aa,sa),v4b=readWorld(V4_KEYS[1],b,wb,ab,sb);
    if(v4a||v4b){bool takeB=v4b&&(!v4a||newerSave(sb,sa));pet=takeB?b:a;work=takeB?wb:wa;adventure=takeB?ab:aa;saveGeneration=takeB?sb:sa;dirty=true;Serial.println("[save] RESTORED v4; migrating v5");savePet("v6-migration");return;}
    const bool v3a=readSave(V3_KEYS[0],a,sa),v3b=readSave(V3_KEYS[1],b,sb);
    if(v3a||v3b){bool takeB=v3b&&(!v3a||newerSave(sb,sa));pet=takeB?b:a;saveGeneration=takeB?sb:sa;dirty=true;Serial.println("[save] RESTORED v3; migrating to combined v4");savePet("v6-migration");return;}
    const bool oldA=readSave(V2_KEYS[0],a,sa),oldB=readSave(V2_KEYS[1],b,sb);
    if(oldA||oldB){bool takeB=oldB&&(!oldA||newerSave(sb,sa));pet=takeB?b:a;saveGeneration=takeB?sb:sa;dirty=true;Serial.println("[save] RESTORED v2; migrating without deleting original");savePet("v4-migration");return;}
    if(prefs.isKey("pet-v1")){
        LegacySave old{};
        if(prefs.getBytesLength("pet-v1")==sizeof(old)&&prefs.getBytes("pet-v1",&old,sizeof(old))==sizeof(old)&&old.magic==0x50504C31u&&old.happiness<=100&&old.energy<=100&&old.fullness<=100&&old.bond<=100){
            pet.happiness=old.happiness;pet.energy=old.energy;pet.fullness=old.fullness;pet.bond=old.bond;pet.xp=old.xp;pet.coins=old.coins;pet.ageMinutes=old.ageMinutes;dirty=true;Serial.printf("[save] RESTORED legacy bond=%u age=%lu\n",unsigned(pet.bond),(unsigned long)pet.ageMinutes);savePet("migration");return;
        }
        Serial.println("[save] Legacy save invalid or incompatible");
    }
    Serial.println("[save] No valid save; starting with default pet");
    // Keep the legacy key intact, even after a successful migration.
    dirty=true;savePet("initial");
}
// Run-based compositing: transparent pixels leave the room intact.
SpriteBlitter spriteBlitter;
void drawSprite(uint8_t frame,int x,int y,bool flip){
    spriteBlitter.draw(display.getBufferPtr(),frame,x,y,flip);
}
uint8_t previousBuffer[1024];
bool displaySynced=false;
uint32_t displayFrames=0,displayTransfers=0,displaySkipped=0,displayMicros=0,displayPeak=0;
void flushDisplay(){
    uint32_t start=micros();++displayFrames;
    const uint8_t* buf=display.getBufferPtr();
    if(!displaySynced){display.sendBuffer();memcpy(previousBuffer,buf,sizeof(previousBuffer));displaySynced=true;}
    else{
        uint8_t left[8],right[8];unsigned tiles=0,rows=0;
        for(unsigned row=0;row<8;row++){
            left[row]=16;right[row]=0;
            for(unsigned tile=0;tile<16;tile++){
                unsigned offset=row*128+tile*8;
                if(memcmp(buf+offset,previousBuffer+offset,8)!=0){if(left[row]==16)left[row]=tile;right[row]=tile;}
            }
            if(left[row]!=16){tiles+=right[row]-left[row]+1;++rows;}
        }
        if(!tiles){++displaySkipped;return;}
        if(tiles+rows*2>=112)display.sendBuffer();
        else for(unsigned row=0;row<8;row++)if(left[row]!=16)display.updateDisplayArea(left[row],row,right[row]-left[row]+1,1);
        memcpy(previousBuffer,buf,sizeof(previousBuffer));
    }
    ++displayTransfers;uint32_t us=micros()-start;displayMicros+=us;if(us>displayPeak)displayPeak=us;
}
void drawHabitat(uint32_t now){
    bool night=nightTime();
    bool away=adventure.active()&&!adventure.ready(utcNow())&&!work.focusDeadline;
    if(away){
        display.drawHLine(0,53,128);
        if(adventure.destination==0){for(int x=5;x<128;x+=19){display.drawVLine(x,43,10);display.drawCircle(x,40,3);display.drawPixel(x,39);}}
        else if(adventure.destination==1){for(int x=8;x<128;x+=28){display.drawTriangle(x-7,36,x,14,x+7,36);display.drawVLine(x,36,17);}}
        else{display.drawCircle(112,17,6);for(int y=36;y<53;y+=5)for(int x=2+(y%3)*5;x<126;x+=21)display.drawHLine(x,y,10);}
    }else{
    display.drawFrame(5,12,25,21);display.drawVLine(17,12,21);display.drawHLine(5,22,25);
    if(night){display.drawDisc(23,17,3);display.setDrawColor(0);display.drawDisc(25,16,3);display.setDrawColor(1);display.drawPixel(10,17);}
    else{display.drawCircle(23,17,3);display.drawLine(9,28,14,24);display.drawLine(14,24,17,28);}
    display.drawHLine(0,53,128);
    display.drawFrame(9,45,9,8);display.drawVLine(13,35,10);display.drawLine(13,40,8,36);display.drawLine(13,39,18,34);
    display.drawRFrame(101,43,25,10,2);display.drawRFrame(103,39,9,5,2);display.drawHLine(112,46,12);
    if(work.equipped&1){display.drawHLine(103,33,13);display.drawVLine(109,34,8);display.drawLine(103,33,106,26);display.drawLine(116,33,113,26);display.drawHLine(106,26,8);}
    if(work.equipped&2){display.drawHLine(99,21,24);for(int x=101;x<121;x+=5)display.drawFrame(x,13,4,8);}
    if(work.equipped&4){display.drawCircle(8,35,2);display.drawCircle(15,33,2);display.drawPixel(8,35);display.drawPixel(15,33);}
    }
    int x=life.position(now);
    MotionSample sample=life.sample(now);
    // Contact shadow remains on floor as the bunny arcs above it.
    if(sample.lift<0){int w=18+sample.lift;display.drawHLine(x+20-w/2,53,w);}
    drawSprite(sample.frame,x,14+sample.lift,life.facingLeft());
    display.setFont(u8g2_font_5x7_tr);
    const char* label=away?locationName(adventure.destination):activityName(life.activity());int tx=128-display.getStrWidth(label);if(tx<0)tx=0;
    char shortName[17];std::strncpy(shortName,pet.name,sizeof(shortName));shortName[16]=0;
    while(display.getStrWidth(shortName)>tx-4&&shortName[0])shortName[std::strlen(shortName)-1]=0;
    display.drawStr(0,7,shortName);display.drawStr(tx,7,label);
    if(life.animation()==Clip::Sleep||life.animation()==Clip::Dream||life.animation()==Clip::SleepSigh){uint32_t t=life.phase(now);int dy=int(t/550);display.drawStr(x+29,22-dy,"z");display.drawStr(x+35,16-dy,"Z");}
    if(life.activity()==Activity::Cuddle){int h=x+30;display.drawBox(h,12,2,2);display.drawBox(h+3,12,2,2);display.drawBox(h,14,5,1);display.drawBox(h+1,15,3,1);display.drawPixel(h+2,16);}
    if(life.activity()==Activity::Curious)display.drawStr(x+35,15,"?");
    if(work.focusDeadline){
        uint32_t t=utcNow(),remain=t&&work.focusDeadline>t?work.focusDeadline-t:0;
        char timer[26];if(!t)snprintf(timer,sizeof(timer),"Focus: syncing time");else snprintf(timer,sizeof(timer),"Focus %02lu:%02lu",(unsigned long)(remain/60),(unsigned long)(remain%60));
        display.drawStr(0,63,timer);
    }else if(work.focusPaused){display.drawStr(0,63,"Focus paused");}
    else if(adventure.ready(utcNow())){display.drawStr(0,63,"Loot ready! 2x menu");}
    else if(away){char t[26];uint32_t u=utcNow();if(u)snprintf(t,sizeof(t),"Trip %lu min left",(unsigned long)((adventure.deadline-u+59)/60));else snprintf(t,sizeof(t),"Trip: syncing time");display.drawStr(0,63,t);}
    else if(reminderText[0]&&uint32_t(now-reminderAt)<8000){display.drawStr(0,63,reminderText);}
    else{display.drawStr(0,63,(now/4500)%2?"Hold: focus shortcut":"Tap pet | 2x menu");}
}
void drawNavigation(uint32_t now);
void render(){
    display.clearBuffer(); display.setFont(u8g2_font_5x7_tr); uint32_t now=millis();
    if(setupMode&&!apReady){display.drawStr(0,10,"WI-FI AP FAILED");display.drawStr(0,24,"Retrying setup...");display.drawStr(0,38,"Check serial log");}
    else if(setupMode&&qrReady&&(manualSetupView?showQR:uint32_t(now-setupViewAt)%28000<20000)){drawSetupQR();}
    else if(setupMode){display.drawStr(0,7,"JOIN WI-FI:");display.drawStr(0,17,apName.c_str());display.drawStr(0,28,"Wi-Fi password:");display.drawStr(0,38,apPassword.c_str());display.drawStr(0,49,"Open 192.168.4.1");display.drawStr(0,60,"Web: sahoor / 1209");}
    else if(nav.page!=Page::Home){drawNavigation(now);}
    else {drawHabitat(now);
        if(fsr.pressing()){unsigned w=unsigned(fsr.holdElapsed(now)*128/GestureInput::HoldTime);display.drawHLine(0,8,w>128?128:w);}
    }
    flushDisplay();
}
bool auth(bool mutation=false){
    if(!server.authenticate(WEB_USER,WEB_PASSWORD)){server.requestAuthentication();return false;}
    if(mutation&&server.header("X-PocketPal")!="1"){server.send(403,"application/json","{\"error\":\"header required\"}");return false;}return true;
}
void sendState(){
    char json[900];uint32_t now=millis();
    snprintf(json,sizeof(json),"{\"happiness\":%u,\"energy\":%u,\"fullness\":%u,\"bond\":%u,\"mood\":\"%s\",\"ageMinutes\":%lu,\"saveStatus\":\"%s\",\"saveGeneration\":%lu,\"name\":\"%s\",\"xp\":%lu,\"stage\":\"%s\",\"personality\":\"%s\",\"activity\":\"%s\",\"clip\":%u,\"animationSerial\":%lu,\"phaseMs\":%lu,\"frame\":%u,\"x\":%d,\"from\":%d,\"to\":%d,\"lift\":%d,\"flip\":%s,\"night\":%s,\"hour\":%d,\"zoneSet\":%s,\"presence\":\"%s\"}",unsigned(pet.happiness),unsigned(pet.energy),unsigned(pet.fullness),unsigned(pet.bond),moodName(pet.mood()),(unsigned long)pet.ageMinutes,(!prefsOK||saveFault)?"error":dirty?"pending":"saved",(unsigned long)saveGeneration,pet.name,(unsigned long)pet.xp,growthStage(pet),personality(pet),activityName(life.activity()),unsigned(life.animation()),(unsigned long)life.animationSerial(),(unsigned long)life.phase(now),unsigned(life.frame(now)),life.position(now),life.moveFrom(),life.moveTo(),int(life.sample(now).lift),life.facingLeft()?"true":"false",nightTime()?"true":"false",localHour(),pet.zoneSet?"true":"false",presence);
    server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",json);
}
void tickWork(){
    const uint32_t d=localDay();
    bool changed=work.roll(d);
    const bool finished=work.finishFocus(utcNow(),d,pet);
    life.setFocus(work.focusDeadline!=0,millis());
    if(finished){changed=true;life.greet(millis());}
    uint32_t now=millis(),utc=utcNow();
    if(!setupMode&&!work.focusDeadline&&utc&&pet.zoneSet&&(!reminderText[0]||uint32_t(now-reminderAt)>=8000)){
        unsigned minute=unsigned((int64_t(utc)/60+pet.utcOffset)%1440);
        int i=work.dueReminder(d,minute);
        if(i>=0){std::strncpy(reminderText,work.habits[i].title,TITLE_SIZE);reminderAt=now;changed=true;Serial.printf("[habit] Reminder: %s\n",reminderText);}
    }
    if(changed){dirty=true;savePet("productivity-clock");}
}
void sendWork(){
    tickWork();
    String json; if(!json.reserve(4200)){server.send(503,"application/json","{\"error\":\"memory\"}");return;}
    char b[256];
    json="{\"revision\":"+String(work.revision)+",\"day\":"+String(work.day)+",\"clockReady\":"+(work.today(localDay())?"true":"false")+",\"utc\":"+String(utcNow())+",\"coins\":"+String(pet.coins)+",\"xp\":"+String(pet.xp);
    json+=",\"focusDeadline\":"+String(work.focusDeadline)+",\"focusMinutes\":"+String(work.focusMinutes)+",\"due\":"+String(work.due())+",\"done\":"+String(work.done())+",\"claimed\":"+(work.questClaimed?"true":"false")+",\"saveStatus\":\""+String((!prefsOK||saveFault)?"error":dirty?"pending":"saved")+"\"";
    json+=",\"paused\":"+String(work.focusPaused)+",\"weeklyDays\":"+String(work.weeklyDays)+",\"weeklyClaimed\":"+(work.weeklyClaimed?"true":"false")+",\"owned\":"+String(work.owned)+",\"equipped\":"+String(work.equipped)+",\"reminder\":\""+String(!work.focusDeadline&&reminderText[0]&&uint32_t(millis()-reminderAt)<8000?reminderText:"")+"\",\"habits\":[";
    bool first=true;
    for(unsigned i=0;i<WORK_SLOTS;i++){const Habit& h=work.habits[i];if(!h.title[0])continue;
        if(!first)json+=',';first=false;
        snprintf(b,sizeof(b),"{\"slot\":%u,\"title\":\"%s\",\"kind\":%u,\"days\":%u,\"target\":%lu,\"progress\":%lu,\"streak\":%lu,\"due\":%s,\"dueHistory\":%u,\"doneHistory\":%u,\"reminder\":%u}",i,h.title,unsigned(h.kind),unsigned(h.days),(unsigned long)h.target,(unsigned long)h.progress,(unsigned long)h.streak,scheduled(h,work.day)?"true":"false",unsigned(h.dueHistory),unsigned(h.doneHistory),unsigned(h.reminder));json+=b;
    }
    json+="],\"tasks\":[";first=true;
    for(unsigned i=0;i<WORK_SLOTS;i++){const Task& t=work.tasks[i];if(!t.title[0])continue;if(!first)json+=',';first=false;
        snprintf(b,sizeof(b),"{\"slot\":%u,\"title\":\"%s\",\"done\":%s}",i,t.title,t.done?"true":"false");json+=b;
    }
    json+="],\"tripDeadline\":"+String(adventure.deadline)+",\"destination\":"+String(adventure.destination)+",\"trips\":"+String(adventure.completed)+",\"brightness\":"+String(adventure.brightness)+",\"items\":[";
    for(unsigned i=0;i<ITEMS;i++){if(i)json+=',';json+=String(adventure.items[i]);}json+="]}";server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",json);
}
bool numberArg(const char* name,uint32_t& v){
    String a=server.arg(name);if(!a.length()||a.length()>10)return false;
    uint64_t n=0;for(unsigned i=0;i<a.length();i++){char c=a[i];if(c<'0'||c>'9')return false;n=n*10+unsigned(c-'0');if(n>UINT32_MAX)return false;}v=uint32_t(n);return true;
}
void mutateWork(){
    if(!auth(true))return;
    if(!prefsOK){server.send(503,"application/json","{\"error\":\"storage unavailable\"}");return;}
    tickWork();
    uint32_t rev=0;if(!numberArg("rev",rev)||rev!=work.revision){server.send(409,"application/json","{\"error\":\"state changed; refresh\"}");return;}
    const String op=server.arg("op"),title=server.arg("title");uint32_t i=0,k=0,d=0,target=0,value=0;
    bool ok=false;const uint32_t day=localDay(),coins=pet.coins,before=work.revision;
    if(op=="habitAdd"&&numberArg("kind",k)&&numberArg("days",d)&&numberArg("target",target))ok=work.addHabit(title.c_str(),k,d,target);
    else if(op=="habitRemove"&&numberArg("slot",i))ok=work.removeHabit(i);
    else if(op=="habitProgress"&&numberArg("slot",i)&&numberArg("value",value))ok=work.progressHabit(i,value,day,pet);
    else if(op=="taskAdd")ok=work.addTask(title.c_str());
    else if(op=="taskRemove"&&numberArg("slot",i))ok=work.removeTask(i);
    else if(op=="taskFinish"&&numberArg("slot",i))ok=work.finishTask(i,day,pet);
    else if(op=="questClaim")ok=work.claim(day,pet);
    else if(op=="focusStart"&&numberArg("minutes",value))ok=work.startFocus(utcNow(),day,value);
    else if(op=="focusCancel")ok=work.cancelFocus();
    else if(op=="focusPause")ok=work.pauseFocus(utcNow());
    else if(op=="focusResume")ok=work.resumeFocus(utcNow(),day);
    else if(op=="reminder"&&numberArg("slot",i)&&numberArg("value",value))ok=work.setReminder(i,value);
    else if(op=="history"&&numberArg("slot",i)&&numberArg("offset",k)&&numberArg("value",value)&&value<=1)ok=work.correctHistory(i,k,value!=0,day);
    else if(op=="weeklyClaim")ok=work.claimWeekly(day,pet);
    else if(op=="buy"&&numberArg("slot",i))ok=work.buy(i,pet);
    else if(op=="equip"&&numberArg("slot",i)&&numberArg("value",value)&&value<=1)ok=work.equip(i,value!=0);
    else if(op=="tripStart"&&numberArg("slot",i)){ok=work.today(day)&&adventure.start(i,utcNow(),esp_random());if(ok)work.changed();}
    else if(op=="tripCollect"){ok=work.today(day)&&adventure.collect(utcNow(),pet);if(ok)work.changed();}
    else if(op=="brightness"&&numberArg("value",value)&&(value==30||value==90||value==180)){adventure.brightness=uint8_t(value);display.setContrast(adventure.brightness);work.changed();ok=true;}
    if(!ok){server.send(400,"application/json","{\"error\":\"invalid action, capacity or clock unavailable\"}");return;}
    if(work.revision!=before){dirty=true;savePet("productivity");life.setFocus(work.focusDeadline!=0,millis());if(pet.coins>coins)life.greet(millis());}
    sendWork();
}


struct MenuCard {char title[26],detail[26];uint8_t icon;};
const Page ROOT_PAGES[]={Page::Care,Page::Focus,Page::Habits,Page::Tasks,Page::Quests,Page::World,Page::Bag,Page::Shop,Page::Stats,Page::Settings,Page::Network,Page::Studio,Page::Help};
const char* ROOT_NAMES[]={"Care","Focus","Habits","Tasks","Quests","Adventures","Inventory","Shop","Rabbit stats","Settings","Network","Animation studio","How to use"};
const char* ROOT_HINTS[]={"Feed, pet, play, rest","Read together","Daily progress","Finish a task","Claim your rewards","Explore the world","Your discoveries","Decorate the burrow","How is your bunny?","Screen and presence","Open the web app","Preview the rabbit","One button, 3 gestures"};
const char* CLIP_NAMES[]={"Breathing","Blink","Ear twitch","Sniffing","Curious","Happy","Hop","Settling down","Sleeping","Waking","Eating","Grooming","Reading","Gardening","Stretching","Yawning","Waving","Playful binky","Loafing","Looking around","Surprised","Shy","Tiny sneeze","Ear shake","Digging","Dancing","Listening","Tail wiggle","Peekaboo","Cozy flop","Double blink","Left ear perk","Right ear perk","Dreaming","Drowsy","Nuzzling","Tiny hop","Happy sway","Watching the window","Looking back","Snack break","Paw washing","Alert loaf","Turning a page","Watering pause","Cuddle rest","Sleepy loaf","Sleepy sigh","Tucking paws","Slow rise"};
static_assert(sizeof(CLIP_NAMES)/sizeof(CLIP_NAMES[0])==uint8_t(Clip::Count),"clip names");
unsigned listCount(Page page){unsigned n=0;for(unsigned i=0;i<WORK_SLOTS;i++)if(page==Page::Habits?work.habits[i].title[0]:work.tasks[i].title[0])++n;return n+1;}
unsigned listSlot(Page page,unsigned ordinal){for(unsigned i=0;i<WORK_SLOTS;i++)if(page==Page::Habits?work.habits[i].title[0]:work.tasks[i].title[0]){if(!ordinal)return i;--ordinal;}return WORK_SLOTS;}
const char* SHOP_NAMES[]={"Cozy lamp","Bookshelf","Flower pot"};
const unsigned FOCUS_PRESETS[]={5,15,25,45,60};
char toastText[26]={};uint32_t toastAt=0,confirmRevision=0;
Page confirmPage=Page::Home;uint8_t confirmIndex=0;
uint32_t shownRevision=0;Page shownPage=Page::Home;uint8_t shownIndex=0;
void toast(const char* text,uint32_t now){snprintf(toastText,sizeof(toastText),"%s",text);toastAt=now;}
unsigned menuCount(Page page){
    switch(page){case Page::Root:return sizeof(ROOT_PAGES)/sizeof(ROOT_PAGES[0]);case Page::Care:return 4;case Page::Focus:return work.focusDeadline||work.focusPaused?2:5;
    case Page::Habits:case Page::Tasks:return listCount(page);case Page::Quests:return 2;case Page::World:return adventure.active()?1:LOCATIONS;case Page::Bag:return ITEMS;case Page::Shop:return 3;case Page::Settings:return 3;case Page::Stats:return 4;case Page::Network:return 2;case Page::Studio:return uint8_t(Clip::Count);case Page::Help:return 3;case Page::Confirm:return 2;default:return 1;}
}
const char* pageName(Page page){for(unsigned i=0;i<sizeof(ROOT_PAGES)/sizeof(ROOT_PAGES[0]);i++)if(ROOT_PAGES[i]==page)return ROOT_NAMES[i];return page==Page::Root?"PocketPal":page==Page::Confirm?"Are you sure?":"PocketPal";}
MenuCard card(Page page,unsigned i){
    MenuCard c{};c.icon=0;
    if(page==Page::Habits||page==Page::Tasks)i=listSlot(page,i);
    switch(page){
    case Page::Root:snprintf(c.title,sizeof(c.title),"%s",ROOT_NAMES[i]);snprintf(c.detail,sizeof(c.detail),"%s",ROOT_HINTS[i]);c.icon=uint8_t(i);break;
    case Page::Care:{const char* titles[]={"Feed","Pet","Play","Rest"};const char* hints[]={"A little snack","A little love","Let's have fun","Time to relax"};snprintf(c.title,sizeof(c.title),"%s",titles[i]);snprintf(c.detail,sizeof(c.detail),"%s",hints[i]);c.icon=0;break;}
    case Page::Focus:c.icon=1;if(work.focusDeadline||work.focusPaused){snprintf(c.title,sizeof(c.title),"%s",i?"Cancel session":work.focusDeadline?"Pause session":"Resume session");uint32_t now=utcNow(),r=work.focusPaused?work.focusPaused:now&&work.focusDeadline>now?work.focusDeadline-now:0;snprintf(c.detail,sizeof(c.detail),"%lu:%02lu remaining",(unsigned long)(r/60),(unsigned long)(r%60));}else{snprintf(c.title,sizeof(c.title),"%u minute focus",FOCUS_PRESETS[i]);snprintf(c.detail,sizeof(c.detail),"Read with your rabbit");}break;
    case Page::Habits:c.icon=2;if(i==WORK_SLOTS){snprintf(c.title,sizeof(c.title),"Manage on phone");snprintf(c.detail,sizeof(c.detail),"Add or edit habits");}else{const Habit& h=work.habits[i];snprintf(c.title,sizeof(c.title),"%s",h.title[0]?h.title:"Empty habit slot");if(h.title[0]){if(!scheduled(h,work.day))snprintf(c.detail,sizeof(c.detail),"Not due today");else snprintf(c.detail,sizeof(c.detail),"%lu/%lu %s",(unsigned long)h.progress,(unsigned long)h.target,h.progress==h.target?"done":"2x +1");}else snprintf(c.detail,sizeof(c.detail),"Add via web app");}break;
    case Page::Tasks:c.icon=3;if(i==WORK_SLOTS){snprintf(c.title,sizeof(c.title),"Manage on phone");snprintf(c.detail,sizeof(c.detail),"Add or remove tasks");}else{const Task& t=work.tasks[i];snprintf(c.title,sizeof(c.title),"%s",t.title[0]?t.title:"Empty task slot");snprintf(c.detail,sizeof(c.detail),"%s",!t.title[0]?"Add via web app":t.done?"Completed":"2x to finish");}break;
    case Page::Quests:c.icon=4;snprintf(c.title,sizeof(c.title),"%s",i?"Weekly quest":"Daily quest");if(i)snprintf(c.detail,sizeof(c.detail),"%u/5 %s",unsigned(work.weeklyDays),work.weeklyClaimed?"claimed":"+100 coins");else snprintf(c.detail,sizeof(c.detail),"%u/%u %s",work.done(),work.due(),work.questClaimed?"claimed":"+40 coins");break;
    case Page::World:c.icon=5;if(adventure.active()){snprintf(c.title,sizeof(c.title),"%s",locationName(adventure.destination));if(adventure.ready(utcNow()))snprintf(c.detail,sizeof(c.detail),"2x collect loot!");else snprintf(c.detail,sizeof(c.detail),"Exploring... %lu min",(unsigned long)(utcNow()?(adventure.deadline-utcNow()+59)/60:0));}else{snprintf(c.title,sizeof(c.title),"%s",locationName(i));snprintf(c.detail,sizeof(c.detail),"%lu min / +%lu coins",(unsigned long)tripMinutes(i),(unsigned long)tripCoins(i));}break;
    case Page::Bag:c.icon=6;snprintf(c.title,sizeof(c.title),"%s",itemName(i));snprintf(c.detail,sizeof(c.detail),"%u collected",unsigned(adventure.items[i]));break;
    case Page::Shop:c.icon=7;snprintf(c.title,sizeof(c.title),"%s",SHOP_NAMES[i]);if(work.owned&(1<<i))snprintf(c.detail,sizeof(c.detail),"%s",work.equipped&(1<<i)?"Placed - 2x remove":"Owned - 2x place");else snprintf(c.detail,sizeof(c.detail),"%lu coins (have %lu)",(unsigned long)shopPrice(i),(unsigned long)pet.coins);break;
    case Page::Settings:c.icon=9;if(i==0){snprintf(c.title,sizeof(c.title),"Brightness");snprintf(c.detail,sizeof(c.detail),"%s - 2x cycle",adventure.brightness==30?"Dim":adventure.brightness==90?"Normal":"Bright");}else{snprintf(c.title,sizeof(c.title),"%s",i==1?"I'm home":"I'm away");snprintf(c.detail,sizeof(c.detail),"Presence: %s",presence);}break;
    case Page::Stats:{const char* names[]={"Happiness","Energy","Fullness","Friendship"};unsigned values[]={pet.happiness,pet.energy,pet.fullness,pet.bond};c.icon=8;snprintf(c.title,sizeof(c.title),"%s",names[i]);snprintf(c.detail,sizeof(c.detail),"%u / 100",values[i]);break;}
    case Page::Network:c.icon=10;snprintf(c.title,sizeof(c.title),"%s",i?"Web login":"Web address");if(i)snprintf(c.detail,sizeof(c.detail),"sahoor / 1209");else snprintf(c.detail,sizeof(c.detail),"%s",WiFi.localIP().toString().c_str());break;
    case Page::Studio:c.icon=11;snprintf(c.title,sizeof(c.title),"%s",CLIP_NAMES[i]);snprintf(c.detail,sizeof(c.detail),"%s",work.focusDeadline?"Pause focus first":"2x preview on OLED");break;
    case Page::Help:c.icon=12;snprintf(c.title,sizeof(c.title),"%s",i==0?"Tap once":i==1?"Tap twice":"Hold");snprintf(c.detail,sizeof(c.detail),"%s",i==0?"Next / pet at home":i==1?"Select / open menu":"Back / focus at home");break;
    case Page::Confirm:c.icon=4;snprintf(c.title,sizeof(c.title),"%s",i?"Yes, confirm":"No, go back");if(confirmPage==Page::Shop)snprintf(c.detail,sizeof(c.detail),"%s: %lu coins",SHOP_NAMES[confirmIndex],(unsigned long)shopPrice(confirmIndex));else if(confirmPage==Page::Focus)snprintf(c.detail,sizeof(c.detail),"Cancel focus timer");else snprintf(c.detail,sizeof(c.detail),"%s: %lu min",locationName(confirmIndex),(unsigned long)tripMinutes(confirmIndex));break;
    default:break;
    }return c;
}
void menuIcon(unsigned icon,int x,int y,uint32_t now){
    int bob=(now/350)%2; // small motion only, keeps text and hit targets steady
    switch(icon){
    case 0:{const char* art=SPRITES[clipData(Clip::Happy).steps[2].frame];for(int yy=0;yy<20;yy++)for(int xx=0;xx<20;xx++){int n=0;for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)if(spriteLit(art,xx*2+dx,yy*2+dy))++n;if(n>=2)display.drawPixel(x+3+xx,y+yy);}break;}
    case 1:display.drawCircle(x+12,y+11,10);display.drawLine(x+12,y+11,x+12,y+4);display.drawLine(x+12,y+11,x+18,y+11);display.drawHLine(x+9,y-1,7);break;
    case 2:case 3:display.drawRFrame(x+3,y,19,22,2);for(int j=5;j<20;j+=6){display.drawLine(x+6,y+j,x+8,y+j+2);display.drawLine(x+8,y+j+2,x+11,y+j-2);display.drawHLine(x+13,y+j,6);}break;
    case 4:display.drawRFrame(x+7,y+1,13,13,2);display.drawFrame(x+2,y+3,6,7);display.drawFrame(x+19,y+3,6,7);display.drawVLine(x+13,y+14,6);display.drawHLine(x+6,y+21,15);break;
    case 5:display.drawTriangle(x+1,y+21,x+10,y+4,x+19,y+21);display.drawTriangle(x+12,y+21,x+21,y+9,x+27,y+21);display.drawCircle(x+22,y+2,3);break;
    case 6:display.drawRFrame(x+2,y+7,23,15,2);display.drawRFrame(x+8,y,11,8,2);display.drawHLine(x+3,y+12,21);display.drawBox(x+11,y+10,5,5);break;
    case 7:display.drawRFrame(x+2,y+8,23,14,2);for(int j=2;j<25;j+=5)display.drawBox(x+j,y+2,3,6);display.drawFrame(x+9,y+14,8,8);break;
    case 8:for(int j=0;j<3;j++)display.drawBox(x+3+j*8,y+20-(j+1)*5,5,(j+1)*5);break;
    case 9:for(int j=4;j<24;j+=8){display.drawHLine(x+1,y+j,25);display.drawBox(x+5+(j%3)*5,y+j-2,4,5);}break;
    case 10:display.drawCircle(x+13,y+19,1);display.drawDisc(x+13,y+19,2);display.drawLine(x+6,y+12,x+13,y+6);display.drawLine(x+13,y+6,x+20,y+12);display.drawLine(x+1,y+8,x+13,y);display.drawLine(x+13,y,x+25,y+8);break;
    case 11:display.drawRFrame(x+2,y+2,23,19,2);display.drawTriangle(x+10,y+7,x+10,y+16,x+18,y+11);break;
    default:display.drawCircle(x+13,y+11,11);display.setFont(u8g2_font_6x12_tr);display.drawStr(x+10,y+15,"?");display.setFont(u8g2_font_5x7_tr);break;
    }
    display.drawPixel(x+28,y+1+bob);
}
void centerLine(int y,const char* str){int x=(128-display.getStrWidth(str))/2;display.drawStr(x<0?0:x,y,str);}
void drawNavigation(uint32_t now){
    unsigned count=menuCount(nav.page);if(nav.index>=count)nav.index=0;
    MenuCard c=card(nav.page,nav.index);shownRevision=work.revision;shownPage=nav.page;shownIndex=nav.index;
    display.setFont(u8g2_font_5x7_tr);display.drawStr(2,8,pageName(nav.page));
    char n[12];snprintf(n,sizeof(n),"%u/%u",unsigned(nav.index)+1,count);display.drawStr(127-display.getStrWidth(n),8,n);
    display.drawHLine(0,10,128);
    // One item at a time, generous icon, full-width text, and an explicit selected position.
    menuIcon(c.icon,51,13,now);
    display.setFont(u8g2_font_6x12_tr);if(display.getStrWidth(c.title)>126)display.setFont(u8g2_font_5x7_tr);centerLine(44,c.title);
    display.setFont(u8g2_font_5x7_tr);centerLine(53,c.detail);
    if(toastText[0]&&now-toastAt<1800){display.setDrawColor(1);display.drawBox(0,54,128,10);display.setDrawColor(0);centerLine(62,toastText);display.setDrawColor(1);}
    else centerLine(63,"1 Next  2 OK  Hold Back");
    if(fsr.pressing()){unsigned w=unsigned(fsr.holdElapsed(now)*128/GestureInput::HoldTime);display.drawHLine(0,11,w>128?128:w);}
    else if(count>1){int x=int(nav.index*128/count);int w=int(128/count);display.drawHLine(x,55,w>0?w:1);}
}
void persistMenu(bool ok,uint32_t before,uint32_t coins,uint32_t now){
    if(!ok){toast(!work.today(localDay())?"Sync clock / web app":"Not available yet",now);return;}
    if(work.revision!=before){dirty=true;bool saved=savePet("button");life.setFocus(work.focusDeadline!=0,millis());if(pet.coins>coins)life.greet(millis());toast(saved?"Saved!":"Save pending",now);}
    else toast("Already done",now);
}
void executeMenu(Page page,unsigned i,uint32_t now,bool confirmed=false){
    if(page==Page::Habits||page==Page::Tasks)i=listSlot(page,i);
    const uint32_t before=work.revision,coins=pet.coins,day=localDay();bool ok=false;
    if(page==Page::Root){nav.enter(ROOT_PAGES[i],now);return;}
    if(page==Page::Care){static const Action a[]={Action::Feed,Action::Pet,Action::Play,Action::Rest};if(applyAction(a[i],now))nav.enter(Page::Home,now);else toast("Give bunny a moment",now);return;}
    if(page==Page::Help||page==Page::Bag||page==Page::Stats||page==Page::Network){toast("Tap next / hold back",now);return;}
    if(page==Page::Studio){if(work.focusDeadline){toast("Pause focus first",now);return;}life.preview(Clip(i),now);nav.enter(Page::Home,now);return;}
    if(!prefsOK){toast("Storage unavailable",now);return;}
    if(!confirmed&&((page==Page::Shop&&!(work.owned&(1<<i)))||(page==Page::Focus&&(work.focusDeadline||work.focusPaused)&&i==1)||(page==Page::World&&!adventure.active()))){confirmPage=page;confirmIndex=uint8_t(i);confirmRevision=work.revision;nav.confirm(now);return;}
    switch(page){
    case Page::Focus:if(work.focusDeadline||work.focusPaused){if(i==1)ok=work.cancelFocus();else ok=work.focusDeadline?work.pauseFocus(utcNow()):work.resumeFocus(utcNow(),day);}else if(i<5&&!confirmed)ok=work.startFocus(utcNow(),day,FOCUS_PRESETS[i]);break;
    case Page::Habits:if(i<WORK_SLOTS){const Habit& h=work.habits[i];if(h.title[0]&&h.progress<h.target)ok=work.progressHabit(i,h.progress+1,day,pet);}break;
    case Page::Tasks:if(i<WORK_SLOTS)ok=work.finishTask(i,day,pet);break;
    case Page::Quests:ok=i?work.claimWeekly(day,pet):work.claim(day,pet);break;
    case Page::World:if(adventure.active()){ok=work.today(day)&&adventure.collect(utcNow(),pet);}else if(confirmed)ok=work.today(day)&&adventure.start(i,utcNow(),esp_random());if(ok)work.changed();break;
    case Page::Shop:ok=work.owned&(1<<i)?work.equip(i,!(work.equipped&(1<<i))):confirmed&&work.buy(i,pet);break;
    case Page::Settings:if(i==0){adventure.brightness=adventure.brightness==30?90:adventure.brightness==90?180:30;display.setContrast(adventure.brightness);work.changed();ok=true;}else{presence=i==1?"Home":"Away";presenceAt=millis();if(i==1)life.greet(now);toast("Presence updated",now);return;}break;
    default:break;
    }
    persistMenu(ok,before,coins,now);
    if(ok&&page==Page::Focus&&work.focusDeadline)nav.enter(Page::Home,now);
    else if(ok&&page==Page::World&&adventure.active())nav.enter(Page::Home,now);
}
void navigate(Gesture g,uint32_t now){
    nav.lastInput=now;toastText[0]=0;
    if(nav.page==Page::Home){if(g==Gesture::Tap)applyAction(Action::Pet,now);else nav.enter(g==Gesture::Hold?Page::Focus:Page::Root,now);return;}
    if(g==Gesture::Hold){nav.back(now);return;}
    unsigned count=menuCount(nav.page);if(nav.index>=count)nav.index=0;
    if(g==Gesture::Tap){nav.next(count,now);return;}
    if(g!=Gesture::Double)return;
    if(nav.page==Page::Confirm){bool yes=nav.index==1;nav.back(now);if(yes){if(confirmRevision!=work.revision){toast("Changed - try again",now);return;}executeMenu(confirmPage,confirmIndex,now,true);}return;}
    if(shownPage!=nav.page||shownIndex!=nav.index||shownRevision!=work.revision){toast("Updated - select again",now);return;}
    executeMenu(nav.page,nav.index,now);
}

void routes(){
    const char* headers[]={"X-PocketPal"};server.collectHeaders(headers,1);
    server.on("/",HTTP_GET,[]{if(auth()){server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html; charset=utf-8",PORTAL);}});
    server.on("/api/state",HTTP_GET,[]{if(auth())sendState();});
    server.on("/api/productivity",HTTP_GET,[]{if(auth())sendWork();});
    server.on("/api/productivity",HTTP_POST,mutateWork);
    server.on("/api/animation",HTTP_GET,[]{if(!auth())return;server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",ANIMATION_JSON);});
    server.on("/api/art",HTTP_GET,[]{if(!auth())return;String id=server.arg("id");if(id.length()>3||!id.length()||strspn(id.c_str(),"0123456789")!=id.length()||id.toInt()>=SPRITE_COUNT){server.send(400,"text/plain","Invalid sprite");return;}server.sendHeader("Cache-Control","no-store");server.send(200,"text/plain",SPRITES[id.toInt()]);});
    server.on("/api/clip",HTTP_GET,[]{if(!auth())return;String id=server.arg("id");if(id.length()>2||!id.length()||strspn(id.c_str(),"0123456789")!=id.length()||id.toInt()>=uint8_t(Clip::Count)){server.send(400,"text/plain","Invalid clip");return;}
        const AnimClip& clip=clipData(Clip(id.toInt()));String body;if(!body.reserve(clip.count*SPRITE_BYTES+1)){server.send(503,"text/plain","Memory low");return;}
        for(unsigned i=0;i<clip.count;i++)body+=SPRITES[clip.steps[i].frame];
        server.sendHeader("Cache-Control","no-store");server.send(200,"text/plain",body);
    });
    server.on("/api/preview",HTTP_POST,[]{if(!auth(true))return;String id=server.arg("id");if(setupMode||work.focusDeadline||id.length()>2||!id.length()||strspn(id.c_str(),"0123456789")!=id.length()||id.toInt()>=uint8_t(Clip::Count)){server.send(400,"application/json","{\"error\":\"invalid preview\"}");return;}life.preview(Clip(id.toInt()),millis());sendState();});
    server.on("/api/profile",HTTP_POST,[]{if(!auth(true))return;String n=server.arg("name"),z=server.arg("offset");char* tail=nullptr;long offset=strtol(z.c_str(),&tail,10);
        if(!Pet::validName(n.c_str())||!z.length()||!tail||*tail||offset< -720||offset>840){server.send(400,"application/json","{\"error\":\"invalid name or timezone\"}");return;}
        Pet old=pet;memset(pet.name,0,sizeof(pet.name));memcpy(pet.name,n.c_str(),n.length());pet.utcOffset=int16_t(offset);pet.zoneSet=true;
        if(!samePet(old,pet))dirty=true;if(dirty)savePet("profile");sendState();
    });
    server.on("/api/presence",HTTP_POST,[]{if(!auth(true))return;String v=server.arg("state");if(v=="home"){presence="Home";life.greet(millis());}else if(v=="away")presence="Away";else if(v=="unknown")presence="Unknown";else{server.send(400,"application/json","{\"error\":\"invalid presence\"}");return;}presenceAt=millis();sendState();});
    server.on("/api/action",HTTP_POST,[]{if(!auth(true))return;String a=server.arg("action");Action action;if(a=="feed")action=Action::Feed;else if(a=="pet")action=Action::Pet;else if(a=="play")action=Action::Play;else if(a=="rest")action=Action::Rest;else{server.send(400,"application/json","{\"error\":\"unknown action\"}");return;}uint32_t now=millis();if(!applyAction(action,now)){server.send(429,"application/json","{\"error\":\"slow down\"}");return;}sendState();});
    server.on("/api/wifi",HTTP_POST,[]{if(!auth(true))return;if(!prefsOK){server.send(503,"application/json","{\"error\":\"storage unavailable\"}");return;}String s=server.arg("ssid"),p=server.arg("password");if(s.length()<1||s.length()>32||p.length()>63||(p.length()>0&&p.length()<8)){server.send(400,"application/json","{\"error\":\"invalid wifi\"}");return;}if(prefs.putString("wifi-pass",p)!=p.length()||prefs.putString("ssid",s)!=s.length()){server.send(500,"application/json","{\"error\":\"save failed\"}");return;}if(dirty&&!savePet("wifi-restart")){server.send(503,"application/json","{\"error\":\"pet save failed; retry\"}");return;}server.send(200,"application/json","{\"ok\":true}");restarting=true;restartAt=millis();});
    server.onNotFound([]{server.send(404,"text/plain","Not found");});server.begin();
}
// Start a visible, password-protected recovery AP. Never report success until the driver does.
bool startSetupAP(){
    setupMode=true; apReady=false;
    Serial.println("[wifi] Starting setup access point");
    WiFi.mode(WIFI_OFF); delay(150);
    if(!WiFi.mode(WIFI_AP)){Serial.println("[wifi] AP mode failed");return false;}
    delay(150);
    bool powerOK=WiFi.setTxPower(POCKETPAL_WIFI_TX_POWER);
    Serial.printf("[wifi] TX power configuration %s; actual=%d quarter-dBm\n",powerOK?"OK":"FAILED",int(WiFi.getTxPower()));
    IPAddress ip(192,168,4,1), mask(255,255,255,0);
    if(!WiFi.softAPConfig(ip,ip,mask)){Serial.println("[wifi] AP IP configuration failed");return false;}
    if(!WiFi.softAP(apName.c_str(),apPassword.c_str(),POCKETPAL_WIFI_CHANNEL,0,2)){Serial.println("[wifi] softAP failed");return false;}
    apReady=true;manualSetupView=false;showQR=true;setupViewAt=millis();buildWifiQR();
    wifi_config_t cfg{};
    esp_err_t err=esp_wifi_get_config(WIFI_IF_AP,&cfg);
    Serial.printf("[wifi] AP ready: %s, IP %s, requested channel %d, BSSID %s\n",apName.c_str(),WiFi.softAPIP().toString().c_str(),POCKETPAL_WIFI_CHANNEL,WiFi.softAPmacAddress().c_str());
    if(err==ESP_OK)Serial.printf("[wifi] Driver config: channel=%u hidden=%u auth=%d beacon=%u ms\n",unsigned(cfg.ap.channel),unsigned(cfg.ap.ssid_hidden),int(cfg.ap.authmode),unsigned(cfg.ap.beacon_interval));
    else Serial.printf("[wifi] Driver config read failed: %d\n",int(err));
    return true;
}
void setup(){
    Serial.begin(115200);delay(750);
    // Passive two-lead FSR only. Sense is weakly pulled high; return can only sink.
    pinMode(POCKETPAL_FSR_SENSE,INPUT_PULLUP);
    pinMode(POCKETPAL_FSR_RETURN,OUTPUT_OPEN_DRAIN);digitalWrite(POCKETPAL_FSR_RETURN,LOW);
    Serial.printf("\n[PocketPal] Boot; reset reason=%d, free heap=%lu\n",int(esp_reset_reason()),(unsigned long)ESP.getFreeHeap());
    Serial.println("[boot] Initializing OLED");display.setBusClock(POCKETPAL_I2C_HZ);display.begin();display.setContrast(90);
    Serial.println("[boot] Opening preferences");prefsOK=prefs.begin("pocketpal",false);if(prefsOK){loadPet();apPassword=prefs.getString("admin","");ssid=prefs.getString("ssid","");wifiPass=prefs.getString("wifi-pass","");}
    else {saveFault=true;Serial.println("[boot] Preferences unavailable; setup will not persist");}
    display.setContrast(adventure.brightness);
    if(apPassword.length()!=16){char b[17];snprintf(b,sizeof(b),"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());apPassword=b;if(prefsOK)prefs.putString("admin",apPassword);}
    char name[24];snprintf(name,sizeof(name),"PocketPal-%04X",unsigned(ESP.getEfuseMac()&0xffff));apName=name;
    WiFi.persistent(false);
    if(ssid.length()){
        Serial.println("[wifi] Saved network found; trying station mode");
        WiFi.mode(WIFI_STA);WiFi.setTxPower(POCKETPAL_WIFI_TX_POWER);WiFi.begin(ssid.c_str(),wifiPass.c_str());uint32_t start=millis();while(WiFi.status()!=WL_CONNECTED&&uint32_t(millis()-start)<15000){display.clearBuffer();display.setFont(u8g2_font_5x7_tr);display.drawStr(0,20,"Connecting Wi-Fi...");display.sendBuffer();delay(250);}
    }
    if(WiFi.status()!=WL_CONNECTED){Serial.printf("[wifi] No station connection; status=%d\n",int(WiFi.status()));startSetupAP();}
    else{MDNS.begin("pocketpal");MDNS.addService("http","tcp",80);Serial.printf("[wifi] Home Wi-Fi connected: %s (setup AP off)\n",WiFi.localIP().toString().c_str());}
    life.begin(millis(),esp_random());life.setFocus(work.focusDeadline!=0,millis());routes();lastMinute=lastSave=lastRetry=millis();render();nextFrameUs=micros()+POCKETPAL_FRAME_US;
}
void loop(){
    server.handleClient();uint32_t now=millis();pollFSR(now);now=millis();
    if(!clockStarted&&WiFi.status()==WL_CONNECTED){configTime(0,0,"pool.ntp.org","time.nist.gov");clockStarted=true;}
    if(uint32_t(now-presenceAt)>=12u*60u*60u*1000u){presence="Unknown";presenceAt=now;}
    tickWork();
    nav.tick(millis());
    life.tick(pet,millis(),nightTime());
    if(uint32_t(now-lastDiagnostic)>=5000){lastDiagnostic=now;Serial.printf("[animation] frames=%lu transfers=%lu unchanged=%lu avg_us=%lu peak_us=%lu missed=%lu bus=%lu\n",(unsigned long)displayFrames,(unsigned long)displayTransfers,(unsigned long)displaySkipped,(unsigned long)(displayTransfers?displayMicros/displayTransfers:0),(unsigned long)displayPeak,(unsigned long)missedFrames,(unsigned long)POCKETPAL_I2C_HZ);missedFrames=0;displayFrames=displayTransfers=displaySkipped=displayMicros=displayPeak=0;Serial.printf("[status] uptime=%lus heap=%lu mode=%d STA=%d AP=%s clients=%u IP=%s\n",(unsigned long)(now/1000),(unsigned long)ESP.getFreeHeap(),int(WiFi.getMode()),int(WiFi.status()),apReady?"ready":"off",unsigned(WiFi.softAPgetStationNum()),(setupMode?WiFi.softAPIP():WiFi.localIP()).toString().c_str());}if(restarting&&uint32_t(now-restartAt)>1000)ESP.restart();
    if(uint32_t(now-lastMinute)>=60000){lastMinute+=60000;pet.minute();dirty=true;}
    if(dirty&&uint32_t(millis()-lastSave)>=(saveFault?5000u:60000u))savePet(saveFault?"retry":"periodic");
    if(setupMode){
        if(!apReady&&uint32_t(now-lastRetry)>=10000){startSetupAP();lastRetry=millis();}
    }else if(WiFi.status()!=WL_CONNECTED){
        if(!disconnected){disconnected=true;disconnectedAt=now;Serial.println("[wifi] Station disconnected");}
        if(uint32_t(now-disconnectedAt)>=60000){Serial.println("[wifi] Falling back to setup AP");startSetupAP();lastRetry=millis();}
        else if(uint32_t(now-lastRetry)>=15000){lastRetry=now;WiFi.reconnect();}
    }else{disconnected=false;}
    const uint32_t us=micros();
    if(int32_t(us-nextFrameUs)>=0){
        const uint32_t late=us-nextFrameUs,slots=late/POCKETPAL_FRAME_US;
        missedFrames+=slots;nextFrameUs+=(slots+1)*POCKETPAL_FRAME_US;render();
    }
    delay(1);
}
