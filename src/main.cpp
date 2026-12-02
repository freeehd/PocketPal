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
#include "ChecklistUI.h"
#include "InteractionEvents.h"
#include "ServoDriver.h"
#include "Weather.h"
#include <esp_http_client.h>
#include "WeatherCA.h"
#include <cJSON.h>
#include <math.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include "Life.h"
#include "SpriteBlitter.h"
#include <time.h>
#ifndef POCKETPAL_I2C_SET_CLOCK
#define POCKETPAL_I2C_SET_CLOCK 1
#endif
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
#include "MotionSense.h"
#include "MotionUi.h"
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
static_assert(POCKETPAL_SERVO_PIN!=POCKETPAL_FSR_SENSE&&POCKETPAL_SERVO_PIN!=POCKETPAL_FSR_RETURN&&POCKETPAL_SERVO_PIN!=POCKETPAL_SDA&&POCKETPAL_SERVO_PIN!=POCKETPAL_SCL,"Servo pin conflict");
using namespace pocketpal;
U8G2_SH1106_128X64_NONAME_F_HW_I2C display(U8G2_R0,U8X8_PIN_NONE,POCKETPAL_SCL,POCKETPAL_SDA);
WebServer server(80);
Preferences prefs;
Pet pet;
Productivity work;
Adventure adventure;
Navigation nav;
Life life;
char reminderText[TITLE_SIZE]={};uint32_t reminderAt=0;int reminderId=-1;uint32_t lastReminderShown=0;
// Volatile context for the current focus run; it never changes the V8 save format.
int focusTaskSlot=-1;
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
MotionSense motion;
MotionSettings motionSettings;
MotionRig motionRig;
// Single source of truth for "what can motion do right now", shared by the OLED
// hints, the Settings detail line and the Safari panel so they cannot disagree.
MotionInputState motionUiState(){return motionInputState(motion.available(),motionSettings.enabled,motion.state().baselineArmed(),motion.state().navigationAllowed());}
void navigate(Gesture g,uint32_t now);
int activeSaveSlot=-1;
uint32_t saveGeneration=0;
bool saveFault=false;
bool savePet(const char* reason);
void clearPendingReminder(){
    reminderId=-1;reminderText[0]=0;
    if(prefsOK)prefs.remove("reminder-id");
}

HapticSettings hapticSettings;
struct HapticRequest {Effect effect;uint32_t at;};
QueueHandle_t hapticEvents=nullptr,hapticConfig=nullptr;
bool hapticReady=false;
uint32_t feedbackAt=0,feedbackSerial=0;
Effect feedbackEffect=Effect::Silent;
char feedbackText[32]={};
void hapticTask(void*){
    ServoDriver driver;HapticEngine engine;HapticSettings config;config.enabled=false;engine.configure(config,driver);
    for(;;){
        if(xQueueReceive(hapticConfig,&config,0)==pdTRUE){engine.configure(config,driver);}
        const uint32_t now=millis();engine.tick(now,driver);
        HapticRequest r;while(xQueueReceive(hapticEvents,&r,0)==pdTRUE){uint32_t stamp=millis();if(uint32_t(stamp-r.at)<250)engine.request(r.effect,stamp,driver);}
        engine.idle(millis(),driver);vTaskDelay(pdMS_TO_TICKS(5)>0?pdMS_TO_TICKS(5):1);
    }
}
void hapticApply(){
    if(hapticReady){xQueueReset(hapticEvents);xQueueOverwrite(hapticConfig,&hapticSettings);}
}
void hapticBegin(){
    pinMode(POCKETPAL_SERVO_PIN,OUTPUT);digitalWrite(POCKETPAL_SERVO_PIN,LOW);
    hapticEvents=xQueueCreate(4,sizeof(HapticRequest));hapticConfig=xQueueCreate(1,sizeof(HapticSettings));
    if(hapticEvents&&hapticConfig&&xTaskCreate(hapticTask,"haptic",3072,nullptr,2,nullptr)==pdPASS){hapticReady=true;hapticApply();}
    Serial.printf("[haptic] %s GPIO%d\n",hapticReady?"ready":"disabled",POCKETPAL_SERVO_PIN);
}
void loadHapticSettings(){
    uint8_t b[16]={};if(!prefsOK||prefs.getBytesLength("haptic-v1")!=sizeof(b)||prefs.getBytes("haptic-v1",b,sizeof(b))!=sizeof(b)||read32(b+12)!=saveCRC(b,12))return;
    HapticSettings s;s.enabled=b[0]&1;s.web=b[0]&2;s.ambient=b[0]&4;s.quiet=b[0]&8;s.instant=b[0]&16;s.intensity=b[1];s.profile=b[2];s.kick=b[3];s.center=get16(b+4);s.amplitude=get16(b+6);
    if(s.valid()){if(!b[8]&&s.intensity==70&&s.profile==1&&s.amplitude==350&&s.kick==20&&s.center==1500){s.intensity=100;s.profile=2;}hapticSettings=s;}
}
bool saveHapticSettings(const HapticSettings& s){
    if(!prefsOK||!s.valid())return false;
    uint8_t b[16]={},check[16];b[0]=(s.enabled?1:0)|(s.web?2:0)|(s.ambient?4:0)|(s.quiet?8:0)|(s.instant?16:0);b[1]=s.intensity;b[2]=s.profile;b[3]=s.kick;put16(b+4,s.center);put16(b+6,s.amplitude);b[8]=1;write32(b+12,saveCRC(b,12));
    return prefs.putBytes("haptic-v1",b,sizeof(b))==sizeof(b)&&prefs.getBytes("haptic-v1",check,sizeof(check))==sizeof(check)&&memcmp(b,check,sizeof(b))==0;
}
void applyMotionSettings(){
    motion.setInputEnabled(motionSettings.enabled);
    const MotionTuning tuning=motionTuning(motionSettings.sensitivity);
    motion.setTuning(tuning.enterDeg,tuning.exitDeg,tuning.settleMs);
}
// Separate versioned record. The V8 gameplay save is never touched by motion.
void loadMotionSettings(){
    uint8_t b[MOTION_PREFS_SIZE]={};MotionSettings s;
    if(!prefsOK||prefs.getBytesLength("motion-v1")!=sizeof(b)||prefs.getBytes("motion-v1",b,sizeof(b))!=sizeof(b)||!decodeMotion(b,sizeof(b),s))return;
    motionSettings=s;applyMotionSettings();
}
bool saveMotionSettings(const MotionSettings& s){
    if(!prefsOK||!s.valid())return false;
    uint8_t b[MOTION_PREFS_SIZE],check[MOTION_PREFS_SIZE];encodeMotion(s,b);
    return prefs.putBytes("motion-v1",b,sizeof(b))==sizeof(b)&&prefs.getBytes("motion-v1",check,sizeof(check))==sizeof(check)&&memcmp(b,check,sizeof(b))==0;
}
bool feedback(Effect e,FeedbackSource src=FeedbackSource::Button,const char* label=nullptr){
    if(e==Effect::Silent)return false;
    if(label){feedbackAt=millis();feedbackEffect=e;++feedbackSerial;snprintf(feedbackText,sizeof(feedbackText),"%s",label);}
    if(restarting||!hapticReady||!feedbackAllowed(hapticSettings,src,nightTime()||localHour()<0,work.focusDeadline!=0,e))return false;
    HapticRequest r{e,millis()};return xQueueSend(hapticEvents,&r,0)==pdTRUE;
}


