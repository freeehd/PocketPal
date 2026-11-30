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
PressInput fsr;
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
    if(!fsr.update(digitalRead(POCKETPAL_FSR_SENSE)==LOW,now))return;
    if(setupMode){
        if(apReady&&qrReady){
            if(!manualSetupView)showQR=uint32_t(now-setupViewAt)%28000<20000;
            showQR=!showQR;manualSetupView=true;
        }
        Serial.println("[fsr] Setup screen tap");
    }else if(applyAction(Action::Pet,now))Serial.println("[fsr] Rabbit petted");
}
// Legacy ABI is kept only for importing the original preview save.
struct LegacySave { uint32_t magic; uint8_t happiness,energy,fullness,bond; uint32_t xp,coins,ageMinutes; };
static_assert(sizeof(LegacySave)==20,"legacy layout");
const char* const SAVE_KEYS[]={"pet-v5-a","pet-v5-b"};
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
bool readWorld(const char* key,Pet& p,Productivity& w,uint32_t& seq){
    if(!prefs.isKey(key))return false;
    uint8_t b[WORLD_SAVE_SIZE];
    size_t n=prefs.getBytesLength(key);
    if((n!=sizeof(b)&&n!=V4_WORLD_SIZE)||prefs.getBytes(key,b,n)!=n||!decodeWorld(b,n,p,w,seq)){
        Serial.printf("[save] Invalid combined slot %s\n",key);return false;
    }return true;
}
bool savePet(const char* reason){
    lastSave=millis();
    if(!prefsOK){saveFault=true;Serial.println("[save] FAILED: NVS unavailable");return false;}
    const int slot=activeSaveSlot==0?1:0;
    const uint32_t next=saveGeneration+1;
    uint8_t bytes[WORLD_SAVE_SIZE],verify[WORLD_SAVE_SIZE];
    encodeWorld(pet,work,next,bytes);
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
    Productivity wa,wb;
    const bool va=readWorld(SAVE_KEYS[0],a,wa,sa),vb=readWorld(SAVE_KEYS[1],b,wb,sb);
    if(va||vb){
        activeSaveSlot=vb&&(!va||newerSave(sb,sa))?1:0;
        pet=activeSaveSlot==0?a:b;work=activeSaveSlot==0?wa:wb;saveGeneration=activeSaveSlot==0?sa:sb;
        Serial.printf("[save] RESTORED slot=%s gen=%lu bond=%u age=%lu happiness=%u energy=%u fullness=%u\n",SAVE_KEYS[activeSaveSlot],(unsigned long)saveGeneration,unsigned(pet.bond),(unsigned long)pet.ageMinutes,unsigned(pet.happiness),unsigned(pet.energy),unsigned(pet.fullness));
        return;
    }
    const bool v4a=readWorld(V4_KEYS[0],a,wa,sa),v4b=readWorld(V4_KEYS[1],b,wb,sb);
    if(v4a||v4b){bool takeB=v4b&&(!v4a||newerSave(sb,sa));pet=takeB?b:a;work=takeB?wb:wa;saveGeneration=takeB?sb:sa;dirty=true;Serial.println("[save] RESTORED v4; migrating v5");savePet("v5-migration");return;}
    const bool v3a=readSave(V3_KEYS[0],a,sa),v3b=readSave(V3_KEYS[1],b,sb);
    if(v3a||v3b){bool takeB=v3b&&(!v3a||newerSave(sb,sa));pet=takeB?b:a;saveGeneration=takeB?sb:sa;dirty=true;Serial.println("[save] RESTORED v3; migrating to combined v4");savePet("v4-migration");return;}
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
    display.drawFrame(5,12,25,21);display.drawVLine(17,12,21);display.drawHLine(5,22,25);
    if(night){display.drawDisc(23,17,3);display.setDrawColor(0);display.drawDisc(25,16,3);display.setDrawColor(1);display.drawPixel(10,17);}
    else{display.drawCircle(23,17,3);display.drawLine(9,28,14,24);display.drawLine(14,24,17,28);}
    display.drawHLine(0,53,128);
    display.drawFrame(9,45,9,8);display.drawVLine(13,35,10);display.drawLine(13,40,8,36);display.drawLine(13,39,18,34);
    display.drawRFrame(101,43,25,10,2);display.drawRFrame(103,39,9,5,2);display.drawHLine(112,46,12);
    if(work.equipped&1){display.drawHLine(103,33,13);display.drawVLine(109,34,8);display.drawLine(103,33,106,26);display.drawLine(116,33,113,26);display.drawHLine(106,26,8);}
    if(work.equipped&2){display.drawHLine(99,21,24);for(int x=101;x<121;x+=5)display.drawFrame(x,13,4,8);}
    if(work.equipped&4){display.drawCircle(8,35,2);display.drawCircle(15,33,2);display.drawPixel(8,35);display.drawPixel(15,33);}
    int x=life.position(now);
    MotionSample sample=life.sample(now);
    // Contact shadow remains on floor as the bunny arcs above it.
    if(sample.lift<0){int w=18+sample.lift;display.drawHLine(x+20-w/2,53,w);}
    drawSprite(sample.frame,x,14+sample.lift,life.facingLeft());
    display.setFont(u8g2_font_5x7_tr);
    const char* label=activityName(life.activity());int tx=128-display.getStrWidth(label);if(tx<0)tx=0;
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
    else if(reminderText[0]&&uint32_t(now-reminderAt)<8000){display.drawStr(0,63,reminderText);}
    else{String ip=WiFi.status()==WL_CONNECTED?WiFi.localIP().toString():"Wi-Fi reconnecting";display.drawStr(0,63,ip.c_str());}
}
void render(){
    display.clearBuffer(); display.setFont(u8g2_font_5x7_tr); uint32_t now=millis();
    if(setupMode&&!apReady){display.drawStr(0,10,"WI-FI AP FAILED");display.drawStr(0,24,"Retrying setup...");display.drawStr(0,38,"Check serial log");}
    else if(setupMode&&qrReady&&(manualSetupView?showQR:uint32_t(now-setupViewAt)%28000<20000)){drawSetupQR();}
    else if(setupMode){display.drawStr(0,7,"JOIN WI-FI:");display.drawStr(0,17,apName.c_str());display.drawStr(0,28,"Wi-Fi password:");display.drawStr(0,38,apPassword.c_str());display.drawStr(0,49,"Open 192.168.4.1");display.drawStr(0,60,"Web: sahoor / 1209");}
    else {drawHabitat(now);}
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
    json+="]}";server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",json);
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
    if(!ok){server.send(400,"application/json","{\"error\":\"invalid action, capacity or clock unavailable\"}");return;}
    if(work.revision!=before){dirty=true;savePet("productivity");life.setFocus(work.focusDeadline!=0,millis());if(pet.coins>coins)life.greet(millis());}
    sendWork();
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