struct WeatherLocation{int32_t lat=0,lon=0;uint32_t generation=0;bool enabled=false;};
WeatherLocation weatherLocation;WeatherData weather;
QueueHandle_t weatherJobs=nullptr,weatherResults=nullptr;
bool weatherReady=false;uint32_t weatherAttempt=0;
struct WeatherBuffer{char data[3072];size_t len=0;bool overflow=false;};
esp_err_t weatherHttp(esp_http_client_event_t* e){
    if(e->event_id==HTTP_EVENT_ON_DATA){auto* b=static_cast<WeatherBuffer*>(e->user_data);if(e->data_len<0||size_t(e->data_len)>=sizeof(b->data)-b->len){b->overflow=true;return ESP_FAIL;}memcpy(b->data+b->len,e->data,e->data_len);b->len+=e->data_len;b->data[b->len]=0;}return ESP_OK;
}
bool fetchWeather(const WeatherLocation& loc,WeatherData& out){
    char url[380];snprintf(url,sizeof(url),"https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,weather_code,is_day&hourly=precipitation_probability&forecast_hours=4&timezone=GMT&timeformat=unixtime",loc.lat/10000.0,loc.lon/10000.0);
    WeatherBuffer* b=new(std::nothrow) WeatherBuffer;if(!b)return false;
    esp_http_client_config_t cfg{};cfg.url=url;cfg.timeout_ms=7000;cfg.event_handler=weatherHttp;cfg.user_data=b;cfg.cert_pem=WEATHER_CA;cfg.disable_auto_redirect=true;
    auto client=esp_http_client_init(&cfg);bool ok=false;
    if(client){esp_err_t result=esp_http_client_perform(client);ok=result==ESP_OK&&esp_http_client_get_status_code(client)==200&&!b->overflow;esp_http_client_cleanup(client);}
    if(!ok){delete b;return false;}
    cJSON* root=cJSON_Parse(b->data);delete b;if(!root)return false;
    cJSON* current=cJSON_GetObjectItemCaseSensitive(root,"current"),*hourly=cJSON_GetObjectItemCaseSensitive(root,"hourly");
    cJSON* temp=cJSON_GetObjectItemCaseSensitive(current,"temperature_2m"),*code=cJSON_GetObjectItemCaseSensitive(current,"weather_code"),*day=cJSON_GetObjectItemCaseSensitive(current,"is_day"),*time=cJSON_GetObjectItemCaseSensitive(current,"time");
    cJSON* probs=cJSON_GetObjectItemCaseSensitive(hourly,"precipitation_probability"),*times=cJSON_GetObjectItemCaseSensitive(hourly,"time");
    ok=cJSON_IsNumber(temp)&&temp->valuedouble>=-90&&temp->valuedouble<=65&&cJSON_IsNumber(code)&&weatherKind(code->valueint)!=WeatherKind::Unknown&&cJSON_IsNumber(day)&&cJSON_IsNumber(time);
    if(ok){out.temp=int16_t(lround(temp->valuedouble));out.code=uint8_t(code->valueint);out.day=day->valueint!=0;out.generation=loc.generation;out.fetched=utcNow();
        // Open-Meteo probability is for the preceding hour: choose the first hourly boundary after current time.
        for(int i=0;i<cJSON_GetArraySize(times);i++){auto* at=cJSON_GetArrayItem(times,i);auto* pr=cJSON_GetArrayItem(probs,i);if(cJSON_IsNumber(at)&&at->valuedouble>time->valuedouble&&cJSON_IsNumber(pr)&&pr->valueint>=0&&pr->valueint<=100){out.rain=uint8_t(pr->valueint);break;}}
    }
    cJSON_Delete(root);return ok&&out.fetched;
}
void weatherTask(void*){WeatherLocation loc;for(;;){if(xQueueReceive(weatherJobs,&loc,portMAX_DELAY)==pdTRUE){WeatherData d;d.generation=loc.generation;if(loc.enabled&&fetchWeather(loc,d))xQueueOverwrite(weatherResults,&d);else {d.fetched=0;xQueueOverwrite(weatherResults,&d);}}}}
void weatherBegin(){
    weatherLocation.enabled=prefsOK&&prefs.getBool("weather-on",false);weatherLocation.lat=prefsOK?prefs.getInt("weather-lat",0):0;weatherLocation.lon=prefsOK?prefs.getInt("weather-lon",0):0;weatherLocation.generation=1;
    if(weatherLocation.lat<-900000||weatherLocation.lat>900000||weatherLocation.lon<-1800000||weatherLocation.lon>1800000)weatherLocation.enabled=false;
    weatherJobs=xQueueCreate(1,sizeof(WeatherLocation));weatherResults=xQueueCreate(1,sizeof(WeatherData));if(weatherJobs&&weatherResults&&xTaskCreate(weatherTask,"weather",6144,nullptr,1,nullptr)==pdPASS)weatherReady=true;
}
void tickWeather(){
    if(!weatherReady)return;WeatherData d;if(xQueueReceive(weatherResults,&d,0)==pdTRUE&&d.generation==weatherLocation.generation&&d.fetched)weather=d;
    if(!weatherLocation.enabled||setupMode||WiFi.status()!=WL_CONNECTED||!utcNow())return;
    uint32_t now=millis();uint32_t interval=weather.fresh(utcNow())?900000u:120000u;
    if(!weatherAttempt||uint32_t(now-weatherAttempt)>=interval){weatherAttempt=now?now:1;xQueueOverwrite(weatherJobs,&weatherLocation);}
}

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
bool applyAction(Action action,uint32_t now,FeedbackSource source=FeedbackSource::Button){
    if(acted&&uint32_t(now-lastAction)<900){feedback(Effect::Error,source);return false;}
    acted=true;lastAction=now;Pet previous=pet;pet.act(action);reaction=action;reactionAt=now;reacting=true;life.react(action,now);
    if(!samePet(previous,pet))dirty=true;
    bool saved=!dirty||savePet("interaction");feedback(saved?careEffect(action):Effect::Error,source,saved?nullptr:"Save pending");
    return true;
}
void pollFSR(uint32_t now){
    bool was=fsr.pressing();Gesture g=fsr.update(digitalRead(POCKETPAL_FSR_SENSE)==LOW,now);
    if(!setupMode&&hapticSettings.instant&&!was&&fsr.pressing())feedback(Effect::Tick);
    if(g==Gesture::None)return;
    if(setupMode){
        nav.enter(Page::Home,now);
        if(apReady&&qrReady){
            if(!manualSetupView)showQR=uint32_t(now-setupViewAt)%28000<20000;
            showQR=!showQR;manualSetupView=true;feedback(Effect::Click);
        }
        Serial.println("[fsr] Setup screen tap");
    }else navigate(g,now);
}
// Legacy ABI is kept only for importing the original preview save.
struct LegacySave { uint32_t magic; uint8_t happiness,energy,fullness,bond; uint32_t xp,coins,ageMinutes; };
static_assert(sizeof(LegacySave)==20,"legacy layout");
const char* const SAVE_KEYS[]={"pet-v8-a","pet-v8-b"};
const char* const V7_KEYS[]={"pet-v7-a","pet-v7-b"};
const char* const V6_KEYS[]={"pet-v6-a","pet-v6-b"};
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
    if((n!=sizeof(b)&&n!=V7_GAME_SIZE&&n!=V6_GAME_SIZE&&n!=WORLD_SAVE_SIZE&&n!=V4_WORLD_SIZE)||prefs.getBytes(key,b,n)!=n||!decodeGame(b,n,p,w,a,seq)){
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
    const bool v7a=readWorld(V7_KEYS[0],a,wa,aa,sa),v7b=readWorld(V7_KEYS[1],b,wb,ab,sb);
    if(v7a||v7b){bool takeB=v7b&&(!v7a||newerSave(sb,sa));pet=takeB?b:a;work=takeB?wb:wa;adventure=takeB?ab:aa;saveGeneration=takeB?sb:sa;dirty=true;savePet("v8-migration");return;}
    const bool v6a=readWorld(V6_KEYS[0],a,wa,aa,sa),v6b=readWorld(V6_KEYS[1],b,wb,ab,sb);
    if(v6a||v6b){bool takeB=v6b&&(!v6a||newerSave(sb,sa));pet=takeB?b:a;work=takeB?wb:wa;adventure=takeB?ab:aa;saveGeneration=takeB?sb:sa;dirty=true;savePet("v8-migration");return;}
    const bool v5a=readWorld(V5_KEYS[0],a,wa,aa,sa),v5b=readWorld(V5_KEYS[1],b,wb,ab,sb);
    if(v5a||v5b){bool takeB=v5b&&(!v5a||newerSave(sb,sa));pet=takeB?b:a;work=takeB?wb:wa;adventure=takeB?ab:aa;saveGeneration=takeB?sb:sa;dirty=true;savePet("v8-migration");return;}
    const bool v4a=readWorld(V4_KEYS[0],a,wa,aa,sa),v4b=readWorld(V4_KEYS[1],b,wb,ab,sb);
    if(v4a||v4b){bool takeB=v4b&&(!v4a||newerSave(sb,sa));pet=takeB?b:a;work=takeB?wb:wa;adventure=takeB?ab:aa;saveGeneration=takeB?sb:sa;dirty=true;Serial.println("[save] RESTORED v4; migrating v5");savePet("v8-migration");return;}
    const bool v3a=readSave(V3_KEYS[0],a,sa),v3b=readSave(V3_KEYS[1],b,sb);
    if(v3a||v3b){bool takeB=v3b&&(!v3a||newerSave(sb,sa));pet=takeB?b:a;saveGeneration=takeB?sb:sa;dirty=true;Serial.println("[save] RESTORED v3; migrating to combined v4");savePet("v8-migration");return;}
    const bool oldA=readSave(V2_KEYS[0],a,sa),oldB=readSave(V2_KEYS[1],b,sb);
    if(oldA||oldB){bool takeB=oldB&&(!oldA||newerSave(sb,sa));pet=takeB?b:a;saveGeneration=takeB?sb:sa;dirty=true;Serial.println("[save] RESTORED v2; migrating without deleting original");savePet("v8-migration");return;}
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
void rightText(int x,int y,const char* str);
void drawFocusHome(uint32_t now){
    display.setFont(u8g2_font_5x7_tr);display.drawStr(2,7,"Focus together");
    uint32_t u=utcNow(),r=u&&work.focusDeadline>u?work.focusDeadline-u:0,total=work.focusMinutes*60;
    char t[16];snprintf(t,sizeof(t),"%02lu:%02lu",(unsigned long)(r/60),(unsigned long)(r%60));
    display.setFont(u8g2_font_10x20_tr);display.drawStr(2,33,u?t:"--:--");
    display.setFont(u8g2_font_5x7_tr);display.drawStr(2,44,u?"Reading":"Syncing time");
    display.drawFrame(2,48,73,5);if(u&&total>r)display.drawBox(3,49,unsigned(71ULL*(total-r)/total),3);
    drawSprite(life.frame(now),86,13+life.sample(now).lift,life.facingLeft());
    display.drawHLine(0,55,128);display.drawStr(2,63,"Hold: controls");rightText(126,63,"2 Menu");
}
void weatherIcon(int x,int y,WeatherKind kind,bool day){
    if(kind==WeatherKind::Clear){if(day){display.drawCircle(x+4,y+4,2);display.drawPixel(x+4,y);display.drawPixel(x+4,y+8);display.drawPixel(x,y+4);display.drawPixel(x+8,y+4);}else{display.drawDisc(x+4,y+4,3);display.setDrawColor(0);display.drawDisc(x+6,y+2,3);display.setDrawColor(1);}return;}
    if(kind==WeatherKind::Fog){for(int i=1;i<8;i+=3)display.drawHLine(x,y+i,9);return;}
    display.drawCircle(x+3,y+3,2);display.drawCircle(x+6,y+4,2);display.drawHLine(x+1,y+6,7);
    if(kind==WeatherKind::Rain){display.drawLine(x+2,y+7,x+1,y+8);display.drawLine(x+5,y+7,x+4,y+8);display.drawLine(x+8,y+7,x+7,y+8);}
    else if(kind==WeatherKind::Storm){display.drawLine(x+5,y+5,x+3,y+7);display.drawHLine(x+3,y+7,4);display.drawLine(x+6,y+7,x+4,y+9);}
    else if(kind==WeatherKind::Snow){display.drawPixel(x+1,y+8);display.drawPixel(x+4,y+7);display.drawPixel(x+7,y+8);}
}
void drawHomeHeader(uint32_t utc){
    const uint32_t now=millis();
    char clock[8]="--:--";if(utc&&pet.zoneSet){unsigned min=unsigned((int64_t(utc)/60+pet.utcOffset+1440)%1440);snprintf(clock,sizeof(clock),"%02u:%02u",min/60,min%60);}
    display.setFont(u8g2_font_5x7_tr);int tx=128-display.getStrWidth(clock);display.drawStr(tx,7,clock);int left=tx-3;
    if(weatherLocation.enabled){char wx[20];if(weather.fresh(utc)){WeatherKind kind=weatherKind(weather.code);bool wet=kind==WeatherKind::Rain||kind==WeatherKind::Storm;
        if(wet&&weather.rain<=100)snprintf(wx,sizeof(wx),"%u%%",unsigned(weather.rain));else snprintf(wx,sizeof(wx),"%dC",int(weather.temp));
        left-=display.getStrWidth(wx);display.drawStr(left,7,wx);left-=11;weatherIcon(left,0,kind,weather.day);
    }else{left-=15;display.drawStr(left,7,"--");}}
    if(WiFi.status()==WL_CONNECTED&&left>6){left-=6;display.drawPixel(left+2,3);display.drawHLine(left,5,5);}
    // Kinetic 2D horizon capsule shows centring scan, live tilt, dwell pull and lift pips.
    const MotionInputState mst=motionUiState();
    if((mst==MotionInputState::Ready||mst==MotionInputState::Arming)&&left>16){
        left-=16;const MotionCore& mc=motion.state();const int mid=left+7;
        const bool flash=mst==MotionInputState::Ready&&motionRig.rippleActive(now,200);
        if(flash){display.drawRBox(left,1,15,7,2);display.setDrawColor(0);}
        else display.drawRFrame(left,1,15,7,2);
        if(mst==MotionInputState::Arming){
            int scan=left+2+int((now/90)%11);
            display.drawPixel(mid,4);display.drawVLine(scan,2,5);
        }else{
            display.drawPixel(mid,1);display.drawPixel(mid,7);
            int mx=motionSliderX(motionRig.roll(),mid,5,28.0f);
            int my=4-(motionRig.pitch()>8.0f?1:(motionRig.pitch()<-8.0f?-1:0));
            if(fabsf(mc.rollAngle())>=mc.enterThreshold()&&!mc.navigationAxisLocked()){
                int x0=mx<mid?mx:mid,w=(mx<mid?mid-mx:mx-mid)+1;
                display.drawHLine(x0,4,w);
            }
            if(mc.navigationAxisLocked())display.drawFrame(mx-1,2,3,5);
            else display.drawBox(mx-1,my-1,3,3);
            if(mc.isLifted()){display.drawPixel(left,0);display.drawPixel(left+14,0);}
        }
        display.setDrawColor(1);
    }
    char name[17];snprintf(name,sizeof(name),"%s",pet.name);while(name[0]&&display.getStrWidth(name)>left-2)name[strlen(name)-1]=0;display.drawStr(0,7,name);
}

void drawBurrowHeart(int x,int y){
    display.drawBox(x,y,2,2);
    display.drawBox(x+4,y,2,2);
    display.drawHLine(x-1,y+2,8);
    display.drawHLine(x,y+4,6);
    display.drawHLine(x+1,y+6,4);
}
void drawBurrowSparkle(int x,int y){
    display.drawVLine(x,y-2,5);
    display.drawHLine(x-2,y,5);
    display.drawPixel(x-1,y-1);
    display.drawPixel(x+1,y+1);
}
void drawBurrow(uint32_t now,bool night){
    const uint8_t phase=uint8_t((now/420)%4);
    const int baseSway=phase==1?1:phase==3?-1:0;
    int sway=baseSway+motionRig.swayPx();
    if(sway<-3)sway=-3;
    if(sway>3)sway=3;
    const int skyDx=motionRig.skyDx(),skyDy=motionRig.skyDy(),roomDx=motionRig.roomDx();
    const bool twinkle=(now/320)%3!=0;

    // Warm little wall, a tiny repeating wallpaper motif and a planked floor.
    display.drawHLine(0,9,128);
    for(int px=40;px<93;px+=13){display.drawPixel(px+roomDx,12);display.drawPixel(px+1+roomDx,13);}
    display.drawHLine(0,50,128);
    for(int px=24;px<128;px+=25)display.drawVLine(px,51,3);
    display.drawHLine(0,54,128);
    display.drawRFrame(28,48,72,6,2);
    display.drawHLine(34,49,7);display.drawHLine(87,49,7);
    drawBurrowHeart(36,47);drawBurrowHeart(87,47);

    // Window: inverse 2.5D sky parallax framed behind mullions and curtains.
    display.drawRFrame(3,11,33,28,3);
    display.drawRFrame(6,14,27,22,2);
    if(night){
        display.drawDisc(25+skyDx,19+skyDy,3);
        display.setDrawColor(0);display.drawDisc(27+skyDx,17+skyDy,3);display.setDrawColor(1);
        display.drawPixel(11+skyDx,19+skyDy);display.drawPixel(14+skyDx,22+skyDy);display.drawPixel(28+skyDx,29+skyDy);
        if(twinkle)drawBurrowSparkle(12+skyDx,27+skyDy);
    }else{
        display.drawCircle(25+skyDx,19+skyDy,3);
        display.drawPixel(25+skyDx,15+skyDy);display.drawPixel(25+skyDx,23+skyDy);
        display.drawPixel(21+skyDx,19+skyDy);display.drawPixel(29+skyDx,19+skyDy);
        display.drawLine(8,31+skyDy,14+skyDx/2,27+skyDy);display.drawLine(14+skyDx/2,27+skyDy,20,31+skyDy);
        display.drawLine(20,31+skyDy,25+skyDx/2,28+skyDy);display.drawLine(25+skyDx/2,28+skyDy,31,31+skyDy);
        display.drawHLine(8,32,23);
        display.drawHLine(10+skyDx,20+skyDy,5);display.drawPixel(12+skyDx,19+skyDy);display.drawPixel(15+skyDx,20+skyDy);
    }
    display.drawVLine(19,15,20);display.drawHLine(7,25,25);
    display.drawLine(4,12,9,19);display.drawLine(34,12,29,19);
    display.drawVLine(6,19,12);display.drawVLine(32,19,12);

    // Framed keepsake shifts with room parallax; potted plant swings on damped pendulum.
    display.drawRFrame(103+roomDx,11,22,18,2);
    drawBurrowHeart(111+roomDx,17);
    display.drawHLine(108+roomDx,25,12);
    display.drawLine(14,44,14+sway,36);
    display.drawLine(14+sway,40,9+sway,35);
    display.drawLine(14+sway,39,20+sway,34);
    display.drawDisc(9+sway,35,2);display.drawDisc(20+sway,34,2);
    display.drawPixel(15+sway,32);
    display.drawRFrame(7,44,15,9,2);display.drawHLine(9,46,11);

    // A soft bed and a little carrot toy beside the rug.
    display.drawRFrame(101,40,26,13,3);
    display.drawRFrame(103,42,22,7,2);
    display.drawRFrame(104,42,8,4,2);
    display.drawHLine(115,46,8);
    const int toyBob=phase==0?1:0;
    display.drawLine(91,47-toyBob,93,44-toyBob);display.drawLine(93,44-toyBob,95,47-toyBob);
    display.drawPixel(92,43-toyBob);display.drawPixel(94,43-toyBob);

    // Keep the existing unlocks and crafted decorations in their original slots.
    if(work.equipped&1){
        display.drawVLine(95,35,8);display.drawHLine(91,43,10);
        display.drawTriangle(90,35,101,35,95,26);display.drawHLine(93,35,5);
    }
    if(work.equipped&2){
        display.drawHLine(99,13,26);display.drawHLine(99,31,26);
        display.drawVLine(100,14,17);display.drawVLine(124,14,17);
        for(int bx=102;bx<121;bx+=5)display.drawFrame(bx,18,4,12);
    }
    if(work.equipped&4){
        display.drawCircle(16+sway,35,2);display.drawCircle(8+sway,38,2);
        display.drawPixel(13+sway,32);
    }
    if(adventure.placed&1){
        display.drawCircle(40+roomDx,17,5);display.drawPixel(40+roomDx,12);
        drawBurrowHeart(37+roomDx,15);
    }
    if(adventure.placed&2){
        display.drawHLine(22,43,12);display.drawHLine(23,45,10);
        display.drawVLine(24,46,6);display.drawVLine(31,46,6);
    }
    if(adventure.placed&4){
        display.drawHLine(87,11,11);
        display.drawLine(89,12,89+sway,18);display.drawLine(94,12,94+sway,20);display.drawLine(98,12,98+sway/2,17);
        display.drawCircle(89+sway,20,1);
    }
    if(twinkle){drawBurrowSparkle(40+skyDx,34);drawBurrowSparkle(91-skyDx,31);}
}
unsigned todayTaskCount();
unsigned todayTaskDone();
unsigned todayHabitCount();
unsigned todayHabitDone();
unsigned todayWorkTotal();
unsigned todayWorkDone();
void fitText(int x,int y,int width,const char* text);
void rightText(int x,int y,const char* str);
void drawProductivityFooter(uint32_t now,bool away){
    // Keep the rabbit and room visible: productivity lives in a quiet two-line
    // footer rather than a modal overlay across the companion.
    display.drawHLine(0,54,128);
    if(reminderId>=0&&!work.focusDeadline){
        display.drawStr(2,62,"Due:");
        char title[25];snprintf(title,sizeof(title),"%.20s",reminderText);
        fitText(28,62,80,title);
        display.drawStr(111,62,"2x");
        return;
    }
    if(work.focusDeadline){
        uint32_t t=utcNow(),remain=t&&work.focusDeadline>t?work.focusDeadline-t:0;
        char timer[26];if(!t)snprintf(timer,sizeof(timer),"Focus syncing time");else snprintf(timer,sizeof(timer),"Focus %02lu:%02lu",(unsigned long)(remain/60),(unsigned long)(remain%60));
        display.drawStr(2,62,timer);return;
    }
    if(work.focusPaused){fitText(2,62,124,"Focus paused - hold");return;}
    if(adventure.ready(utcNow())){display.drawStr(2,62,"Loot ready!  2x menu");return;}
    if(away){
        uint32_t u=utcNow();char trip[26];
        if(u&&adventure.deadline>u)snprintf(trip,sizeof(trip),"Trip %lu min left",(unsigned long)((adventure.deadline-u+59)/60));
        else snprintf(trip,sizeof(trip),"Trip: returning");
        display.drawStr(2,62,trip);return;
    }
    const unsigned due=todayWorkTotal(),done=todayWorkDone();
    const unsigned percent=due?(done>=due?100u:done*100u/due):100u;
    display.drawFrame(2,56,34,3);if(percent)display.drawBox(3,57,percent?unsigned(32u*percent/100u):0,1);
    char line[27];bool found=false;
    for(unsigned i=0;i<WORK_SLOTS;i++)if(work.tasks[i].title[0]&&!work.tasks[i].done){
        snprintf(line,sizeof(line),"Next: %.21s",work.tasks[i].title);found=true;break;
    }
    if(!found)for(unsigned i=0;i<WORK_SLOTS;i++)if(work.day&&work.habits[i].title[0]&&scheduled(work.habits[i],work.day)&&work.habits[i].progress<work.habits[i].target){
        snprintf(line,sizeof(line),"Habit: %.20s",work.habits[i].title);found=true;break;
    }
    // The idle line teaches the one affordance a new user needs: double tap opens
    // the menu. Static, not a rotating tutorial.
    if(!found)snprintf(line,sizeof(line),due?"All done today!":motionUiState()==MotionInputState::Ready?"Tilt / 2x opens menu":"2x opens the menu");
    fitText(42,62,84,line);
    char count[8];snprintf(count,sizeof(count),"%u/%u",done,due);rightText(126,52,count);
}
void drawHabitat(uint32_t now){
    const bool night=nightTime();
    const bool away=adventure.active()&&!adventure.ready(utcNow())&&!work.focusDeadline;
    if(work.focusDeadline){
        drawFocusHome(now);
        return;
    }
    if(away){
        display.drawHLine(0,53,128);
        if(adventure.destination==0){for(int x=5;x<128;x+=19){display.drawVLine(x,43,10);display.drawCircle(x,40,3);display.drawPixel(x,39);}}
        else if(adventure.destination==1){for(int x=8;x<128;x+=28){display.drawTriangle(x-7,36,x,14,x+7,36);display.drawVLine(x,36,17);}}
        else{display.drawCircle(112,17,6);for(int y=36;y<53;y+=5)for(int x=2+(y%3)*5;x<126;x+=21)display.drawHLine(x,y,10);}
    }else drawBurrow(now,night);
    int x=life.position(now);
    MotionSample sample=life.sample(now);
    // Contact shadow remains on floor as the bunny arcs above it.
    if(sample.lift<0){int w=18+sample.lift;display.drawHLine(x+20-w/2,53,w);}
    drawSprite(sample.frame,x,14+sample.lift,life.facingLeft());
    drawHomeHeader(utcNow());
    if(life.animation()==Clip::Sleep||life.animation()==Clip::Dream||life.animation()==Clip::SleepSigh){uint32_t t=life.phase(now);int dy=int(t/550);display.drawStr(x+29,22-dy,"z");display.drawStr(x+35,16-dy,"Z");}
    if(life.activity()==Activity::Cuddle){int h=x+30;display.drawBox(h,12,2,2);display.drawBox(h+3,12,2,2);display.drawBox(h,14,5,1);display.drawBox(h+1,15,3,1);display.drawPixel(h+2,16);}
    if(life.activity()==Activity::Curious)display.drawStr(x+35,15,"?");
    const MotionCore& mc=motion.state();
    if(motionRig.rippleActive(now,420)){
        const MotionEvent ev=motionRig.lastEvent();
        if(ev==MotionEvent::Tap||ev==MotionEvent::DoubleTap||ev==MotionEvent::Pickup||ev==MotionEvent::Shake){
            const int r=motionRig.rippleRadius(now,14,420),cx=x+20,cy=28,diag=(r*7)/10;
            display.drawPixel(cx-r,cy);display.drawPixel(cx+r,cy);display.drawPixel(cx,cy-r/2-2);
            display.drawPixel(cx-diag,cy-diag/2);display.drawPixel(cx+diag,cy-diag/2);
        }
    }
    if(motion.available()&&motionSettings.enabled&&mc.isFlipped()){
        display.setDrawColor(0);display.drawBox(38,11,52,9);
        display.setDrawColor(1);display.drawRFrame(38,11,52,9,2);
        display.drawStr(42,18,"zZ Resting");
    }else if(motionUiState()==MotionInputState::Ready&&!mc.navigationAxisLocked()){
        const unsigned tension=motionTensionPercent(mc.rollAngle(),mc.pitchAngle(),mc.enterThreshold());
        const MotionDominantDir dir=motionDominantDir(mc.rollAngle(),mc.pitchAngle(),mc.enterThreshold()*0.48f);
        if(dir!=MotionDominantDir::None&&tension>=48){
            const bool hot=fabsf(mc.rollAngle())>=mc.enterThreshold()||fabsf(mc.pitchAngle())>=mc.enterThreshold();
            const unsigned dwell=hot?motionHoldPercent(mc.stillFor(now),mc.settleWindow()):0u;
            int slide=6+int((tension-48u)*34u/52u);
            if(slide>40)slide=40;
            if(dir==MotionDominantDir::Right){
                int px=128-slide;
                display.setDrawColor(0);display.drawBox(px,24,slide,13);
                display.setDrawColor(1);display.drawRFrame(px,24,slide+3,13,2);
                if(dwell){int h=int(9u*dwell/100u);if(h)display.drawBox(px+2,35-h,2,h);}
                fitText(px+5,33,slide-5,"Focus>");
            }else if(dir==MotionDominantDir::Left){
                display.setDrawColor(0);display.drawBox(0,24,slide,13);
                display.setDrawColor(1);display.drawRFrame(-3,24,slide+3,13,2);
                if(dwell){int h=int(9u*dwell/100u);if(h)display.drawBox(slide-4,35-h,2,h);}
                fitText(2,33,slide-6,"<Tasks");
            }else if(dir==MotionDominantDir::Forward){
                int h=5+int((tension-48u)*6u/52u);
                if(h>11)h=11;
                display.setDrawColor(0);display.drawBox(39,9,50,h);
                display.setDrawColor(1);display.drawRFrame(39,7,50,h+2,2);
                if(dwell){int w=int(44u*dwell/100u);if(w)display.drawHLine(42,8+h,w);}
                if(h>=9)display.drawStr(45,17,reminderId>=0?"v Due!":"v Today");
            }
        }
    }
    drawProductivityFooter(now,away);
}
void drawNavigation(uint32_t now);
void render(){
    display.clearBuffer(); display.setFont(u8g2_font_5x7_tr); uint32_t now=millis();
    motionRig.tick(motionUiState(),motion.state(),now);
    if(setupMode&&!apReady){display.drawStr(0,10,"WI-FI AP FAILED");display.drawStr(0,24,"Retrying setup...");display.drawStr(0,38,"Check serial log");}
    else if(setupMode&&qrReady&&(manualSetupView?showQR:uint32_t(now-setupViewAt)%28000<20000)){drawSetupQR();}
    else if(setupMode){display.drawStr(0,7,"JOIN WI-FI:");display.drawStr(0,17,apName.c_str());display.drawStr(0,28,"Wi-Fi password:");display.drawStr(0,38,apPassword.c_str());display.drawStr(0,49,"Open 192.168.4.1");display.drawStr(0,60,"Web: sahoor / 1209");}
    else if(nav.page!=Page::Home){drawNavigation(now);}
    else {drawHabitat(now);
        if(!work.focusDeadline&&feedbackText[0]&&uint32_t(now-feedbackAt)<1800){
            if((feedbackEffect==Effect::Celebrate||feedbackEffect==Effect::FocusDone||feedbackEffect==Effect::Knock)&&uint32_t(now-feedbackAt)<650){unsigned dt=now-feedbackAt;int spread=4+int(uiEase(dt,500,12));for(int i=0;i<3;i++){int xx=64+(i-1)*spread*2,yy=12+int((dt/90+i*3)%7);display.drawHLine(xx-1,yy,3);display.drawVLine(xx,yy-1,3);}}display.setDrawColor(1);display.drawBox(0,55,128,9);display.setDrawColor(0);char label[26];snprintf(label,sizeof(label),"%.24s",feedbackText);display.drawStr(2,63,label);display.setDrawColor(1);unsigned w=uiEase(now-feedbackAt,180,128);display.drawHLine(0,54,w);}
        if(fsr.pressing()){unsigned w=unsigned(fsr.holdElapsed(now)*128/GestureInput::HoldTime);display.drawHLine(0,8,w>128?128:w);}
    }
    flushDisplay();
}
bool auth(bool mutation=false){
    if(!server.authenticate(WEB_USER,WEB_PASSWORD)){server.requestAuthentication();return false;}
    if(mutation&&server.header("X-PocketPal")!="1"){server.send(403,"application/json","{\"error\":\"header required\"}");return false;}return true;
}
void sendState(){
    char json[1100];uint32_t now=millis();
    snprintf(json,sizeof(json),"{\"happiness\":%u,\"energy\":%u,\"fullness\":%u,\"bond\":%u,\"mood\":\"%s\",\"ageMinutes\":%lu,\"saveStatus\":\"%s\",\"saveGeneration\":%lu,\"name\":\"%s\",\"xp\":%lu,\"stage\":\"%s\",\"personality\":\"%s\",\"activity\":\"%s\",\"clip\":%u,\"animationSerial\":%lu,\"phaseMs\":%lu,\"frame\":%u,\"x\":%d,\"from\":%d,\"to\":%d,\"lift\":%d,\"flip\":%s,\"night\":%s,\"hour\":%d,\"zoneSet\":%s,\"presence\":\"%s\",\"feedbackSerial\":%lu,\"feedback\":\"%s\",\"feedbackEffect\":%u}",unsigned(pet.happiness),unsigned(pet.energy),unsigned(pet.fullness),unsigned(pet.bond),moodName(pet.mood()),(unsigned long)pet.ageMinutes,(!prefsOK||saveFault)?"error":dirty?"pending":"saved",(unsigned long)saveGeneration,pet.name,(unsigned long)pet.xp,growthStage(pet),personality(pet),activityName(life.activity()),unsigned(life.animation()),(unsigned long)life.animationSerial(),(unsigned long)life.phase(now),unsigned(life.frame(now)),life.position(now),life.moveFrom(),life.moveTo(),int(life.sample(now).lift),life.facingLeft()?"true":"false",nightTime()?"true":"false",localHour(),pet.zoneSet?"true":"false",presence,(unsigned long)feedbackSerial,feedbackText,unsigned(feedbackEffect));
    server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",json);
}
void tickWork(){
    const uint32_t d=localDay();
    bool changed=work.roll(d);if(changed)for(unsigned i=0;i<WORK_SLOTS;i++)adventure.reminders.clearHabit(i);
    const bool finished=work.finishFocus(utcNow(),d,pet);
    if(finished)focusTaskSlot=-1;
    if(work.focusPaused)life.setFocusPaused(true,millis());else life.setFocus(work.focusDeadline!=0,millis());
    if(finished){changed=true;life.focusComplete(millis());}
    uint32_t now=millis(),utc=utcNow();bool reminderFired=false;
    // Restore the visible reminder from a separate preference key. V8 remains unchanged.
    if(reminderId<0&&d&&prefsOK&&prefs.isKey("reminder-id")){
        int stored=prefs.getInt("reminder-id",-1);
        if(stored>=0&&stored<int(2*WORK_SLOTS)&&adventure.reminders.pending(work,stored>=int(WORK_SLOTS),unsigned(stored)%WORK_SLOTS,d)){
            reminderId=stored;
            std::strncpy(reminderText,stored>=int(WORK_SLOTS)?work.habits[stored-WORK_SLOTS].title:work.tasks[stored].title,TITLE_SIZE);
            reminderText[TITLE_SIZE-1]=0;reminderAt=now;lastReminderShown=now?now:1;life.reminderDue(now);
        }else prefs.remove("reminder-id");
    }
    // Keep a due reminder queued until the user opens, snoozes or dismisses it.
    // Navigation away from Home must not discard it; active focus defers delivery.
    if(reminderId>=0&&(!adventure.reminders.pending(work,reminderId>=int(WORK_SLOTS),unsigned(reminderId)%WORK_SLOTS,d)||strcmp(reminderText,reminderId>=int(WORK_SLOTS)?work.habits[reminderId-WORK_SLOTS].title:work.tasks[reminderId].title))){
        clearPendingReminder();
    }
    if(!setupMode&&!finished&&!work.focusDeadline&&utc&&pet.zoneSet&&reminderId<0&&(!lastReminderShown||uint32_t(now-lastReminderShown)>=60000)){
        unsigned minute=unsigned((int64_t(utc)/60+pet.utcOffset)%1440);
        int i=adventure.reminders.next(work,d,minute,utc);
        if(i>=0){reminderId=i;lastReminderShown=now?now:1;std::strncpy(reminderText,i>=int(WORK_SLOTS)?work.habits[i-WORK_SLOTS].title:work.tasks[i].title,TITLE_SIZE);reminderText[TITLE_SIZE-1]=0;reminderAt=now;if(prefsOK)prefs.putInt("reminder-id",i);work.changed();changed=true;reminderFired=true;Serial.printf("[reminder] %s\n",reminderText);}
    }
    if(changed){dirty=true;bool saved=savePet("productivity-clock");if(finished)feedback(saved?Effect::FocusDone:Effect::Error,FeedbackSource::Ambient,saved?"Focus complete!":"Focus save pending");else if(reminderFired&&saved){life.reminderDue(millis());feedback(Effect::Reminder,FeedbackSource::Ambient,reminderText);}}
    static bool clockSeen=false;static uint32_t tripSeen=0,fishSeen=0,plotSeen[PLOTS]={};
    if(utc){if(clockSeen&&!setupMode){if(adventure.deadline&&utc>=adventure.deadline&&tripSeen!=adventure.deadline)feedback(Effect::Depart,FeedbackSource::Ambient,"Rabbit is back!");if(adventure.fishingDeadline&&utc>=adventure.fishingDeadline&&fishSeen!=adventure.fishingDeadline)feedback(Effect::Bite,FeedbackSource::Ambient,"A fish is biting!");for(unsigned i=0;i<PLOTS;i++)if(adventure.plots[i].deadline&&utc>=adventure.plots[i].deadline&&plotSeen[i]!=adventure.plots[i].deadline)feedback(Effect::Reminder,FeedbackSource::Ambient,"Carrots ready!");}
    tripSeen=adventure.deadline&&utc>=adventure.deadline?adventure.deadline:0;fishSeen=adventure.fishingDeadline&&utc>=adventure.fishingDeadline?adventure.fishingDeadline:0;for(unsigned i=0;i<PLOTS;i++)plotSeen[i]=adventure.plots[i].deadline&&utc>=adventure.plots[i].deadline?adventure.plots[i].deadline:0;clockSeen=true;}
}
// The same operations serve OLED and Safari. Each mutation increments the shared revision.
bool worldAction(const String& op,unsigned i,uint32_t day){
    const uint32_t u=utcNow();bool ok=false;
    if(op=="craft")ok=adventure.craft(i);
    else if(op=="craftToggle")ok=adventure.toggleCraft(i);
    else if(op=="carrotFeed")ok=adventure.feedCarrot(pet);
    else if(op=="gameReset")ok=adventure.resetGame();
    else if(work.today(day)){
        if(op=="plant")ok=adventure.plant(i,u);
        else if(op=="water")ok=adventure.water(i,u);
        else if(op=="harvest")ok=adventure.harvest(i,u,pet);
        else if(op=="cast")ok=adventure.cast(u,esp_random());
        else if(op=="reel")ok=adventure.reel(u,pet);
        else if(op=="gameStart")ok=adventure.startGame(day,esp_random());
        else if(op=="gameRecall")ok=adventure.recall();
        else if(op=="gameGuess")ok=adventure.guess(i,day,pet);
    }
    if(ok)work.changed();
    return ok;
}

void sendWork(){
    tickWork();
    String json; if(!json.reserve(4900)){server.send(503,"application/json","{\"error\":\"memory\"}");return;}
    char b[256];
    json="{\"revision\":"+String(work.revision)+",\"day\":"+String(work.day)+",\"clockReady\":"+(work.today(localDay())?"true":"false")+",\"utc\":"+String(utcNow())+",\"coins\":"+String(pet.coins)+",\"xp\":"+String(pet.xp);
    json+=",\"focusDeadline\":"+String(work.focusDeadline)+",\"focusMinutes\":"+String(work.focusMinutes)+",\"due\":"+String(work.due())+",\"done\":"+String(work.done())+",\"claimed\":"+(work.questClaimed?"true":"false")+",\"saveStatus\":\""+String((!prefsOK||saveFault)?"error":dirty?"pending":"saved")+"\"";
    json+=",\"paused\":"+String(work.focusPaused)+",\"focusTaskSlot\":"+String(focusTaskSlot)+",\"weeklyDays\":"+String(work.weeklyDays)+",\"weeklyClaimed\":"+(work.weeklyClaimed?"true":"false")+",\"owned\":"+String(work.owned)+",\"equipped\":"+String(work.equipped)+",\"reminder\":\""+String(!work.focusDeadline&&reminderText[0]?reminderText:"")+"\",\"habits\":[";
    bool first=true;
    for(unsigned i=0;i<WORK_SLOTS;i++){const Habit& h=work.habits[i];if(!h.title[0])continue;
        if(!first)json+=',';first=false;
        snprintf(b,sizeof(b),"{\"slot\":%u,\"title\":\"%s\",\"kind\":%u,\"days\":%u,\"target\":%lu,\"progress\":%lu,\"streak\":%lu,\"due\":%s,\"dueHistory\":%u,\"doneHistory\":%u,\"reminder\":%u}",i,h.title,unsigned(h.kind),unsigned(h.days),(unsigned long)h.target,(unsigned long)h.progress,(unsigned long)h.streak,scheduled(h,work.day)?"true":"false",unsigned(h.dueHistory),unsigned(h.doneHistory),unsigned(h.reminder));json+=b;
    }
    json+="],\"tasks\":[";first=true;
    for(unsigned i=0;i<WORK_SLOTS;i++){const Task& t=work.tasks[i];if(!t.title[0])continue;if(!first)json+=',';first=false;
        snprintf(b,sizeof(b),"{\"slot\":%u,\"title\":\"%s\",\"done\":%s,\"remindAt\":%lu}",i,t.title,t.done?"true":"false",(unsigned long)adventure.reminders.tasks[i].deadline);json+=b;
    }
    json+="],\"reminderId\":"+String(reminderId)+",\"tripDeadline\":"+String(adventure.deadline)+",\"destination\":"+String(adventure.destination)+",\"trips\":"+String(adventure.completed)+",\"brightness\":"+String(adventure.brightness)+",\"items\":[";
    for(unsigned i=0;i<ITEMS;i++){if(i)json+=',';json+=String(adventure.items[i]);}
    json+="],\"plots\":[";
    for(unsigned i=0;i<PLOTS;i++){if(i)json+=',';json+="{\"deadline\":"+String(adventure.plots[i].deadline)+",\"watered\":"+(adventure.plots[i].watered?"true":"false")+"}";}
    json+="],\"carrots\":"+String(adventure.carrots)+",\"crafted\":"+String(adventure.crafted)+",\"placed\":"+String(adventure.placed)+",\"fishingDeadline\":"+String(adventure.fishingDeadline)+",\"fish\":[";
    for(unsigned i=0;i<FISH;i++){if(i)json+=',';json+=String(adventure.fish[i]);}
    json+="],\"gamePhase\":"+String(adventure.gamePhase)+",\"gameIndex\":"+String(adventure.gameIndex)+",\"gameWins\":"+String(adventure.gameDay==work.day?adventure.gameWins:0)+",\"gameSymbols\":[";
    if(adventure.gamePhase==1)for(unsigned i=0;i<3;i++){if(i)json+=',';json+=String(adventure.symbol(i));}
    json+="]}";server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",json);
}
bool numberArg(const char* name,uint32_t& v){
    String a=server.arg(name);if(!a.length()||a.length()>10)return false;
    uint64_t n=0;for(unsigned i=0;i<a.length();i++){char c=a[i];if(c<'0'||c>'9')return false;n=n*10+unsigned(c-'0');if(n>UINT32_MAX)return false;}v=uint32_t(n);return true;
}

void actionFeedback(const char* op,unsigned slot,bool ok,bool changed,bool saved,FeedbackSource source){
    if(!ok||!saved){feedback(Effect::Error,source,!saved?"Save pending":nullptr);return;}
    bool complete=false,special=false;
    if(!strcmp(op,"habitProgress")&&slot<WORK_SLOTS){complete=work.habits[slot].progress==work.habits[slot].target;special=complete&&work.due()&&work.done()==work.due();}
    else if(!strcmp(op,"gameGuess")){complete=adventure.gamePhase==3;special=adventure.gamePhase==4;}
    else if(!strcmp(op,"reel"))special=adventure.fishingLoot==2;
    else if(!strcmp(op,"tripCollect"))special=adventure.items[adventure.loot]==1;
    else if(!strcmp(op,"equip"))complete=slot<3&&(work.equipped&(1u<<slot));
    else if(!strcmp(op,"craftToggle"))complete=slot<RECIPES&&(adventure.placed&(1u<<slot));
    Effect e=actionEffect(op,changed,ok,complete,special);
    const char* label=nullptr;
    if(changed){if(e==Effect::Celebrate)label=!strcmp(op,"gameGuess")?"Pattern completed!":!strcmp(op,"reel")?"Moon koi caught!":!strcmp(op,"habitProgress")?"All habits complete!":"Well done!";
        else if(!strcmp(op,"taskFinish"))label="Task complete!";
        else if(!strcmp(op,"habitProgress")&&complete)label="Habit complete!";
        else if(!strcmp(op,"harvest"))label="Carrots harvested!";
        else if(!strcmp(op,"craft"))label="Crafted!";
        else if(!strcmp(op,"tripCollect"))label="Loot collected!";
        else if(!strcmp(op,"reel"))label="Fish caught!";
        else if(!strcmp(op,"gameGuess")&&special)label="Try again";
    }
    feedback(e,source,label);
}

void mutateWork(){
    if(!auth(true))return;
    if(!prefsOK){feedback(Effect::Error,FeedbackSource::Web);server.send(503,"application/json","{\"error\":\"storage unavailable\"}");return;}
    tickWork();
    uint32_t rev=0;if(!numberArg("rev",rev)||rev!=work.revision){server.send(409,"application/json","{\"error\":\"state changed; refresh\"}");return;}
    const String op=server.arg("op"),title=server.arg("title");uint32_t i=0,k=0,d=0,target=0,value=0;
    bool ok=false,completionReaction=false,completionHabit=false;const uint32_t day=localDay(),coins=pet.coins,before=work.revision;
    if(op=="habitAdd"&&numberArg("kind",k)&&numberArg("days",d)&&numberArg("target",target))ok=work.addHabit(title.c_str(),k,d,target);
    else if(op=="habitRemove"&&numberArg("slot",i)){ok=work.removeHabit(i);if(ok){adventure.reminders.clearHabit(i);if(reminderId==int(i+WORK_SLOTS)){clearPendingReminder();}}}
    else if(op=="habitProgress"&&numberArg("slot",i)&&numberArg("value",value)){uint32_t prior=i<WORK_SLOTS?work.habits[i].progress:0;ok=work.progressHabit(i,value,day,pet);if(ok&&i<WORK_SLOTS&&work.habits[i].progress>=work.habits[i].target){completionReaction=prior<work.habits[i].target;completionHabit=true;if(reminderId==int(i+WORK_SLOTS))clearPendingReminder();}}
    else if(op=="taskAdd")ok=work.addTask(title.c_str());
    else if(op=="taskRemove"&&numberArg("slot",i)){ok=work.removeTask(i);if(ok){adventure.reminders.clearTask(i);if(reminderId==int(i)){clearPendingReminder();}if(focusTaskSlot==int(i))focusTaskSlot=-1;}}
    else if(op=="taskFinish"&&numberArg("slot",i)){bool wasDone=i<WORK_SLOTS&&work.tasks[i].done;ok=work.finishTask(i,day,pet);completionReaction=ok&&!wasDone;completionHabit=false;if(ok&&reminderId==int(i))clearPendingReminder();}
    else if(op=="questClaim")ok=work.claim(day,pet);
    else if(op=="focusStart"&&numberArg("minutes",value)){
        int requested=-1;
        if(server.hasArg("taskSlot")){uint32_t slot=0;if(!numberArg("taskSlot",slot)||slot>=WORK_SLOTS||!work.tasks[slot].title[0]||work.tasks[slot].done)requested=-2;else requested=int(slot);}
        if(requested!=-2){ok=work.startFocus(utcNow(),day,value);if(ok)focusTaskSlot=requested;}
    }
    else if(op=="focusCancel"){ok=work.cancelFocus();if(ok)focusTaskSlot=-1;}
    else if(op=="focusPause")ok=work.pauseFocus(utcNow());
    else if(op=="focusResume")ok=work.resumeFocus(utcNow(),day);
    else if(op=="reminder"&&numberArg("slot",i)&&numberArg("value",value)){ok=work.setReminder(i,value);if(ok){adventure.reminders.clearHabit(i);work.changed();if(reminderId==int(i+WORK_SLOTS)){clearPendingReminder();}}}
    else if(op=="taskReminder"&&numberArg("slot",i)&&numberArg("value",value)&&(value==0||(utcNow()&&value>=utcNow()&&value-utcNow()<=366u*86400u))){ok=adventure.reminders.setTask(work,i,value);if(ok){work.changed();if(reminderId==int(i)){clearPendingReminder();}}}
    else if(op=="reminderSnooze"&&numberArg("slot",i)&&i<2*WORK_SLOTS&&reminderId==int(i)){ok=adventure.reminders.snooze(work,int(i),day,utcNow());if(ok){work.changed();if(reminderId==int(i)){clearPendingReminder();}}}
    else if(op=="reminderDismiss"&&numberArg("slot",i)&&i<2*WORK_SLOTS&&reminderId==int(i)){clearPendingReminder();ok=true;}
    else if(op=="history"&&numberArg("slot",i)&&numberArg("offset",k)&&numberArg("value",value)&&value<=1)ok=work.correctHistory(i,k,value!=0,day);
    else if(op=="weeklyClaim")ok=work.claimWeekly(day,pet);
    else if(op=="buy"&&numberArg("slot",i))ok=work.buy(i,pet);
    else if(op=="equip"&&numberArg("slot",i)&&numberArg("value",value)&&value<=1)ok=work.equip(i,value!=0);
    else if(op=="tripStart"&&numberArg("slot",i)){ok=work.today(day)&&adventure.start(i,utcNow(),esp_random());if(ok)work.changed();}
    else if(op=="tripCollect"){ok=work.today(day)&&adventure.collect(utcNow(),pet);if(ok)work.changed();}
    else if(op=="brightness"&&numberArg("value",value)&&(value==30||value==90||value==180)){adventure.brightness=uint8_t(value);display.setContrast(adventure.brightness);work.changed();ok=true;}
    else if(op=="plant"||op=="water"||op=="harvest"||op=="craft"||op=="craftToggle"||op=="gameGuess"){if(numberArg("slot",i))ok=worldAction(op,i,day);}
    else if(op=="carrotFeed"||op=="cast"||op=="reel"||op=="gameStart"||op=="gameRecall"||op=="gameReset")ok=worldAction(op,0,day);
    if(!ok){feedback(Effect::Error,FeedbackSource::Web);server.send(400,"application/json","{\"error\":\"invalid action, capacity or clock unavailable\"}");return;}
    bool changed=work.revision!=before,saved=true;if(changed){dirty=true;saved=savePet("productivity");if(work.focusPaused)life.setFocusPaused(true,millis());else life.setFocus(work.focusDeadline!=0,millis());if(completionReaction)life.workComplete(completionHabit,millis());else if(pet.coins>coins)life.greet(millis());}
    actionFeedback(op.c_str(),i,true,changed,saved,FeedbackSource::Web);sendWork();
}


struct MenuCard {char title[26],detail[26];uint8_t icon;};
const Page ROOT_PAGES[]={Page::Care,Page::Focus,Page::Habits,Page::Tasks,Page::Quests,Page::World,Page::Bag,Page::Shop,Page::Stats,Page::Settings,Page::Network,Page::Studio,Page::Help,Page::Garden,Page::LakeGroup,Page::Workshop,Page::Fishing,Page::Aquarium,Page::Craft,Page::Games,Page::Haptics,Page::Motion};
const char* ROOT_NAMES[]={"Care","Focus","Habits","Tasks","Quests","Adventures","Inventory","Shop","Rabbit stats","Settings","Network","Animation studio","How to use","Garden","Lake","Workshop","Fishing","Aquarium","Crafting","Memory game","Haptics","Motion"};
// Put the user's day first: the launcher is a productivity surface, not a pet-game hub.
const Page LAUNCH[]={Page::TodayGroup,Page::RabbitGroup,Page::WorldGroup,Page::DeviceGroup};
const char* LAUNCH_NAMES[]={"Today","Buddy","Explore","Device"};
const Page RABBIT_GROUP[]={Page::Care,Page::Stats,Page::Games};
const Page TODAY_GROUP[]={Page::Focus,Page::Habits,Page::Tasks,Page::Quests};
const Page WORLD_GROUP[]={Page::World,Page::Garden,Page::LakeGroup,Page::Workshop};
const Page WORKSHOP_GROUP[]={Page::Bag,Page::Shop,Page::Craft};
const Page LAKE_GROUP[]={Page::Fishing,Page::Aquarium};
const Page DEVICE_GROUP[]={Page::Settings,Page::Network,Page::Studio,Page::Help};
const Page* groupItems(Page p,unsigned& n){
    switch(p){case Page::RabbitGroup:n=3;return RABBIT_GROUP;case Page::TodayGroup:n=4;return TODAY_GROUP;case Page::WorldGroup:n=4;return WORLD_GROUP;case Page::DeviceGroup:n=4;return DEVICE_GROUP;case Page::Workshop:n=3;return WORKSHOP_GROUP;case Page::LakeGroup:n=2;return LAKE_GROUP;default:n=0;return nullptr;}
}
const char* ROOT_HINTS[]={"Feed, pet, play, rest","Read together","Daily progress","Finish a task","Claim your rewards","Explore the world","Your discoveries","Decorate the burrow","How is your bunny?","Screen and presence","Open the web app","Preview the rabbit","One button, 3 gestures","Grow carrots","Cast and collect","Bag, shop, craft","Catch a fish","Your fish collection","Make decorations","Remember three icons","Tune feedback","Tilt & gesture scope"};
const char* CLIP_NAMES[]={"Breathing","Blink","Ear twitch","Sniffing","Curious","Happy","Hop","Settling down","Sleeping","Waking","Eating","Grooming","Reading","Gardening","Stretching","Yawning","Waving","Playful binky","Loafing","Looking around","Surprised","Shy","Tiny sneeze","Ear shake","Digging","Dancing","Listening","Tail wiggle","Peekaboo","Cozy flop","Double blink","Left ear perk","Right ear perk","Dreaming","Drowsy","Nuzzling","Tiny hop","Happy sway","Watching the window","Looking back","Snack break","Paw washing","Alert loaf","Turning a page","Watering pause","Cuddle rest","Sleepy loaf","Sleepy sigh","Tucking paws","Slow rise"};
static_assert(sizeof(CLIP_NAMES)/sizeof(CLIP_NAMES[0])==uint8_t(Clip::Count),"clip names");
unsigned listCount(Page page){return checklistCount(work,page==Page::Habits);}
unsigned listSlot(Page page,unsigned ordinal){return checklistSlot(work,page==Page::Habits,ordinal);}
unsigned todayTaskCount(){unsigned n=0;for(const auto& t:work.tasks)if(t.title[0])++n;return n;}
unsigned todayTaskDone(){unsigned n=0;for(const auto& t:work.tasks)if(t.title[0]&&t.done)++n;return n;}
unsigned todayHabitCount(){unsigned n=0;if(!work.day)return 0;for(const auto& h:work.habits)if(scheduled(h,work.day))++n;return n;}
unsigned todayHabitDone(){unsigned n=0;if(!work.day)return 0;for(const auto& h:work.habits)if(scheduled(h,work.day)&&h.progress==h.target)++n;return n;}
unsigned todayWorkTotal(){return todayTaskCount()+todayHabitCount();}
unsigned todayWorkDone(){return todayTaskDone()+todayHabitDone();}
const char* SHOP_NAMES[]={"Cozy lamp","Bookshelf","Flower pot"};
inline unsigned focusMinutesForIndex(unsigned index){return (index+1)*5;}
char toastText[26]={};uint32_t toastAt=0,confirmRevision=0;
Page confirmPage=Page::Home;uint8_t confirmIndex=0;
uint32_t shownRevision=0;Page shownPage=Page::Home;uint8_t shownIndex=0;
struct WorkFeedback {Page page=Page::Home;unsigned slot=WORK_SLOTS;uint32_t at=0,from=0,to=0,coins=0,xp=0;bool completed=false;} workFeedback;
void toast(const char* text,uint32_t now){snprintf(toastText,sizeof(toastText),"%s",text);toastAt=now;}
unsigned menuCount(Page page){
    unsigned n=0;if(groupItems(page,n))return n;
    switch(page){case Page::Root:return 4;case Page::Care:return 4;case Page::Focus:return work.focusDeadline||work.focusPaused?2:24;
    case Page::Habits:case Page::Tasks:return listCount(page);case Page::Quests:return 2;case Page::World:return adventure.active()?1:LOCATIONS;case Page::Bag:return ITEMS;case Page::Shop:return 3;case Page::Settings:return 5;case Page::Haptics:return 4;case Page::Motion:return 3;case Page::Reminder:return 3;case Page::Stats:return 1;case Page::Network:return 2;case Page::Studio:return uint8_t(Clip::Count);case Page::Help:return 4;case Page::Confirm:return 2;case Page::Garden:return 4;case Page::Craft:return RECIPES;case Page::Fishing:return 1;case Page::Aquarium:return 1;case Page::Games:return adventure.gamePhase==2?4:1;default:return 1;}
}
const char* pageName(Page page){for(unsigned i=0;i<4;i++)if(LAUNCH[i]==page)return LAUNCH_NAMES[i];for(unsigned i=0;i<sizeof(ROOT_PAGES)/sizeof(ROOT_PAGES[0]);i++)if(ROOT_PAGES[i]==page)return ROOT_NAMES[i];return page==Page::Root?"PocketPal":page==Page::Confirm?"Are you sure?":page==Page::Reminder?"Reminder":"PocketPal";}
MenuCard card(Page page,unsigned i){
    MenuCard c{};c.icon=0;
    unsigned n=0;const Page* group=groupItems(page,n);
    if(group&&i<n){for(unsigned k=0;k<sizeof(ROOT_PAGES)/sizeof(ROOT_PAGES[0]);k++)if(ROOT_PAGES[k]==group[i]){snprintf(c.title,sizeof(c.title),"%s",ROOT_NAMES[k]);snprintf(c.detail,sizeof(c.detail),"%s",ROOT_HINTS[k]);const uint8_t icons[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,16,7,16,16,7,14,9,9};c.icon=icons[k];return c;}}
    switch(page){
    case Page::Root:
        snprintf(c.title,sizeof(c.title),"%s",LAUNCH_NAMES[i]);c.icon=uint8_t(i);
        if(i==0)snprintf(c.detail,sizeof(c.detail),"%u/%u done",todayWorkDone(),todayWorkTotal());
        else if(i==1)snprintf(c.detail,sizeof(c.detail),"%s",activityName(life.activity()));
        else if(i==2)snprintf(c.detail,sizeof(c.detail),"%s",adventure.ready(utcNow())?"Loot ready":adventure.active()?"Exploring":"Optional");
        else snprintf(c.detail,sizeof(c.detail),"Settings");
        break;
    case Page::Care:{const char* titles[]={"Feed","Pet","Play","Rest"};const char* hints[]={"A little snack","A little love","Let's have fun","Time to relax"};snprintf(c.title,sizeof(c.title),"%s",titles[i]);snprintf(c.detail,sizeof(c.detail),"%s",hints[i]);c.icon=0;break;}
    case Page::Focus:c.icon=1;if(work.focusDeadline||work.focusPaused){snprintf(c.title,sizeof(c.title),"%s",i?"Cancel session":work.focusDeadline?"Pause session":"Resume session");uint32_t now=utcNow(),r=work.focusPaused?work.focusPaused:now&&work.focusDeadline>now?work.focusDeadline-now:0;snprintf(c.detail,sizeof(c.detail),"%lu:%02lu remaining",(unsigned long)(r/60),(unsigned long)(r%60));}else{snprintf(c.title,sizeof(c.title),"%u minute focus",focusMinutesForIndex(i));snprintf(c.detail,sizeof(c.detail),"Read with your rabbit");}break;
    case Page::Quests:c.icon=4;snprintf(c.title,sizeof(c.title),"%s",i?"Weekly quest":"Daily quest");if(i)snprintf(c.detail,sizeof(c.detail),"%u/5 %s",unsigned(work.weeklyDays),work.weeklyClaimed?"claimed":"+100 coins");else snprintf(c.detail,sizeof(c.detail),"%u/%u %s",work.done(),work.due(),work.questClaimed?"claimed":"+40 coins");break;
    case Page::World:c.icon=5;if(adventure.active()){snprintf(c.title,sizeof(c.title),"%s",locationName(adventure.destination));if(adventure.ready(utcNow()))snprintf(c.detail,sizeof(c.detail),"2x collect loot!");else snprintf(c.detail,sizeof(c.detail),"Exploring... %lu min",(unsigned long)(utcNow()?(adventure.deadline-utcNow()+59)/60:0));}else{snprintf(c.title,sizeof(c.title),"%s",locationName(i));snprintf(c.detail,sizeof(c.detail),"%lu min / +%lu coins",(unsigned long)tripMinutes(i),(unsigned long)tripCoins(i));}break;
    case Page::Bag:c.icon=6;snprintf(c.title,sizeof(c.title),"%s",itemName(i));snprintf(c.detail,sizeof(c.detail),"%u collected",unsigned(adventure.items[i]));break;
    case Page::Shop:c.icon=7;snprintf(c.title,sizeof(c.title),"%s",SHOP_NAMES[i]);if(work.owned&(1<<i))snprintf(c.detail,sizeof(c.detail),"%s",work.equipped&(1<<i)?"Placed - 2x remove":"Owned - 2x place");else snprintf(c.detail,sizeof(c.detail),"%lu coins (have %lu)",(unsigned long)shopPrice(i),(unsigned long)pet.coins);break;
    case Page::Haptics:c.icon=9;snprintf(c.title,sizeof(c.title),"%s",i==0?"Haptics":i==1?"Intensity":i==2?"Profile":"Test knock");if(i==0)snprintf(c.detail,sizeof(c.detail),"%s",hapticSettings.enabled?"On - 2x off":"Off - 2x on");else if(i==1)snprintf(c.detail,sizeof(c.detail),"%u%% - 2x cycle",unsigned(hapticSettings.intensity));else if(i==2)snprintf(c.detail,sizeof(c.detail),"%s",hapticSettings.profile==0?"Soft":hapticSettings.profile==1?"Balanced":"Expressive");else snprintf(c.detail,sizeof(c.detail),"2x preview");break;
    case Page::Settings:c.icon=9;if(i==4){snprintf(c.title,sizeof(c.title),"Motion");snprintf(c.detail,sizeof(c.detail),"%s",motionStateLabel(motionUiState()));}else if(i==3){snprintf(c.title,sizeof(c.title),"Haptics");snprintf(c.detail,sizeof(c.detail),"Feedback settings");}else if(i==0){snprintf(c.title,sizeof(c.title),"Brightness");snprintf(c.detail,sizeof(c.detail),"%s - 2x cycle",adventure.brightness==30?"Dim":adventure.brightness==90?"Normal":"Bright");}else{snprintf(c.title,sizeof(c.title),"%s",i==1?"I'm home":"I'm away");snprintf(c.detail,sizeof(c.detail),"Presence: %s",presence);}break;
    case Page::Motion:c.icon=9;snprintf(c.title,sizeof(c.title),"%s",i==0?"Motion input":i==1?"Response":"Re-centre pose");
        if(i==0)snprintf(c.detail,sizeof(c.detail),"%s",motionSettings.enabled?"On - 2x off":"Off - 2x on");
        else if(i==1)snprintf(c.detail,sizeof(c.detail),"%s - 2x cycle",motionSensitivityName(motionSettings.sensitivity));
        else snprintf(c.detail,sizeof(c.detail),"%s","Use this resting pose");break;
    case Page::Stats:{const char* names[]={"Happiness","Energy","Fullness","Friendship"};unsigned values[]={pet.happiness,pet.energy,pet.fullness,pet.bond};c.icon=8;snprintf(c.title,sizeof(c.title),"%s",names[i]);snprintf(c.detail,sizeof(c.detail),"%u / 100",values[i]);break;}
    case Page::Network:c.icon=10;snprintf(c.title,sizeof(c.title),"%s",i?"Web login":"Web address");if(i)snprintf(c.detail,sizeof(c.detail),"sahoor / 1209");else snprintf(c.detail,sizeof(c.detail),"%s",WiFi.localIP().toString().c_str());break;
    case Page::Studio:c.icon=11;snprintf(c.title,sizeof(c.title),"%s",CLIP_NAMES[i]);snprintf(c.detail,sizeof(c.detail),"%s",work.focusDeadline?"Pause focus first":"2x preview on OLED");break;
    case Page::Help:c.icon=12;snprintf(c.title,sizeof(c.title),"%s",i==0?"Tap once":i==1?"Tap twice":i==2?"Hold":"Tilt / pick up");snprintf(c.detail,sizeof(c.detail),"%s",i==0?"Next / pet at home":i==1?"Select / open menu":i==2?"Back / focus at home":"Browse; 2x select");break;
    case Page::Craft:c.icon=7;snprintf(c.title,sizeof(c.title),"%s",recipeName(i));snprintf(c.detail,sizeof(c.detail),"%s",(adventure.crafted&(1u<<i))?(adventure.placed&(1u<<i)?"Placed - 2x remove":"Owned - 2x place"):recipeCost(i));break;
    case Page::Confirm:c.icon=4;snprintf(c.title,sizeof(c.title),"%s",i?"Yes, confirm":"No, go back");if(confirmPage==Page::Shop)snprintf(c.detail,sizeof(c.detail),"%s: %lu coins",SHOP_NAMES[confirmIndex],(unsigned long)shopPrice(confirmIndex));else if(confirmPage==Page::Focus)snprintf(c.detail,sizeof(c.detail),"Cancel focus timer");else if(confirmPage==Page::Craft)snprintf(c.detail,sizeof(c.detail),"%s",recipeName(confirmIndex));else snprintf(c.detail,sizeof(c.detail),"%s: %lu min",locationName(confirmIndex),(unsigned long)tripMinutes(confirmIndex));break;
    default:break;
    }return c;
}
// Native OLED design system: 9px top strip, 45px content, 9px footer.
// No oversized decorative icons. Selection is immediate; short underline grows on navigation.
void smallIcon(unsigned k,int x,int y){
    switch(k){
    case 0:display.drawBox(x+1,y+2,3,3);display.drawBox(x+6,y+2,3,3);display.drawBox(x+1,y+5,8,2);display.drawHLine(x+2,y+7,6);display.drawHLine(x+3,y+8,4);display.drawHLine(x+4,y+9,2);break;
    case 1:display.drawCircle(x+5,y+5,4);display.drawVLine(x+5,y+2,4);display.drawHLine(x+5,y+5,3);break;
    case 2:case 3:display.drawFrame(x+1,y+1,9,9);for(int j=3;j<=7;j+=2){display.drawPixel(x+3,y+j);display.drawHLine(x+5,y+j,3);}break;
    case 4:display.drawFrame(x+2,y+1,7,5);display.drawVLine(x+5,y+6,3);display.drawHLine(x+2,y+9,7);break;
    case 5:display.drawTriangle(x,y+9,x+5,y+1,x+10,y+9);display.drawPixel(x+9,y+1);break;
    case 6:display.drawRFrame(x+1,y+3,9,7,1);display.drawFrame(x+4,y+1,3,3);display.drawHLine(x+2,y+6,7);break;
    case 7:display.drawFrame(x+1,y+4,9,6);display.drawHLine(x,y+3,11);display.drawVLine(x+5,y+6,4);break;
    case 8:display.drawBox(x+1,y+7,2,3);display.drawBox(x+4,y+4,2,6);display.drawBox(x+7,y+1,2,9);break;
    case 9:for(int i=0;i<3;i++){display.drawHLine(x,y+2+i*3,11);display.drawBox(x+2+i*2,y+1+i*3,2,3);}break;
    case 10:display.drawLine(x,y+3,x+5,y);display.drawLine(x+5,y,x+10,y+3);display.drawLine(x+2,y+6,x+5,y+4);display.drawLine(x+5,y+4,x+8,y+6);display.drawPixel(x+5,y+9);break;
    case 11:display.drawFrame(x,y+1,11,9);display.drawTriangle(x+4,y+3,x+4,y+8,x+8,y+5);break;
    case 13:display.drawTriangle(x+1,y+9,x+3,y+3,x+8,y+6);display.drawLine(x+5,y+3,x+7,y);display.drawLine(x+6,y+4,x+10,y+2);break;
    case 14:display.drawRFrame(x,y+3,11,7,2);display.drawHLine(x+2,y+6,4);display.drawVLine(x+4,y+4,5);display.drawPixel(x+8,y+5);display.drawPixel(x+9,y+7);break;
    case 16:display.drawTriangle(x+1,y+5,x+5,y+1,x+5,y+9);display.drawRFrame(x+4,y+2,7,7,2);display.drawPixel(x+9,y+4);break;
    case 15:display.drawLine(x+5,y+1,x+2,y+3);display.drawLine(x+2,y+3,x+1,y+6);display.drawLine(x+1,y+6,x+4,y+9);display.drawLine(x+4,y+9,x+8,y+8);display.drawLine(x+8,y+8,x+5,y+6);display.drawLine(x+5,y+6,x+5,y+1);break;
    default:display.drawCircle(x+5,y+5,4);display.drawStr(x+3,y+8,"?");break;
    }
}
void fitText(int x,int y,int width,const char* text){
    char b[64];snprintf(b,sizeof(b),"%s",text);unsigned n=strlen(b);
    if(display.getStrWidth(b)>width){
        while(n&&display.getStrWidth(b)+display.getStrWidth("~")>width)b[--n]=0;
        if(n<sizeof(b)-1){b[n++]='~';b[n]=0;}
    }display.drawStr(x,y,b);
}
void rightText(int x,int y,const char* str){display.drawStr(x-display.getStrWidth(str),y,str);}

// Spring-smoothed 2D horizon lane reused in navigation footers.
void drawMotionLane(int x,int y,int w,bool live,float angle,float enter,float exit,bool locked){
    const uint32_t now=millis();
    const int center=x+w/2,half=(w-8)/2,cy=y+3;
    const bool flash=live&&motionRig.rippleActive(now,180);
    if(flash){display.drawRBox(x+1,y,w-2,7,2);display.setDrawColor(0);}
    display.drawHLine(x+4,cy,w-8);
    display.drawVLine(center,y,7);
    if(!live){display.drawFrame(center-1,y+1,3,5);display.setDrawColor(1);return;}
    const int leftEnter=motionSliderX(-enter,center,half,30.0f);
    const int rightEnter=motionSliderX(enter,center,half,30.0f);
    const int leftExit=motionSliderX(-exit,center,half,30.0f);
    const int rightExit=motionSliderX(exit,center,half,30.0f);
    display.drawVLine(leftEnter,y+1,5);display.drawVLine(rightEnter,y+1,5);
    display.drawPixel(leftExit,cy);display.drawPixel(rightExit,cy);
    int mark=motionSliderX(motionRig.roll(),center,half,30.0f);
    if(mark<x+3)mark=x+3;
    if(mark>x+w-4)mark=x+w-4;
    const MotionCore& mc=motion.state();
    if(!locked&&fabsf(angle)>=enter){
        int span=(mark<center?center-mark:mark-center)+1;
        unsigned pct=motionHoldPercent(mc.stillFor(now),mc.settleWindow());
        int fill=int(unsigned(span)*pct/100u);
        if(fill>0)display.drawBox(mark<center?center-fill:center,cy-1,fill,3);
    }
    int dy=motionRig.pitch()>8.0f?-1:(motionRig.pitch()<-8.0f?1:0);
    if(locked)display.drawFrame(mark-3,y,7,7);
    else display.drawDisc(mark,cy+dy,2);
    display.setDrawColor(1);
}

// Centred text must never run off the panel: truncate with the same marker as
// fitText instead of letting long strings clip mid-word at the right edge.
void centerLine(int y,const char* str){
    char b[64];snprintf(b,sizeof(b),"%s",str);unsigned n=strlen(b);
    if(display.getStrWidth(b)>124){
        while(n&&display.getStrWidth(b)+display.getStrWidth("~")>124)b[--n]=0;
        if(n<sizeof(b)-1){b[n++]='~';b[n]=0;}
    }
    int x=(128-display.getStrWidth(b))/2;display.drawStr(x<0?0:x,y,b);
}
void meter(int x,int y,int w,unsigned value,unsigned total){display.drawFrame(x,y,w,5);if(total&&value)display.drawBox(x+1,y+1,int((uint64_t(w-2)*(value>total?total:value))/total),3);}
void selectedBox(int x,int y,int w,int h,bool on){if(on){display.drawBox(x,y,w,h);display.setDrawColor(0);}else display.setDrawColor(1);}
void tile(int x,int y,int w,int h,const char* name,const char* sub,unsigned icon,bool on){
    int dx=0,dy=0;
    if(on&&motionUiState()==MotionInputState::Ready&&!motion.state().navigationAxisLocked()){
        if(motionRig.roll()>5.0f)dx=1;
        else if(motionRig.roll()<-5.0f)dx=-1;
        if(motionRig.pitch()>6.0f)dy=-1;
        else if(motionRig.pitch()<-6.0f)dy=1;
    }
    selectedBox(x,y,w,h,on);
    smallIcon(icon,x+3+dx,y+2+dy);
    if(on){unsigned width=uiEase(millis()-nav.changedAt,150,10);display.drawHLine(x+w-13,y+h-2,width);}
    // The status line gets the full tile width; beside the icon it truncated to
    // ~7 characters and read as broken ("Ready ~", "Device~").
    display.setFont(u8g2_font_5x7_tr);fitText(x+17+dx,y+9,w-19,name);fitText(x+3,y+18,w-6,sub);
    display.setDrawColor(1);
}
void checkIcon(int x,int y,CheckState state,unsigned stage=6){
    if(state==CheckState::OffDay){display.drawHLine(x+2,y+4,5);return;}
    display.drawFrame(x,y,9,9);
    if(state!=CheckState::Done)return;
    const int px[]={2,3,4,5,6,7},py[]={4,5,6,5,4,3};
    for(unsigned i=0;i<stage&&i<6;i++)display.drawPixel(x+px[i],y+py[i]);
}
void thumbnail(Clip c,uint32_t now,int x,int y){
    const AnimClip& a=clipData(c);const char* art=SPRITES[sampleClip(c,now%a.total).frame];
    for(int yy=0;yy<20;yy++)for(int xx=0;xx<20;xx++){
        unsigned ink=0;for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++)if(spriteLit(art,xx*2+dx,yy*2+dy))++ink;
        if(ink>=2)display.drawPixel(x+xx,y+yy);
    }
}
void drawChecklist(uint32_t now,unsigned count){
    const bool habits=nav.page==Page::Habits;
    if(!count){
        thumbnail(Clip::Idle,now,10,20);
        display.drawStr(38,26,habits?"No habits yet":"No tasks yet");
        display.drawStr(38,37,"All clear here");
        display.drawStr(38,47,"Take it easy.");
        return;
    }
    unsigned first=windowStart(nav.index,count),selected=listSlot(nav.page,nav.index);
    bool clock=work.today(localDay());
    unsigned total=0,done=0;
    for(unsigned i=0;i<count;i++){unsigned slot=listSlot(nav.page,i);CheckState s=checklistState(work,habits,slot);if(s!=CheckState::OffDay)++total;if(s==CheckState::Done)++done;}
    // Top right displays completion, not navigation position.
    char n[24];snprintf(n,sizeof(n),"%u/%u done",done,total);
    // Erase wide enough for the longest realistic count ("12/14 done" = 60px).
    display.setDrawColor(0);display.drawBox(64,0,64,9);display.setDrawColor(1);rightText(126,7,n);
    for(unsigned i=first;i<count&&i<first+3;i++){
        unsigned slot=listSlot(nav.page,i);bool on=i==nav.index;int y=11+int(i-first)*11;
        const CheckState state=checklistState(work,habits,slot);
        const bool feedback=workFeedback.page==nav.page&&workFeedback.slot==slot&&now-workFeedback.at<480;
        selectedBox(0,y,125,10,on);
        unsigned stage=state==CheckState::Done&&feedback&&workFeedback.completed?uiEase(now-workFeedback.at,220,6):6;
        checkIcon(3,y,state,stage);
        const char* title=habits?work.habits[slot].title:work.tasks[slot].title;
        if(habits&&state!=CheckState::OffDay&&work.habits[slot].kind!=0){
            const Habit& h=work.habits[slot];snprintf(n,sizeof(n),"%lu/%lu",(unsigned long)h.progress,(unsigned long)h.target);
            int nx=123-display.getStrWidth(n);
            fitText(16,y+8,nx-18,title);rightText(123,y+8,n);
        }else{
            fitText(16,y+8,106,title);
        }
        display.setDrawColor(1);
    }
    if(count>3){display.drawVLine(127,11,32);unsigned y=11+unsigned(28u*nav.index/(count-1));display.drawBox(126,y,2,3);}
    const CheckState state=checklistState(work,habits,selected);
    display.drawHLine(0,44,128);
    if(!clock){display.drawStr(2,52,"Waiting for clock");return;}
    if(habits){
        const Habit& h=work.habits[selected];
        if(state==CheckState::OffDay){display.drawStr(2,52,"Rest day");return;}
        unsigned pixels=meterPixels(49,h.progress,h.target);
        if(workFeedback.page==nav.page&&workFeedback.slot==selected&&workFeedback.to==h.progress&&now-workFeedback.at<320)
            pixels=uiTween(meterPixels(49,workFeedback.from,h.target),pixels,now-workFeedback.at,320);
        display.drawFrame(2,47,51,5);if(pixels)display.drawBox(3,48,pixels,3);
        if(state==CheckState::Done)rightText(125,52,"Complete!");
        else rightText(125,52,h.kind==2?"2x +1 min":h.kind==1?"2x +1":"2x finish");
    }else display.drawStr(2,52,state==CheckState::Done?"Completed":"2x to finish task");
}

void plantIcon(int x,int y,unsigned stage,uint32_t now){
    display.drawHLine(x-7,y+7,15);display.drawHLine(x-5,y+9,11);
    if(!stage){display.drawPixel(x,y+4);return;}
    int sway=(now/450)%2;
    display.drawVLine(x,y+2-stage*2,6+stage*2);
    display.drawLine(x,y+1,x-3-sway,y-1);display.drawLine(x,y-2,x+4,y-4);
    if(stage>=3){display.drawTriangle(x-3,y+2,x+3,y+2,x,y+8);display.drawLine(x,y-4,x-4,y-7);}
}
void drawGarden(uint32_t now){
    uint32_t u=utcNow();char b[32];unsigned sel=nav.index;
    for(unsigned i=0;i<PLOTS;i++){
        const Plot& p=adventure.plots[i];int x=2+i*31;bool on=sel==i;
        selectedBox(x,12,29,25,on);
        unsigned stage=!p.deadline?0:u&&u>=p.deadline?3:u&&p.deadline-u<300?2:1;
        plantIcon(x+14,24,stage,now);display.setDrawColor(1);
        if(on)display.drawHLine(x+2,38,25);
    }
    selectedBox(96,12,31,25,sel==3);smallIcon(13,106,16);snprintf(b,sizeof(b),"%u",unsigned(adventure.carrots));fitText(98,35,27,b);display.setDrawColor(1);
    if(sel==3)snprintf(b,sizeof(b),"%s",adventure.carrots?"Feed carrot (2x)":"No carrots yet");
    else{const Plot& p=adventure.plots[sel];if(!p.deadline)snprintf(b,sizeof(b),"Plant | %u seeds",unsigned(adventure.items[1]));else if(!u)snprintf(b,sizeof(b),"Syncing time");else if(u>=p.deadline)snprintf(b,sizeof(b),"Harvest 2 carrots!");else snprintf(b,sizeof(b),"%lu min | %s",(unsigned long)((p.deadline-u+59)/60),p.watered?"Watered":"2x water");}
    centerLine(51,b);
}
void fishIcon(int x,int y,unsigned kind,bool flip=false){
    int d=flip?-1:1;
    display.drawRFrame(x-5-int(kind),y-3,11+2*int(kind),7,3);display.drawTriangle(x-d*5,y,x-d*9,y-4,x-d*9,y+4);display.drawPixel(x+d*3,y-1);
    if(kind)display.drawPixel(x,y-1);
}
void drawLake(uint32_t now,bool tank){
    char b[32];uint32_t u=utcNow();
    if(tank){
        display.drawRFrame(2,11,124,43,2);
        for(int x=6;x<120;x+=12)display.drawPixel(x,52);
        for(unsigned i=0;i<FISH;i++){
            int x=17+int(i)*42,y=24+int((now/220+i*3)%5);
            if(adventure.fish[i])fishIcon(x,y,i,(now/3200+i)%2);else display.drawStr(x-3,y+3,"-");
            snprintf(b,sizeof(b),"%u",unsigned(adventure.fish[i]));fitText(x-13,45,30,b);
        }
        return;
    }
    for(int x=1;x<126;x+=18)display.drawHLine(x+int((now/250)%3),36,11);
    thumbnail(Clip::Loaf,now,6,13);
    display.drawLine(26,30,65,16);display.drawLine(65,16,65,33);
    int bob=int((now/350)%2);display.drawBox(63,33+bob,5,3);
    bool ready=u&&adventure.fishingDeadline&&u>=adventure.fishingDeadline;
    if(ready){display.drawStr(72,24,"A bite!");display.drawPixel(60,30);display.drawPixel(70,30);}
    else if(adventure.fishingDeadline){snprintf(b,sizeof(b),"%lu s",(unsigned long)(u?adventure.fishingDeadline-u:0));display.drawStr(75,24,u?b:"Syncing");}
    centerLine(51,ready?"2x reel in":adventure.fishingDeadline?"Waiting for a bite":"2x cast your line");
}
void drawMemory(uint32_t now){
    const unsigned phase=adventure.gamePhase;char b[32];
    if(phase==1||phase==2){
        display.drawStr(3,19,phase==1?"Remember these":"Repeat the pattern");
        for(unsigned i=0;i<3;i++){
            int x=14+int(i)*39;bool on=phase==2&&nav.index==i;
            selectedBox(x-4,23,30,18,on);
            smallIcon(phase==1?(adventure.symbol(i)==0?0:adventure.symbol(i)==1?13:16):(i==0?0:i==1?13:16),x+5,26);
            display.setDrawColor(1);
        }
        if(phase==1)centerLine(51,"2x when ready");
        else{snprintf(b,sizeof(b),"%u/3  %s",unsigned(adventure.gameIndex),nav.index==3?"2x reset":"2x choose");centerLine(51,b);}
        return;
    }
    thumbnail(phase==3?Clip::Happy:phase==4?Clip::Curious:Clip::Idle,now,7,19);
    display.drawStr(34,24,phase==3?"Well done!":phase==4?"Try again?":"Clover memory");
    snprintf(b,sizeof(b),"Rewards %u/3 today",unsigned(adventure.gameDay==work.day?adventure.gameWins:0));fitText(34,35,92,b);
    display.drawStr(34,47,"2x to play");
}

void drawTodayOverview(){
    const unsigned total=todayWorkTotal(),done=todayWorkDone();
    meter(2,13,124,done,total?total:1);
    char line[32];snprintf(line,sizeof(line),"%u/%u complete  %u tasks  %u habits",done,total,todayTaskCount(),todayHabitCount());
    fitText(2,25,124,line);
    if(reminderId>=0&&!work.focusDeadline){
        snprintf(line,sizeof(line),"Reminder: %.24s",reminderText);
        fitText(2,35,124,line);
    }else if(work.focusDeadline){
        uint32_t u=utcNow(),remain=u&&work.focusDeadline>u?work.focusDeadline-u:0;
        if(!u)snprintf(line,sizeof(line),"Focus session running");
        else snprintf(line,sizeof(line),"Focus: %lu min left",(unsigned long)((remain+59)/60));
        fitText(2,35,124,line);
    }else if(work.focusPaused){
        uint32_t remain=work.focusPaused;
        snprintf(line,sizeof(line),"Focus paused: %lu min left",(unsigned long)((remain+59)/60));
        fitText(2,35,124,line);
    }else{
        snprintf(line,sizeof(line),"%s",total?"Your day, at a glance":"Nothing scheduled yet");
        fitText(2,35,124,line);
    }
    bool found=false;
    for(unsigned i=0;i<WORK_SLOTS;i++)if(work.tasks[i].title[0]&&!work.tasks[i].done){
        snprintf(line,sizeof(line),"Next task: %.23s",work.tasks[i].title);found=true;break;
    }
    if(!found)for(unsigned i=0;i<WORK_SLOTS;i++)if(work.habits[i].title[0]&&scheduled(work.habits[i],work.day)&&work.habits[i].progress<work.habits[i].target){
        snprintf(line,sizeof(line),"Next habit: %.22s",work.habits[i].title);found=true;break;
    }
    if(!found)snprintf(line,sizeof(line),"%s",total?"Everything is complete":"Add tasks in the web app");
    fitText(2,45,124,line);
    const char* names[]={"Focus","Habits","Tasks","Quests"};
    char selected[28];snprintf(selected,sizeof(selected),"2x open: %s",names[nav.index<4?nav.index:0]);
    fitText(2,54,124,selected);
}
void drawNavigation(uint32_t now){
    unsigned count=menuCount(nav.page);if(nav.index>=count)nav.index=0;
    shownRevision=work.revision;shownPage=nav.page;shownIndex=nav.index;
    display.setFont(u8g2_font_5x7_tr);display.drawStr(2,7,pageName(nav.page));
    char n[32];snprintf(n,sizeof(n),"%u/%u",count?unsigned(nav.index)+1:0,count);rightText(126,7,n);
    display.drawHLine(0,9,128);
    if(nav.page==Page::Root){
        snprintf(n,sizeof(n),"%u/%u",todayWorkDone(),todayWorkTotal());
        tile(0,11,63,21,"Today",n,2,nav.index==0);
        tile(65,11,63,21,"Buddy",activityName(life.activity()),0,nav.index==1);
        tile(0,33,63,21,"Explore",adventure.ready(utcNow())?"Loot ready":adventure.active()?"Away":"Optional",5,nav.index==2);
        tile(65,33,63,21,"Device","Settings",9,nav.index==3);
    }else if(nav.page==Page::TodayGroup){
        drawTodayOverview();
    }else if(nav.page==Page::Habits||nav.page==Page::Tasks){
        drawChecklist(now,count);
    }else if(nav.page==Page::Garden){drawGarden(now);
    }else if(nav.page==Page::Fishing||nav.page==Page::Aquarium){drawLake(now,nav.page==Page::Aquarium);
    }else if(nav.page==Page::Games){drawMemory(now);
    }else if(nav.page==Page::Reminder){
        fitText(2,19,124,reminderText);const char* names[]={"Open checklist","Snooze 10 min","Dismiss"};for(unsigned i=0;i<3;i++){int y=22+int(i)*11;selectedBox(0,y,128,10,nav.index==i);display.drawStr(3,y+8,names[i]);display.setDrawColor(1);}
    }else if(nav.page==Page::Haptics){
        for(unsigned i=0;i<4;i++){MenuCard c=card(nav.page,i);int y=11+int(i)*11;bool on=nav.index==i;selectedBox(0,y,128,10,on);fitText(3,y+8,62,c.title);char v[20];if(i==0)snprintf(v,sizeof(v),"%s",hapticSettings.enabled?"ON":"OFF");else if(i==1)snprintf(v,sizeof(v),"%u%%",unsigned(hapticSettings.intensity));else if(i==2)snprintf(v,sizeof(v),"%s",hapticSettings.profile==0?"Soft":hapticSettings.profile==1?"Balanced":"Expressive");else snprintf(v,sizeof(v),"2x test");rightText(125,y+8,v);display.setDrawColor(1);}
    }else if(nav.page==Page::Motion){
        const MotionInputState st=motionUiState();
        const MotionCore& mc=motion.state();
        const bool sensed=motion.available()&&motionSettings.enabled&&mc.baselineArmed();
        const bool rollHot=sensed&&fabsf(mc.rollAngle())>=mc.enterThreshold();
        const bool pitchHot=sensed&&fabsf(mc.pitchAngle())>=mc.enterThreshold();

        // Top-right header badge shows active response profile or state.
        display.setDrawColor(0);display.drawBox(56,0,72,9);display.setDrawColor(1);
        rightText(126,7,st==MotionInputState::Ready?motionSensitivityName(motionSettings.sensitivity):motionStateLabel(st));

        // Left pane (x=2..44, y=11..53): 43x43 2D Gimbal Scope.
        const int sx=2,sy=11,sw=43,sh=43,cx=23,cy=32;
        display.drawRFrame(sx,sy,sw,sh,6);
        display.drawVLine(cx,sy,2);display.drawVLine(cx,sy+sh-2,2);
        display.drawHLine(sx,cy,2);display.drawHLine(sx+sw-2,cy,2);

        if(motion.available()&&motionSettings.enabled){
            const int enterR=motionRadiusPx(motionRig.enterDegVis(),16,28.0f);
            const int exitR=motionRadiusPx(motionRig.exitDegVis(),16,28.0f);
            display.drawCircle(cx,cy,enterR);
            display.drawPixel(cx-exitR,cy-exitR);display.drawPixel(cx+exitR,cy-exitR);
            display.drawPixel(cx-exitR,cy+exitR);display.drawPixel(cx+exitR,cy+exitR);
            display.drawPixel(cx,cy);
        }
        if(st==MotionInputState::Absent||st==MotionInputState::Off){
            display.drawCircle(cx,cy,4);
            display.drawLine(cx-5,cy-5,cx+5,cy+5);
        }else if(st==MotionInputState::Arming){
            const unsigned ap=mc.baselineNeed()?motionHoldPercent(mc.baselineProgress(),mc.baselineNeed()):0u;
            const int calR=3+int((100u-ap)*12u/100u);
            display.drawCircle(cx,cy,calR);
        }else{
            const MotionDominantDir dom=motionDominantDir(mc.rollAngle(),mc.pitchAngle(),mc.enterThreshold()*0.65f);
            if(dom==MotionDominantDir::Left){display.drawLine(sx+2,cy,sx+4,cy-2);display.drawLine(sx+2,cy,sx+4,cy+2);}
            else if(dom==MotionDominantDir::Right){display.drawLine(sx+sw-3,cy,sx+sw-5,cy-2);display.drawLine(sx+sw-3,cy,sx+sw-5,cy+2);}
            else if(dom==MotionDominantDir::Back){display.drawLine(cx,sy+2,cx-2,sy+4);display.drawLine(cx,sy+2,cx+2,sy+4);}
            else if(dom==MotionDominantDir::Forward){display.drawLine(cx,sy+sh-3,cx-2,sy+sh-5);display.drawLine(cx,sy+sh-3,cx+2,sy+sh-5);}

            if(motionRig.rippleActive(now,460))
                display.drawCircle(cx,cy,motionRig.rippleRadius(now,17,460));
            for(unsigned k=3;k>=1;--k){
                int tx=cx,ty=cy;
                motionOrbXY(motionRig.trailRoll(k),motionRig.trailPitch(k),cx,cy,15,28.0f,tx,ty);
                display.drawPixel(tx,ty);
            }
            int ox=cx,oy=cy;
            motionOrbXY(motionRig.roll(),motionRig.pitch(),cx,cy,15,28.0f,ox,oy);
            if(mc.navigationAxisLocked()){
                display.drawPixel((cx+ox)/2,(cy+oy)/2);
                display.drawFrame(ox-3,oy-3,7,7);display.drawPixel(ox,oy);
            }else{
                display.drawDisc(ox,oy,2);
                if(rollHot||pitchHot)display.drawCircle(ox,oy,4);
            }
        }

        // Vertical dwell / re-arm / calibration rail (x=46..48, y=12..52).
        unsigned pct=0;
        if(motionRig.rippleActive(now,220))pct=100;
        else if(st==MotionInputState::Arming&&mc.baselineNeed())
            pct=motionHoldPercent(mc.baselineProgress(),mc.baselineNeed());
        else if(mc.navigationAxisLocked())
            pct=motionHoldPercent(mc.neutralFor(now),mc.neutralRearmWindow());
        else if(rollHot||pitchHot)
            pct=motionHoldPercent(mc.stillFor(now),mc.settleWindow());
        display.drawFrame(46,12,3,41);
        if(pct){int fh=int(39u*pct/100u);if(fh>0)display.drawBox(47,52-fh,1,fh);}

        // Right pane Row 1 (y=11..21): inverted event callout pill or live coach.
        if(motionRig.bannerActive(now,850)){
            unsigned bw=uiEase(motionRig.bannerElapsed(now),140,77);
            display.drawRBox(51,11,bw<18?18:bw,10,2);
            display.setDrawColor(0);
            fitText(54,19,71,motionEventBanner(motionRig.lastEvent()));
            display.setDrawColor(1);
        }else{
            char coach[24];
            if(st==MotionInputState::Absent)snprintf(coach,sizeof(coach),"No MPU6050");
            else if(st==MotionInputState::Off)snprintf(coach,sizeof(coach),"Input is off");
            else if(st==MotionInputState::Arming)motionProgressLabel(st,mc.baselineProgress(),mc.baselineNeed(),coach,sizeof(coach));
            else if(st==MotionInputState::Gated)snprintf(coach,sizeof(coach),"Focus paused");
            else if(mc.isFlipped())snprintf(coach,sizeof(coach),"Face-down");
            else if(mc.navigationAxisLocked())snprintf(coach,sizeof(coach),"Centre pose");
            else if(rollHot||pitchHot)snprintf(coach,sizeof(coach),"Hold steady!");
            else snprintf(coach,sizeof(coach),"Lean or tap!");
            fitText(51,19,76,coach);
        }

        // Right pane Row 2 (y=22..32): live bounded angles & physical pose tag.
        display.drawHLine(51,22,76);
        if(sensed){
            int rDeg=int(mc.rollAngle()),pDeg=int(mc.pitchAngle());
            if(rDeg<-99)rDeg=-99;
            if(rDeg>99)rDeg=99;
            if(pDeg<-99)pDeg=-99;
            if(pDeg>99)pDeg=99;
            char ang[16];snprintf(ang,sizeof(ang),"R%+d P%+d",rDeg,pDeg);
            display.drawStr(51,31,ang);
            const char* poseTag=mc.isFlipped()?"FLP":mc.isLifted()?"HND":mc.navigationAxisLocked()?"LCK":"";
            if(poseTag[0])rightText(127,31,poseTag);
        }else if(st==MotionInputState::Arming){
            fitText(51,31,76,"Rest on desk");
        }else{
            fitText(51,31,76,st==MotionInputState::Absent?"Check wiring":"2x PWR to arm");
        }

        // Right pane Row 3 (y=34..53): 3 tactile segment cards (PWR, FEEL, ZERO).
        const int cxs[]={50,75,102},cws[]={24,26,26};
        const char* labels[]={"PWR","FEEL","ZERO"};
        for(unsigned i=0;i<3;i++){
            const int bx=cxs[i],bw=cws[i];const bool sel=nav.index==i;
            selectedBox(bx,34,bw,19,sel);
            if(!sel)display.drawRFrame(bx,34,bw,19,2);
            display.drawStr(bx+2,42,labels[i]);
            if(i==0){
                display.drawStr(bx+2,51,motionSettings.enabled?"ON":"OFF");
                if(motionSettings.enabled)display.drawDisc(bx+bw-4,48,1);
            }else if(i==1){
                const unsigned lvl=motionSettings.sensitivity<=2?motionSettings.sensitivity:1;
                for(unsigned b=0;b<3;b++){
                    int bh=2+int(b)*2;
                    if(b<=lvl)display.drawBox(bx+3+int(b)*4,51-bh,3,bh);
                    else display.drawHLine(bx+3+int(b)*4,50,3);
                }
                display.drawStr(bx+17,51,lvl==0?"G":lvl==2?"Q":"B");
            }else{
                display.drawCircle(bx+6,48,2);
                display.drawVLine(bx+6,45,7);display.drawHLine(bx+3,48,7);
                display.drawStr(bx+12,51,"2x");
            }
            display.setDrawColor(1);
        }
    }else if(nav.page==Page::Care){
        const char* names[]={"Feed","Pet","Play","Rest"};const char* subs[]={"Snack","Love","Fun","Nap"};unsigned icons[]={13,0,14,15};
        for(unsigned i=0;i<4;i++)tile((i%2)*65,11+(i/2)*22,63,21,names[i],subs[i],icons[i],nav.index==i);
    }else if(nav.page==Page::RabbitGroup||nav.page==Page::TodayGroup||nav.page==Page::WorldGroup||nav.page==Page::DeviceGroup||nav.page==Page::Workshop||nav.page==Page::LakeGroup){
        for(unsigned i=0;i<count;i++){MenuCard c=card(nav.page,i);int y=11+int(i)*11;bool on=i==nav.index;selectedBox(0,y,128,10,on);smallIcon(c.icon,3,y);fitText(17,y+8,100,c.title);if(on){unsigned d=uiEase(now-nav.changedAt,140,3);display.drawLine(120-d,y+3,123-d,y+5);display.drawLine(123-d,y+5,120-d,y+7);}display.setDrawColor(1);}
    }else if(nav.page==Page::Stats){
        const char* names[]={"Happy","Energy","Food","Bond"};unsigned v[]={pet.happiness,pet.energy,pet.fullness,pet.bond};
        for(unsigned i=0;i<4;i++){int y=12+i*10;display.drawStr(2,y+7,names[i]);meter(42,y+2,60,v[i],100);snprintf(n,sizeof(n),"%u",v[i]);rightText(126,y+7,n);}
    }else if(nav.page==Page::Focus&&(work.focusDeadline||work.focusPaused)){
        uint32_t u=utcNow(),r=work.focusPaused?work.focusPaused:u&&work.focusDeadline>u?work.focusDeadline-u:0;
        snprintf(n,sizeof(n),"%02lu:%02lu",(unsigned long)(r/60),(unsigned long)(r%60));
        display.setFont(u8g2_font_9x15_tr);display.drawStr(4,28,u||work.focusPaused?n:"--:--");
        display.setFont(u8g2_font_5x7_tr);display.drawStr(4,39,work.focusPaused?"Paused":"Reading together");
        uint32_t total=work.focusMinutes*60;meter(4,42,70,total>r?total-r:0,total);
        // Actual approved sprite, cropped to its 20px thumbnail so controls stay readable.
        const char* art=SPRITES[life.frame(now)%SPRITE_COUNT];for(int y=0;y<20;y++)for(int x=0;x<20;x++)if(spriteLit(art,x*2+1,y*2+1))display.drawPixel(101+x,14+y);
        selectedBox(77,37,50,8,nav.index==0);fitText(79,44,48,work.focusDeadline?"Pause":"Resume");display.setDrawColor(1);
        selectedBox(77,46,50,8,nav.index==1);display.drawStr(79,53,"Cancel");display.setDrawColor(1);
    }else if(nav.page==Page::Focus&&!work.focusDeadline&&!work.focusPaused){
        // Focus setup doubles as a physical gravity vernier dial: tilt left/right to
        // choose a preset, tilt forward to preview, and use the button to start.
        const unsigned idx=nav.index<24?nav.index:0;
        const unsigned minutes=focusMinutesForIndex(idx);
        display.drawStr(4,18,"FOCUS DIAL");
        rightText(125,18,minutes==25?"Pomodoro":minutes<=15?"Quick":minutes>=45?"Deep":"Sprint");
        char duration[20];snprintf(duration,sizeof(duration),"%u",minutes);
        display.setFont(u8g2_font_logisoso24_tn);
        const int width=display.getStrWidth(duration);
        const int dx=(128-width)/2;
        display.drawStr(dx,43,duration);
        display.setFont(u8g2_font_5x7_tr);
        display.drawStr(dx+width+4,41,"MIN");

        if(motionUiState()==MotionInputState::Ready){
            const MotionCore& mc=motion.state();
            const int mid=64,bx=motionSliderX(motionRig.roll(),mid,38,28.0f);
            display.drawHLine(24,45,80);display.drawVLine(mid,43,5);
            if(mc.rollAngle()<=-mc.enterThreshold())display.drawStr(8,35,"<");
            else if(mc.rollAngle()>=mc.enterThreshold())display.drawStr(115,35,">");
            if(!mc.navigationAxisLocked()&&fabsf(mc.rollAngle())>=mc.enterThreshold()){
                unsigned pct=motionHoldPercent(mc.stillFor(now),mc.settleWindow());
                int span=bx<mid?mid-bx:bx-mid;
                int fill=int(unsigned(span)*pct/100u);
                if(fill>0)display.drawHLine(bx<mid?mid-fill:mid,44,fill);
            }
            display.drawBox(bx-1,44,3,3);
        }
        // 24-stop bell-curve vernier scale from 5 to 120 minutes.
        for(unsigned i=0;i<24;i++){
            const int x=6+int(i)*5;
            const unsigned dist=i>idx?i-idx:idx-i;
            if(dist==0)display.drawBox(x-1,48,3,6);
            else if(dist==1)display.drawVLine(x,50,4);
            else if((i+1)%3==0)display.drawVLine(x,51,3);
            else display.drawVLine(x,52,2);
        }
    }else if(nav.page==Page::Confirm){
        MenuCard c=card(nav.page,nav.index);fitText(3,21,122,c.detail);
        display.drawStr(3,31,"Double tap to choose");
        tile(0,34,63,20,"No","Back",0,nav.index==0);tile(65,34,63,20,"Yes","Confirm",2,nav.index==1);
    }else{
        // Show three adjacent choices with titles and contextual details. Selected row includes a
        // second line; neighboring rows remain visible. Long titles get measured truncation.
        unsigned first=windowStart(nav.index,count);unsigned y=11;
        for(unsigned i=first;i<count&&i<first+3;i++){
            MenuCard c=card(nav.page,i);bool on=i==nav.index;unsigned height=on?21:11;
            selectedBox(0,y,125,height,on);smallIcon(c.icon,3,y+(on?4:0));
            fitText(17,y+8,106,c.title);
            if(on)fitText(17,y+17,106,c.detail);
            display.setDrawColor(1);y+=height;
        }
        if(count>3){display.drawVLine(127,11,43);unsigned y=11+unsigned(40u*nav.index/(count-1));display.drawBox(126,y,2,3);}
        if(nav.page==Page::Bag&&count==0)display.drawStr(4,30,"No discoveries yet");
    }
    display.setFont(u8g2_font_5x7_tr);display.setDrawColor(1);
    if(toastText[0]&&now-toastAt<1800){display.drawBox(0,55,128,9);display.setDrawColor(0);centerLine(62,toastText);display.setDrawColor(1);}
    else if(reminderId>=0&&nav.page!=Page::Reminder&&!work.focusDeadline){
        display.drawHLine(0,55,128);centerLine(63,"Reminder waiting");
    }else {display.drawHLine(0,55,128);if(!count)centerLine(63,"Hold Back");else if(nav.page==Page::Focus&&!work.focusDeadline&&!work.focusPaused)centerLine(63,motionDialHint(motionUiState()));else if(nav.page==Page::Stats||nav.page==Page::Aquarium)centerLine(63,"2x or hold: back");else if(nav.page==Page::Motion){centerLine(63,"Tilt test / 2x change / Hold back");}
        else if(motionUiState()==MotionInputState::Ready&&nav.page!=Page::Confirm&&nav.page!=Page::Reminder&&nav.page!=Page::Stats&&nav.page!=Page::Aquarium){
            display.drawStr(2,63,"Tilt");const MotionCore& mc=motion.state();
            drawMotionLane(22,56,40,true,mc.rollAngle(),mc.enterThreshold(),mc.exitThreshold(),mc.navigationAxisLocked());
            rightText(68,63,"2x OK");rightText(126,63,"Hold Back");
        }else{display.drawStr(2,63,motionBrowseHint(motionUiState()));rightText(68,63,"2x OK");rightText(126,63,"Hold Back");}}
    if(fsr.pressing()){unsigned w=unsigned(fsr.holdElapsed(now)*128/GestureInput::HoldTime);display.drawHLine(0,54,w>128?128:w);}
    else if(fsr.waiting()){display.drawBox(0,53,2,2);display.drawBox(4,53,2,2);}
    else if(now-nav.changedAt<160){unsigned w=uiEase(now-nav.changedAt,160,32);display.drawHLine(0,10,w);}
}
void persistMenu(bool ok,uint32_t before,uint32_t coins,uint32_t now){
    if(!ok){toast(!work.today(localDay())?"Sync clock / web app":"Not available yet",now);return;}
    if(work.revision!=before){dirty=true;bool saved=savePet("button");if(work.focusPaused)life.setFocusPaused(true,millis());else life.setFocus(work.focusDeadline!=0,millis());if(pet.coins>coins)life.greet(millis());toast(saved?"Saved!":"Save pending",millis());}
    else toast("Already done",now);
}
void executeMenu(Page page,unsigned i,uint32_t now,bool confirmed=false){
    if(page==Page::Habits||page==Page::Tasks){i=listSlot(page,i);if(i==WORK_SLOTS)return;}
    const uint32_t before=work.revision,coins=pet.coins,xp=pet.xp,day=localDay();bool ok=false;
    uint32_t oldProgress=page==Page::Habits?work.habits[i].progress:0;
    if(page==Page::Reminder){int id=reminderId;bool habit=id>=int(WORK_SLOTS);unsigned slot=id<0?WORK_SLOTS:unsigned(id)%WORK_SLOTS;if(!adventure.reminders.pending(work,habit,slot,day)){clearPendingReminder();nav.enter(Page::Home,now);feedback(Effect::Soft);return;}if(i==1){if(!prefsOK||!adventure.reminders.snooze(work,id,day,utcNow())){toast("Cannot snooze",now);feedback(Effect::Error);return;}work.changed();dirty=true;bool saved=savePet("snooze");feedback(saved?Effect::Click:Effect::Error);}else feedback(i==0?Effect::Click:Effect::Soft);clearPendingReminder();if(i==0){Page dest=habit?Page::Habits:Page::Tasks;unsigned ordinal=0;for(unsigned k=0;k<slot;k++)if(habit?work.habits[k].title[0]:work.tasks[k].title[0])++ordinal;nav.enter(Page::Home,now);nav.push(dest,now,ordinal);}else nav.enter(Page::Home,now);return;}
    if(page==Page::Root){nav.push(LAUNCH[i],now);feedback(Effect::Click);return;}
    unsigned groupSize=0;const Page* children=groupItems(page,groupSize);if(children&&i<groupSize){Page dest=children[i];nav.push(dest,now,dest==Page::Focus&&!work.focusDeadline&&!work.focusPaused?4:0);feedback(Effect::Click);return;}
    if(page==Page::Care){static const Action a[]={Action::Feed,Action::Pet,Action::Play,Action::Rest};if(applyAction(a[i],now))nav.enter(Page::Home,now);else toast("Give bunny a moment",now);return;}
    if(page==Page::Stats||page==Page::Aquarium){nav.back(now);feedback(Effect::Soft);return;}
    if(page==Page::Help||page==Page::Bag||page==Page::Network){toast("Tap next / hold back",now);feedback(Effect::Soft);return;}
    if(page==Page::Studio){if(work.focusDeadline){toast("Pause focus first",now);feedback(Effect::Error);return;}life.preview(Clip(i),now);nav.enter(Page::Home,now);feedback(Effect::Click);return;}
    if(page==Page::Settings&&i==3){nav.push(Page::Haptics,now);feedback(Effect::Click);return;}
    if(page==Page::Settings&&i==4){nav.push(Page::Motion,now);feedback(Effect::Click);return;}
    if(page==Page::Motion){
        if(i==2){motion.recenter(now);motionRig.reset();toast("Centring pose",now);feedback(Effect::Click);return;}
        MotionSettings s=motionSettings;
        if(i==0)s.enabled=!s.enabled;
        else s.sensitivity=uint8_t((s.sensitivity+1)%3);
        // Turning motion off must work even if storage is unavailable.
        if(!s.enabled){motionSettings=s;applyMotionSettings();motionRig.reset();toast("Motion off",now);feedback(Effect::Soft);return;}
        if(!saveMotionSettings(s)){toast("Storage unavailable",now);feedback(Effect::Error);return;}
        motionSettings=s;applyMotionSettings();
        toast(i==0?"Motion on":motionSensitivityName(s.sensitivity),now);feedback(Effect::Click);return;
    }
    if(page==Page::Haptics){if(i==3){if(!feedback(Effect::Knock,FeedbackSource::Preview))toast("Preview unavailable",now);else toast("Preview requested",now);return;}HapticSettings s=hapticSettings;if(i==0)s.enabled=!s.enabled;else if(i==1)s.intensity=s.intensity>=100?25:s.intensity<50?50:s.intensity<75?75:100;else s.profile=(s.profile+1)%3;if(!s.enabled){hapticSettings=s;hapticApply();}if(saveHapticSettings(s)){hapticSettings=s;hapticApply();toast("Haptics saved",now);}else toast("Save failed",now);return;}
    if(!prefsOK){toast("Storage unavailable",now);feedback(Effect::Error);return;}
    if(!confirmed&&((page==Page::Shop&&!(work.owned&(1<<i)))||(page==Page::Focus&&(work.focusDeadline||work.focusPaused)&&i==1)||(page==Page::World&&!adventure.active())||(page==Page::Craft&&!(adventure.crafted&(1u<<i))&&adventure.canCraft(i)))){confirmPage=page;confirmIndex=uint8_t(i);confirmRevision=work.revision;nav.confirm(now);feedback(Effect::Click);return;}
    const char* op="setting";
    switch(page){
    case Page::Focus:op=(work.focusDeadline||work.focusPaused)?(i==1?"focusCancel":work.focusDeadline?"focusPause":"focusResume"):"focusStart";if(work.focusDeadline||work.focusPaused){if(i==1)ok=work.cancelFocus();else ok=work.focusDeadline?work.pauseFocus(utcNow()):work.resumeFocus(utcNow(),day);}else if(i<24&&!confirmed)ok=work.startFocus(utcNow(),day,focusMinutesForIndex(i));break;
    case Page::Habits:op="habitProgress";if(i<WORK_SLOTS){const Habit& h=work.habits[i];if(h.title[0]&&h.progress<h.target)ok=work.progressHabit(i,h.progress+1,day,pet);else if(checklistState(work,true,i)==CheckState::Done){toast("Already complete",now);feedback(Effect::Soft);return;}}break;
    case Page::Tasks:op="taskFinish";if(i<WORK_SLOTS)ok=work.finishTask(i,day,pet);break;
    case Page::Quests:op=i?"weeklyClaim":"questClaim";ok=i?work.claimWeekly(day,pet):work.claim(day,pet);break;
    case Page::World:op=adventure.active()?"tripCollect":"tripStart";if(adventure.active()){ok=work.today(day)&&adventure.collect(utcNow(),pet);}else if(confirmed)ok=work.today(day)&&adventure.start(i,utcNow(),esp_random());if(ok)work.changed();break;
    case Page::Garden:op=i==3?"carrotFeed":!adventure.plots[i].deadline?"plant":utcNow()&&utcNow()>=adventure.plots[i].deadline?"harvest":"water";ok=worldAction(op,i,day);break;
    case Page::Craft:op=adventure.crafted&(1u<<i)?"craftToggle":"craft";ok=adventure.crafted&(1u<<i)?worldAction("craftToggle",i,day):confirmed&&worldAction("craft",i,day);break;
    case Page::Fishing:op=adventure.fishingDeadline?"reel":"cast";ok=worldAction(op,0,day);break;
    case Page::Games:op=adventure.gamePhase==1?"gameRecall":adventure.gamePhase==2?(i==3?"gameReset":"gameGuess"):"gameStart";if(adventure.gamePhase==1)ok=worldAction("gameRecall",0,day);else if(adventure.gamePhase==2)ok=worldAction(i==3?"gameReset":"gameGuess",i,day);else ok=worldAction("gameStart",0,day);if(ok)nav.index=0;break;
    case Page::Shop:op=work.owned&(1<<i)?"equip":"buy";ok=work.owned&(1<<i)?work.equip(i,!(work.equipped&(1<<i))):confirmed&&work.buy(i,pet);break;
    case Page::Settings:if(i==0){adventure.brightness=adventure.brightness==30?90:adventure.brightness==90?180:30;display.setContrast(adventure.brightness);work.changed();ok=true;}else{presence=i==1?"Home":"Away";presenceAt=millis();if(i==1)life.greet(now);toast("Presence updated",now);feedback(i==1?Effect::Heartbeat:Effect::Soft);return;}break;
    default:break;
    }
    persistMenu(ok,before,coins,now);
    actionFeedback(op,i,ok,work.revision!=before,!saveFault,FeedbackSource::Button);
    if(ok&&before!=work.revision&&(page==Page::Habits||page==Page::Tasks)){
        workFeedback.page=page;workFeedback.slot=i;workFeedback.at=millis();
        workFeedback.from=oldProgress;workFeedback.to=page==Page::Habits?work.habits[i].progress:1;
        workFeedback.completed=checklistState(work,page==Page::Habits,i)==CheckState::Done;
        if(workFeedback.completed)life.workComplete(page==Page::Habits,millis());
        workFeedback.coins=pet.coins-coins;workFeedback.xp=pet.xp-xp;
        if(!dirty&&!saveFault&&workFeedback.completed){char reward[26];if(workFeedback.coins||workFeedback.xp)snprintf(reward,sizeof(reward),"+%lu coins +%lu XP",(unsigned long)workFeedback.coins,(unsigned long)workFeedback.xp);else snprintf(reward,sizeof(reward),"Nicely done!");toast(reward,millis());}
        else if(!dirty&&!saveFault)toast("Progress saved",millis());
    }
    if(ok&&(page==Page::Garden||page==Page::Fishing||page==Page::Games||page==Page::Craft)&&!dirty&&!saveFault){if(pet.coins>coins){char reward[26];snprintf(reward,sizeof(reward),"+%lu coins +%lu XP",(unsigned long)(pet.coins-coins),(unsigned long)(pet.xp-xp));toast(reward,millis());}else if(page==Page::Garden)toast(i==3?"Yummy carrot!":adventure.plots[i].deadline?(adventure.plots[i].watered?"Watered!":"Seed planted"):"Harvested!",millis());else if(page==Page::Craft)toast("Decoration saved",millis());}
    if(ok&&page==Page::Focus&&work.focusDeadline)nav.enter(Page::Home,now);
    else if(ok&&page==Page::World&&adventure.active())nav.enter(Page::Home,now);
}
void navigate(Gesture g,uint32_t now){
    nav.lastInput=now;toastText[0]=0;
    // Index 4 = 25 minutes, the same default as the Today group and Safari.
    if(nav.page==Page::Home){if(g==Gesture::Tap)applyAction(Action::Pet,now);else if(g==Gesture::Hold){nav.push(Page::Focus,now,work.focusDeadline||work.focusPaused?0:4);feedback(Effect::Knock);}else{nav.push(!work.focusDeadline&&reminderId>=0&&uint32_t(now-reminderAt)<15000?Page::Reminder:Page::Root,now);feedback(Effect::Click);}return;}
    if(g==Gesture::Hold){nav.back(now);feedback(nav.page==Page::Home?Effect::Soft:Effect::Knock);return;}
    unsigned count=menuCount(nav.page);if(nav.index>=count)nav.index=0;
    if(!count){feedback(Effect::Soft);return;}
    if(g==Gesture::Tap){bool wrap=nav.index+1==count;nav.next(count,now);if(!hapticSettings.instant)feedback(count==1?Effect::Soft:wrap?Effect::Munch:Effect::Tick);return;}
    if(g!=Gesture::Double)return;
    if(nav.page==Page::Confirm){if(shownPage!=nav.page||shownIndex!=nav.index){return;}bool yes=nav.index==1;nav.back(now);if(!yes)feedback(Effect::Soft);if(yes){if(confirmRevision!=work.revision){toast("Changed - try again",now);feedback(Effect::Error);return;}executeMenu(confirmPage,confirmIndex,now,true);}return;}
    if(shownPage!=nav.page||shownIndex!=nav.index||shownRevision!=work.revision){toast("Updated - 2x again",now);feedback(Effect::Error);return;}
    executeMenu(nav.page,nav.index,now);
}

void sendHaptics(){
    const auto& s=hapticSettings;char b[350];snprintf(b,sizeof(b),"{\"ready\":%s,\"enabled\":%s,\"web\":%s,\"ambient\":%s,\"quiet\":%s,\"instant\":%s,\"intensity\":%u,\"profile\":%u,\"kick\":%u,\"center\":%u,\"amplitude\":%u}",hapticReady?"true":"false",s.enabled?"true":"false",s.web?"true":"false",s.ambient?"true":"false",s.quiet?"true":"false",s.instant?"true":"false",unsigned(s.intensity),unsigned(s.profile),unsigned(s.kick),unsigned(s.center),unsigned(s.amplitude));server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",b);
}
void sendMotion(){
    // Bounded snapshot for the Safari motion panel: state, live tilt, the tuning
    // thresholds and hold window so the UI can draw gesture cues, and the counters
    // that explain a gesture that did nothing. No raw sensor stream.
    const MotionCore& c=motion.state();char b[640];
    snprintf(b,sizeof(b),"{\"ready\":%s,\"enabled\":%s,\"armed\":%s,\"state\":\"%s\",\"tier\":%u,\"progress\":%u,\"need\":%u,\"sensitivity\":%u,\"roll\":%d,\"pitch\":%d,\"tilt\":%u,\"enter\":%d,\"exit\":%d,\"settle\":%lu,\"still\":%lu,\"axisLocked\":%s,\"axis\":%u,\"neutralFor\":%lu,\"event\":\"%s\",\"lifted\":%s,\"flipped\":%s,\"navAllowed\":%s,\"companionAllowed\":%s,\"samples\":%lu,\"events\":%lu,\"gated\":%lu,\"coalesced\":%lu,\"faults\":%lu}",
        motion.available()?"true":"false",motionSettings.enabled?"true":"false",c.baselineArmed()?"true":"false",
        motionStateLabel(motionUiState()),unsigned(c.armTier()),unsigned(c.baselineProgress()),unsigned(c.baselineNeed()),
        unsigned(motionSettings.sensitivity),int(c.rollAngle()),int(c.pitchAngle()),unsigned(c.tiltFromNeutral()),
        int(c.enterThreshold()),int(c.exitThreshold()),(unsigned long)c.settleWindow(),(unsigned long)c.stillFor(millis()),
        c.navigationAxisLocked()?"true":"false",unsigned(c.navigationAxis()),(unsigned long)c.neutralFor(millis()),
        c.lastEvent()==MotionEvent::None?"":motionEventName(c.lastEvent()),
        c.isLifted()?"true":"false",c.isFlipped()?"true":"false",c.navigationAllowed()?"true":"false",c.companionAllowed()?"true":"false",
        (unsigned long)c.sampleCount(),(unsigned long)c.eventCount(),(unsigned long)c.gateCount(),
        (unsigned long)c.coalesceCount(),(unsigned long)c.faultCount());
    server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",b);
}
void sendWeather(){
    char b[360];bool fresh=weatherLocation.enabled&&weather.fresh(utcNow());
    snprintf(b,sizeof(b),"{\"enabled\":%s,\"ready\":%s,\"fresh\":%s,\"lat\":%.4f,\"lon\":%.4f,\"temp\":%d,\"code\":%u,\"rain\":%u,\"day\":%s,\"fetched\":%lu,\"generation\":%lu}",weatherLocation.enabled?"true":"false",weatherReady?"true":"false",fresh?"true":"false",weatherLocation.lat/10000.0,weatherLocation.lon/10000.0,int(weather.temp),unsigned(weather.code),unsigned(weather.rain),weather.day?"true":"false",(unsigned long)weather.fetched,(unsigned long)weatherLocation.generation);server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",b);
}
void routes(){
    const char* headers[]={"X-PocketPal"};server.collectHeaders(headers,1);
    server.on("/",HTTP_GET,[]{if(auth()){server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html; charset=utf-8",PORTAL);}});
    server.on("/api/weather",HTTP_GET,[]{if(auth())sendWeather();});
    server.on("/api/weather-sync",HTTP_POST,[]{if(!auth(true))return;uint32_t gen=0,temp=0,code=0,rain=0,day=0;if(!weatherLocation.enabled||!utcNow()||weather.fresh(utcNow())||!numberArg("generation",gen)||gen!=weatherLocation.generation||!numberArg("temp",temp)||temp>155||!numberArg("code",code)||code>99||weatherKind(code)==WeatherKind::Unknown||!numberArg("rain",rain)||(rain>100&&rain!=255)||!numberArg("day",day)||day>1){server.send(400,"application/json","{\"error\":\"invalid weather snapshot\"}");return;}weather.temp=int16_t(int(temp)-90);weather.code=uint8_t(code);weather.rain=uint8_t(rain);weather.day=day;weather.fetched=utcNow();weather.generation=gen;sendWeather();});
    server.on("/api/weather",HTTP_POST,[]{if(!auth(true))return;uint32_t on=0,lat=0,lon=0;if(!prefsOK||!numberArg("enabled",on)||on>1||!numberArg("lat",lat)||lat>1800000||!numberArg("lon",lon)||lon>3600000){server.send(400,"application/json","{\"error\":\"invalid location\"}");return;}int32_t la=int32_t(lat)-900000,lo=int32_t(lon)-1800000;if(!prefs.putBool("weather-on",false)||!prefs.putInt("weather-lat",la)||!prefs.putInt("weather-lon",lo)||!prefs.putBool("weather-on",on!=0)){server.send(503,"application/json","{\"error\":\"location save failed\"}");return;}weatherLocation.enabled=on;weatherLocation.lat=la;weatherLocation.lon=lo;++weatherLocation.generation;weather=WeatherData{};weatherAttempt=0;sendWeather();});
    server.on("/api/haptics",HTTP_GET,[]{if(auth())sendHaptics();});
    server.on("/api/motion",HTTP_GET,[]{if(auth())sendMotion();});
    server.on("/api/motion",HTTP_POST,[]{if(!auth(true))return;uint32_t e=0,s=0;
        if(!numberArg("enabled",e)||e>1||!numberArg("sensitivity",s)||s>2){server.send(400,"application/json","{\"error\":\"invalid motion settings\"}");return;}
        MotionSettings m;m.enabled=e!=0;m.sensitivity=uint8_t(s);
        // Disabling always takes effect in RAM, even when storage cannot be written.
        if(!m.enabled){motionSettings=m;applyMotionSettings();feedback(Effect::Soft,FeedbackSource::Web);sendMotion();return;}
        if(!saveMotionSettings(m)){server.send(503,"application/json","{\"error\":\"storage unavailable\"}");return;}
        motionSettings=m;applyMotionSettings();feedback(Effect::Click,FeedbackSource::Web);sendMotion();
    });
    server.on("/api/motion-recenter",HTTP_POST,[]{if(!auth(true))return;
        if(!motion.available()||!motionSettings.enabled){server.send(409,"application/json","{\"error\":\"motion input unavailable\"}");return;}
        motion.recenter(millis());motionRig.reset();feedback(Effect::Click,FeedbackSource::Web);sendMotion();
    });
    server.on("/api/haptics",HTTP_POST,[]{if(!auth(true))return;uint32_t e=0,w=0,a=0,q=0,i=0,p=0,k=0,c=0,amp=0,instant=0;
        if(!numberArg("enabled",e)||e>1||!numberArg("web",w)||w>1||!numberArg("ambient",a)||a>1||!numberArg("quiet",q)||q>1||!numberArg("instant",instant)||instant>1||!numberArg("intensity",i)||i<10||i>100||!numberArg("profile",p)||p>2||!numberArg("kick",k)||(k!=20&&k!=40&&k!=60)||!numberArg("center",c)||c<1400||c>1600||!numberArg("amplitude",amp)||amp<50||amp>400){server.send(400,"application/json","{\"error\":\"invalid calibration\"}");return;}
        HapticSettings s;s.enabled=e;s.web=w;s.ambient=a;s.quiet=q;s.instant=instant;s.intensity=i;s.profile=p;s.kick=k;s.center=c;s.amplitude=amp;if(!s.enabled){hapticSettings=s;hapticApply();}if(!saveHapticSettings(s)){server.send(503,"application/json","{\"error\":\"settings save failed\"}");return;}hapticSettings=s;hapticApply();sendHaptics();});
    server.on("/api/haptic-preview",HTTP_POST,[]{if(!auth(true))return;uint32_t i=0;if(!numberArg("effect",i)||!i||i>=unsigned(Effect::Count)||!hapticReady||!hapticSettings.enabled||work.focusDeadline){server.send(400,"application/json","{\"error\":\"preview unavailable\"}");return;}if(!feedback(Effect(i),FeedbackSource::Preview)){server.send(429,"application/json","{\"error\":\"feedback busy\"}");return;}sendHaptics();});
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
    server.on("/api/preview",HTTP_POST,[]{if(!auth(true))return;String id=server.arg("id");if(setupMode||work.focusDeadline||id.length()>2||!id.length()||strspn(id.c_str(),"0123456789")!=id.length()||id.toInt()>=uint8_t(Clip::Count)){server.send(400,"application/json","{\"error\":\"invalid preview\"}");return;}life.preview(Clip(id.toInt()),millis());feedback(Effect::Click,FeedbackSource::Web);sendState();});
    server.on("/api/profile",HTTP_POST,[]{if(!auth(true))return;String n=server.arg("name"),z=server.arg("offset");char* tail=nullptr;long offset=strtol(z.c_str(),&tail,10);
        if(!Pet::validName(n.c_str())||!z.length()||!tail||*tail||offset< -720||offset>840){server.send(400,"application/json","{\"error\":\"invalid name or timezone\"}");return;}
        Pet old=pet;memset(pet.name,0,sizeof(pet.name));memcpy(pet.name,n.c_str(),n.length());pet.utcOffset=int16_t(offset);pet.zoneSet=true;
        if(!samePet(old,pet))dirty=true;bool saved=!dirty||savePet("profile");feedback(saved?Effect::Click:Effect::Error,FeedbackSource::Web);sendState();
    });
    server.on("/api/presence",HTTP_POST,[]{if(!auth(true))return;String v=server.arg("state");if(v=="home"){presence="Home";life.greet(millis());}else if(v=="away")presence="Away";else if(v=="unknown")presence="Unknown";else{server.send(400,"application/json","{\"error\":\"invalid presence\"}");return;}presenceAt=millis();feedback(v=="home"?Effect::Heartbeat:Effect::Soft,FeedbackSource::Web);sendState();});
    server.on("/api/action",HTTP_POST,[]{if(!auth(true))return;String a=server.arg("action");Action action;if(a=="feed")action=Action::Feed;else if(a=="pet")action=Action::Pet;else if(a=="play")action=Action::Play;else if(a=="rest")action=Action::Rest;else{server.send(400,"application/json","{\"error\":\"unknown action\"}");return;}uint32_t now=millis();if(!applyAction(action,now,FeedbackSource::Web)){server.send(429,"application/json","{\"error\":\"slow down\"}");return;}sendState();});
    server.on("/api/wifi",HTTP_POST,[]{if(!auth(true))return;if(!prefsOK){server.send(503,"application/json","{\"error\":\"storage unavailable\"}");return;}String s=server.arg("ssid"),p=server.arg("password");if(s.length()<1||s.length()>32||p.length()>63||(p.length()>0&&p.length()<8)){server.send(400,"application/json","{\"error\":\"invalid wifi\"}");return;}if(prefs.putString("wifi-pass",p)!=p.length()||prefs.putString("ssid",s)!=s.length()){server.send(500,"application/json","{\"error\":\"save failed\"}");return;}if(dirty&&!savePet("wifi-restart")){server.send(503,"application/json","{\"error\":\"pet save failed; retry\"}");return;}feedback(Effect::Click,FeedbackSource::Web);server.send(200,"application/json","{\"ok\":true}");restarting=true;restartAt=millis();});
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
    // The boot log showed esp32-hal-i2c bringing the master up at 100000 Hz even
    // though U8g2 was told to use 400 kHz, so a full SH1106 frame cost ~30 ms
    // (measured avg_us=30701) and crowded the 50 Hz motion window. Re-assert the
    // documented clock on the shared bus; set POCKETPAL_I2C_SET_CLOCK=0 to A/B it.
    #if POCKETPAL_I2C_SET_CLOCK
    Wire.setClock(POCKETPAL_I2C_HZ);
    Serial.printf("[boot] Shared I2C master requested at %lu Hz\n",(unsigned long)POCKETPAL_I2C_HZ);
    #endif
    // The MPU6050 shares the OLED's already-initialized I2C bus. It is optional:
    // a missing sensor must never prevent normal PocketPal startup.
    if(motion.begin(Wire))Serial.println("[motion] transport up on shared I2C bus; gestures arm after the neutral pose is acquired");
    else Serial.println("[motion] MPU6050 unavailable; button and FSR controls remain active");
    applyMotionSettings();
    Serial.println("[boot] Opening preferences");prefsOK=prefs.begin("pocketpal",false);if(prefsOK){loadPet();loadHapticSettings();loadMotionSettings();apPassword=prefs.getString("admin","");ssid=prefs.getString("ssid","");wifiPass=prefs.getString("wifi-pass","");}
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
    if(esp_reset_reason()==ESP_RST_BROWNOUT||!prefsOK){hapticSettings.enabled=false;Serial.println("[haptic] disabled after brownout");}
    hapticBegin();weatherBegin();life.begin(millis(),esp_random());if(work.focusPaused)life.setFocusPaused(true,millis());else life.setFocus(work.focusDeadline!=0,millis());routes();lastMinute=lastSave=lastRetry=millis();render();nextFrameUs=micros()+POCKETPAL_FRAME_US;
}
void loop(){
    server.handleClient();uint32_t now=millis();pollFSR(now);now=millis();
    // Where the input policy lives now. Setup mode blocks all motion; an active or
    // paused focus session blocks navigation but keeps companion reactions. Both are
    // counted inside MotionCore, so serial can distinguish "not recognised" from
    // "recognised but not allowed" instead of silently discarding it.
    applyMotionSettings();
    motion.setCompanionAllowed(!setupMode);
    motion.setNavigationAllowed(!setupMode&&!work.focusDeadline&&!work.focusPaused);
    motion.tick(now);
    motion.report(now);
    for(MotionEvent event=motion.takeEvent();event!=MotionEvent::None;event=motion.takeEvent()){
        // Motion is strictly navigation/preview/companion input. It never executes a menu action.
        Serial.printf("[motion] event=%s page=%d\n",motionEventName(event),int(nav.page));
        if(event==MotionEvent::Pickup){
            life.greet(now);feedback(Effect::Heartbeat,FeedbackSource::Ambient);continue;
        }
        if(event==MotionEvent::PutDown){
            if(nav.page!=Page::Home&&nav.page!=Page::Motion)nav.enter(Page::Home,now);
            feedback(Effect::Soft,FeedbackSource::Ambient);continue;
        }
        if(event==MotionEvent::FlipOver){
            if(nav.page==Page::Home&&!work.focusDeadline)life.preview(Clip::Sleep,now);
            feedback(Effect::Soft,FeedbackSource::Ambient);continue;
        }
        if(event==MotionEvent::Unflip){
            if(nav.page==Page::Home&&!work.focusDeadline)life.preview(Clip::Wake,now);
            feedback(Effect::Tick,FeedbackSource::Ambient);continue;
        }
        if(event==MotionEvent::Tap){
            if(nav.page==Page::Home&&!work.focusDeadline)
                life.preview(motion.state().rollAngle()>=0.0f?Clip::EarRight:Clip::EarLeft,now);
            if(nav.page==Page::Home||nav.page==Page::Motion)
                feedback(Effect::Tick,FeedbackSource::Ambient);
            continue;
        }
        if(event==MotionEvent::TiltLeft||event==MotionEvent::TiltRight){
            if(nav.page==Page::Home){
                nav.push(Page::TodayGroup,now,event==MotionEvent::TiltRight?0:2);
            }else if(nav.page!=Page::Confirm&&nav.page!=Page::Reminder){
                unsigned count=menuCount(nav.page);
                if(count){
                    if(event==MotionEvent::TiltRight)nav.next(count,now);
                    else {nav.index=uint8_t((nav.index+count-1)%count);nav.changedAt=nav.lastInput=now;}
                }
            }
            feedback(Effect::Tick,FeedbackSource::Ambient);continue;
        }
        if(event==MotionEvent::TiltBack){
            if(nav.page!=Page::Home&&nav.page!=Page::Confirm&&nav.page!=Page::Motion)nav.back(now);
            feedback(Effect::Soft,FeedbackSource::Ambient);continue;
        }
        if(event==MotionEvent::TiltForward||event==MotionEvent::DoubleTap){
            if(nav.page==Page::Motion){
                feedback(Effect::Click,FeedbackSource::Ambient);continue;
            }
            // Focus duration is a preview-only physical dial. Starting a session
            // always requires the deliberate button confirmation.
            if(nav.page==Page::Focus&&!work.focusDeadline&&!work.focusPaused){
                char preview[26];snprintf(preview,sizeof(preview),"%u min - 2x start",focusMinutesForIndex(nav.index<24?nav.index:0));toast(preview,now);
                feedback(Effect::Click,FeedbackSource::Ambient);continue;
            }
            // Opening a destination is safe; action pages only show a preview.
            if(nav.page==Page::Home){
                if(reminderId>=0)nav.push(Page::Reminder,now);
                else nav.push(Page::TodayGroup,now,0);
            }else{
                unsigned count=0;const Page* children=groupItems(nav.page,count);
                if(children&&nav.index<count){
                    Page dest=children[nav.index];
                    nav.push(dest,now,dest==Page::Focus&&!work.focusDeadline&&!work.focusPaused?4:0);
                }else if(nav.page==Page::Habits||nav.page==Page::Tasks){
                    unsigned slot=listSlot(nav.page,nav.index);
                    if(slot<WORK_SLOTS)toast(nav.page==Page::Tasks?work.tasks[slot].title:work.habits[slot].title,now);
                }else if(nav.page==Page::Reminder){
                    toast("2x opens actions",now);
                }else{
                    MenuCard selected=card(nav.page,nav.index);
                    toast(selected.detail[0]?selected.detail:selected.title,now);
                }
            }
            feedback(Effect::Click,FeedbackSource::Ambient);continue;
        }
        if(event==MotionEvent::Shake){
            if(nav.page==Page::Home)life.preview(Clip::Surprise,now);
            if(nav.page==Page::Home||nav.page==Page::Motion)feedback(Effect::Soft,FeedbackSource::Ambient);
        }
    }
    if(!clockStarted&&WiFi.status()==WL_CONNECTED){configTime(0,0,"pool.ntp.org","time.nist.gov");clockStarted=true;}
    if(uint32_t(now-presenceAt)>=12u*60u*60u*1000u){presence="Unknown";presenceAt=now;}
    tickWork();tickWeather();
    nav.tick(millis());
    life.tick(pet,millis(),nightTime());
    if(uint32_t(now-lastDiagnostic)>=5000){lastDiagnostic=now;Serial.printf("[animation] frames=%lu transfers=%lu unchanged=%lu avg_us=%lu peak_us=%lu missed=%lu buscfg=%lu\n",(unsigned long)displayFrames,(unsigned long)displayTransfers,(unsigned long)displaySkipped,(unsigned long)(displayTransfers?displayMicros/displayTransfers:0),(unsigned long)displayPeak,(unsigned long)missedFrames,(unsigned long)POCKETPAL_I2C_HZ);missedFrames=0;displayFrames=displayTransfers=displaySkipped=displayMicros=displayPeak=0;Serial.printf("[status] uptime=%lus heap=%lu mode=%d STA=%d AP=%s clients=%u IP=%s\n",(unsigned long)(now/1000),(unsigned long)ESP.getFreeHeap(),int(WiFi.getMode()),int(WiFi.status()),apReady?"ready":"off",unsigned(WiFi.softAPgetStationNum()),(setupMode?WiFi.softAPIP():WiFi.localIP()).toString().c_str());}if(restarting&&uint32_t(now-restartAt)>1000){hapticSettings.enabled=false;hapticApply();ESP.restart();}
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
