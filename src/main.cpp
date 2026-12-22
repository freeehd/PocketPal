#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <U8g2lib.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

#ifndef POCKETPAL_TFT_CS
#define POCKETPAL_TFT_CS 7
#endif
#ifndef POCKETPAL_TFT_DC
#define POCKETPAL_TFT_DC 2
#endif
#ifndef POCKETPAL_TFT_RST
#define POCKETPAL_TFT_RST 3
#endif
#ifndef POCKETPAL_TFT_SCK
#define POCKETPAL_TFT_SCK 4
#endif
#ifndef POCKETPAL_TFT_MOSI
#define POCKETPAL_TFT_MOSI 6
#endif
#ifndef POCKETPAL_TFT_TAB
#define POCKETPAL_TFT_TAB INITR_BLACKTAB
#endif
#ifndef POCKETPAL_TFT_ROTATION
#define POCKETPAL_TFT_ROTATION 1
#endif
#ifndef POCKETPAL_TFT_SPI_HZ
#define POCKETPAL_TFT_SPI_HZ 40000000UL
#endif
#ifndef POCKETPAL_TFT_BGR
#define POCKETPAL_TFT_BGR 0
#endif
static_assert(POCKETPAL_TFT_SPI_HZ >= 1000000UL && POCKETPAL_TFT_SPI_HZ <= 80000000UL, "Invalid TFT SPI clock");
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
#include "Chiptune.h"
#include "BuzzerDriver.h"
#include "Weather.h"
#include <esp_http_client.h>
#include "WeatherCA.h"
#include <cJSON.h>
#include <math.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include "Life.h"
#include <time.h>
#ifndef POCKETPAL_I2C_SET_CLOCK
#define POCKETPAL_I2C_SET_CLOCK 1
#endif
#ifndef POCKETPAL_I2C_HZ
#define POCKETPAL_I2C_HZ 100000UL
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
#include "Motion.h"
#ifndef POCKETPAL_BUTTON_PIN
#define POCKETPAL_BUTTON_PIN 10
#endif

#include "Portal.h"
#ifndef POCKETPAL_SDA
#define POCKETPAL_SDA 1
#endif
#ifndef POCKETPAL_SCL
#define POCKETPAL_SCL 0
#endif
static_assert(POCKETPAL_BUTTON_PIN!=POCKETPAL_SDA&&POCKETPAL_BUTTON_PIN!=POCKETPAL_SCL,"Button pin must not overlap I2C");
static_assert(POCKETPAL_SERVO_PIN!=POCKETPAL_BUTTON_PIN&&POCKETPAL_SERVO_PIN!=POCKETPAL_SDA&&POCKETPAL_SERVO_PIN!=POCKETPAL_SCL,"Servo pin conflict");
static_assert(POCKETPAL_BUZZER_PIN!=POCKETPAL_SERVO_PIN&&POCKETPAL_BUZZER_PIN!=POCKETPAL_BUTTON_PIN&&POCKETPAL_BUZZER_PIN!=POCKETPAL_SDA&&POCKETPAL_BUZZER_PIN!=POCKETPAL_SCL,"Buzzer pin conflict");
static_assert(POCKETPAL_TFT_CS!=POCKETPAL_TFT_DC&&POCKETPAL_TFT_CS!=POCKETPAL_TFT_RST&&POCKETPAL_TFT_CS!=POCKETPAL_TFT_SCK&&POCKETPAL_TFT_CS!=POCKETPAL_TFT_MOSI&&
              POCKETPAL_TFT_DC!=POCKETPAL_TFT_RST&&POCKETPAL_TFT_DC!=POCKETPAL_TFT_SCK&&POCKETPAL_TFT_DC!=POCKETPAL_TFT_MOSI&&
              POCKETPAL_TFT_RST!=POCKETPAL_TFT_SCK&&POCKETPAL_TFT_RST!=POCKETPAL_TFT_MOSI&&POCKETPAL_TFT_SCK!=POCKETPAL_TFT_MOSI,"TFT pins must be distinct");
static_assert(POCKETPAL_TFT_CS!=POCKETPAL_SDA&&POCKETPAL_TFT_CS!=POCKETPAL_SCL&&POCKETPAL_TFT_CS!=POCKETPAL_BUTTON_PIN&&POCKETPAL_TFT_CS!=POCKETPAL_SERVO_PIN&&POCKETPAL_TFT_CS!=POCKETPAL_BUZZER_PIN&&
              POCKETPAL_TFT_DC!=POCKETPAL_SDA&&POCKETPAL_TFT_DC!=POCKETPAL_SCL&&POCKETPAL_TFT_DC!=POCKETPAL_BUTTON_PIN&&POCKETPAL_TFT_DC!=POCKETPAL_SERVO_PIN&&POCKETPAL_TFT_DC!=POCKETPAL_BUZZER_PIN&&
              POCKETPAL_TFT_RST!=POCKETPAL_SDA&&POCKETPAL_TFT_RST!=POCKETPAL_SCL&&POCKETPAL_TFT_RST!=POCKETPAL_BUTTON_PIN&&POCKETPAL_TFT_RST!=POCKETPAL_SERVO_PIN&&POCKETPAL_TFT_RST!=POCKETPAL_BUZZER_PIN&&
              POCKETPAL_TFT_SCK!=POCKETPAL_SDA&&POCKETPAL_TFT_SCK!=POCKETPAL_SCL&&POCKETPAL_TFT_SCK!=POCKETPAL_BUTTON_PIN&&POCKETPAL_TFT_SCK!=POCKETPAL_SERVO_PIN&&POCKETPAL_TFT_SCK!=POCKETPAL_BUZZER_PIN&&
              POCKETPAL_TFT_MOSI!=POCKETPAL_SDA&&POCKETPAL_TFT_MOSI!=POCKETPAL_SCL&&POCKETPAL_TFT_MOSI!=POCKETPAL_BUTTON_PIN&&POCKETPAL_TFT_MOSI!=POCKETPAL_SERVO_PIN&&POCKETPAL_TFT_MOSI!=POCKETPAL_BUZZER_PIN,"TFT pin conflicts with peripheral");
using namespace pocketpal;
// 32-color Cozy PocketPal hardware palette (matches Portal.h art direction).
// TEMP: Retro display experiment — current display disabled.
// #include "DisplayTft.h"
#include "RetroDisplay.h"
#include "RetroSprites.h"
// TEMP: Retro display experiment — RetroDisplay.h owns the TFT instance.
// Adafruit_ST7735 tft(&SPI, POCKETPAL_TFT_CS, POCKETPAL_TFT_DC, POCKETPAL_TFT_RST);
VirtualU8g2 display;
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
uint32_t lastStaRetry=0,apSince=0;   // station recovery while the setup AP is up
uint32_t reactionAt=0; Action reaction=Action::Pet; bool reacting=false;
QRCode wifiQR;
uint8_t wifiQRBytes[128];
bool qrReady=false, manualSetupView=false, showQR=true;
uint32_t setupViewAt=0;
GestureInput button;
MotionSense motion;
MotionSettings motionSettings;
MotionRig motionRig;
FocusDialAnim focusDialAnim;
MenuSpringRig menuAnim;
uint32_t focusHoldStepAt=0;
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
SoundSettings soundSettings;
struct HapticRequest {Effect effect;uint32_t at;uint8_t flags;}; // bit 0: haptic, bit 1: buzzer
QueueHandle_t hapticEvents=nullptr,hapticConfig=nullptr,soundConfig=nullptr;
bool hapticReady=false;
uint32_t feedbackAt=0,feedbackSerial=0;
Effect feedbackEffect=Effect::Silent;
char feedbackText[32]={};
void hapticTask(void*){
    ServoDriver driver;HapticEngine engine;HapticSettings config;config.enabled=false;engine.configure(config,driver);
    BuzzerDriver buzzer;ChiptuneEngine synth;SoundSettings sCfg;sCfg.enabled=false;synth.configure(sCfg,buzzer);
    for(;;){
        if(xQueueReceive(hapticConfig,&config,0)==pdTRUE){engine.configure(config,driver);}
        if(xQueueReceive(soundConfig,&sCfg,0)==pdTRUE){synth.configure(sCfg,buzzer);}
        const uint32_t now=millis();
        engine.tick(now,driver);
        synth.tick(now,buzzer);
        HapticRequest r;
        while(xQueueReceive(hapticEvents,&r,0)==pdTRUE){
            uint32_t stamp=millis();
            if(uint32_t(stamp-r.at)<250){
                if(r.flags&1u)engine.request(r.effect,stamp,driver);
                if(r.flags&2u)synth.request(r.effect,stamp,buzzer);
            }
        }
        engine.idle(millis(),driver);
        vTaskDelay(pdMS_TO_TICKS(5)>0?pdMS_TO_TICKS(5):1);
    }
}
void hapticApply(){
    if(hapticReady){xQueueReset(hapticEvents);xQueueOverwrite(hapticConfig,&hapticSettings);}
}
void soundApply(){
    if(hapticReady){xQueueOverwrite(soundConfig,&soundSettings);}
}
void hapticBegin(){
    pinMode(POCKETPAL_SERVO_PIN,OUTPUT);digitalWrite(POCKETPAL_SERVO_PIN,LOW);
    pinMode(POCKETPAL_BUZZER_PIN,OUTPUT);digitalWrite(POCKETPAL_BUZZER_PIN,LOW);
    hapticEvents=xQueueCreate(6,sizeof(HapticRequest));
    hapticConfig=xQueueCreate(1,sizeof(HapticSettings));
    soundConfig=xQueueCreate(1,sizeof(SoundSettings));
    if(hapticEvents&&hapticConfig&&soundConfig&&xTaskCreate(hapticTask,"haptic",3072,nullptr,2,nullptr)==pdPASS){
        hapticReady=true;hapticApply();soundApply();
    }
    Serial.printf("[feedback] %s servo=GPIO%d buzzer=GPIO%d\n",hapticReady?"ready":"disabled",POCKETPAL_SERVO_PIN,POCKETPAL_BUZZER_PIN);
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
// Separate versioned `sound-v1` record in NVS; V8 gameplay save is untouched.
void loadSoundSettings(){
    uint8_t b[SOUND_PREFS_SIZE]={};SoundSettings s;
    if(!prefsOK||prefs.getBytesLength("sound-v1")!=sizeof(b)||prefs.getBytes("sound-v1",b,sizeof(b))!=sizeof(b)||!decodeSound(b,sizeof(b),s))return;
    soundSettings=s;soundApply();
}
bool saveSoundSettings(const SoundSettings& s){
    if(!prefsOK||!s.valid())return false;
    uint8_t b[SOUND_PREFS_SIZE],check[SOUND_PREFS_SIZE];encodeSound(s,b);
    return prefs.putBytes("sound-v1",b,sizeof(b))==sizeof(b)&&prefs.getBytes("sound-v1",check,sizeof(check))==sizeof(check)&&memcmp(b,check,sizeof(b))==0;
}
bool feedback(Effect e,FeedbackSource src=FeedbackSource::Button,const char* label=nullptr){
    if(e==Effect::Silent)return false;
    if(label){feedbackAt=millis();feedbackEffect=e;++feedbackSerial;snprintf(feedbackText,sizeof(feedbackText),"%s",label);}
    // The companion is the reward channel, not decoration beside a counter: a
    // completion has to move the rabbit, not only print a line. One clip preview,
    // no new art, and it works with haptics or sound switched off.
    if((e==Effect::Celebrate||e==Effect::FocusDone)&&!work.focusDeadline&&!work.focusPaused)
        life.preview(e==Effect::FocusDone?Clip::HappySway:Clip::Happy,millis());
    if(restarting||!hapticReady)return false;
    const bool quiet=nightTime()||localHour()<0,focus=work.focusDeadline!=0;
    const bool doHap=feedbackAllowed(hapticSettings,src,quiet,focus,e);
    const bool doSnd=soundAllowed(soundSettings,src,quiet,focus,e);
    if(!doHap&&!doSnd)return false;
    HapticRequest r{e,millis(),uint8_t((doHap?1u:0u)|(doSnd?2u:0u))};
    return xQueueSend(hapticEvents,&r,0)==pdTRUE;
}
bool soundPreview(Effect e){
    if(restarting||!hapticReady||!soundSettings.enabled||work.focusDeadline||e==Effect::Silent)return false;
    HapticRequest r{e,millis(),2u};
    return xQueueSend(hapticEvents,&r,0)==pdTRUE;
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
bool applyAction(Action action,uint32_t now,FeedbackSource source=FeedbackSource::Button){
    if(acted&&uint32_t(now-lastAction)<900){feedback(Effect::Error,source);return false;}
    acted=true;lastAction=now;Pet previous=pet;pet.act(action);reaction=action;reactionAt=now;reacting=true;life.react(action,now);
    if(!samePet(previous,pet))dirty=true;
    bool saved=!dirty||savePet("interaction");feedback(saved?careEffect(action):Effect::Error,source,saved?nullptr:"Save pending");
    return true;
}
void pollButton(uint32_t now){
    bool was=button.pressing();Gesture g=button.update(digitalRead(POCKETPAL_BUTTON_PIN)==LOW,now);
    if(!setupMode&&hapticSettings.instant&&!was&&button.pressing())feedback(Effect::Tick);
    if(g==Gesture::None)return;
    if(setupMode){
        nav.enter(Page::Home,now);
        if(apReady&&qrReady){
            if(!manualSetupView)showQR=uint32_t(now-setupViewAt)%28000<20000;
            showQR=!showQR;manualSetupView=true;feedback(Effect::Click);
        }
        Serial.println("[button] Setup screen tap");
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
// Cached 4-color rabbit sprite blitter (1=Ink, 2=Fur, 3=Blush, 4=Biscuit).
void drawSetupQR();
void drawHabitat(uint32_t now);
void drawNavigation(uint32_t now);
void render(){
    display.clearBuffer(); display.setFont(u8g2_font_6x10_tf); uint32_t now=millis();
    motionRig.tick(motionUiState(),motion.state(),now);
    if(nav.page==Page::Focus&&!work.focusDeadline&&!work.focusPaused)focusDialAnim.tick(nav.index<FOCUS_PRESET_COUNT?nav.index:FOCUS_DEFAULT_INDEX,now);
    if(setupMode&&!apReady){display.setColor(Pal::RedAlert);display.drawStr(6,24,"wi-fi ap failed");display.setColor(Pal::Ink);display.drawStr(6,44,"retrying setup...");display.setColor(Pal::Muted);display.drawStr(6,64,"check serial log");}
    else if(setupMode&&qrReady&&(manualSetupView?showQR:uint32_t(now-setupViewAt)%28000<20000)){drawSetupQR();}
    else if(setupMode){
        display.setColor(Pal::SoftCard);display.drawBox(0,0,160,17);
        display.setColor(Pal::Line);display.drawHLine(0,17,160);
        display.setColor(Pal::Carrot);display.drawStr(6,12,"join wi-fi");
        display.setColor(Pal::Card);display.drawRBox(6,24,148,78,5);
        display.setColor(Pal::Line);display.drawRFrame(6,24,148,78,5);
        display.setColor(Pal::Muted);display.drawStr(12,38,"network:");
        display.setColor(Pal::Ink);display.drawStr(12,50,apName.c_str());
        display.setColor(Pal::Muted);display.drawStr(12,66,"password:");
        display.setColor(Pal::Ink);display.drawStr(12,78,apPassword.c_str());
        display.setColor(Pal::LeafDark);display.drawStr(12,96,"open 192.168.4.1");
        display.setColor(Pal::Muted);display.drawStr(6,121,"web: sahoor / 1209");
    }
    else if(nav.page!=Page::Home){drawNavigation(now);}
    else {drawHabitat(now);
        if(!work.focusDeadline&&feedbackText[0]&&uint32_t(now-feedbackAt)<1800){
            if((feedbackEffect==Effect::Celebrate||feedbackEffect==Effect::FocusDone||feedbackEffect==Effect::Knock)&&uint32_t(now-feedbackAt)<650){
                unsigned dt=now-feedbackAt;int spread=4+int(uiEase(dt,500,12));
                for(int i=0;i<3;i++){
                    display.setColor(i==1?Pal::Rose:Pal::SunGold);
                    int xx=64+(i-1)*spread*2,yy=12+int((dt/90+i*3)%7);
                    display.drawHLine(xx-1,yy,3);display.drawVLine(xx,yy-1,3);
                }
            }
            const int stripY=55+toastRisePx(uint32_t(now-feedbackAt));
            const uint8_t pillBg=feedbackEffect==Effect::Error?Pal::RedAlert:(feedbackEffect==Effect::Celebrate||feedbackEffect==Effect::FocusDone?Pal::LeafDark:Pal::Ink);
            display.setColor(pillBg);display.drawBox(0,stripY,128,9);
            display.setColor(Pal::Fur);char label[26];snprintf(label,sizeof(label),"%.24s",feedbackText);display.drawStr(2,stripY+8,label);
            unsigned w=uiEase(now-feedbackAt,kToastMs,128);
            display.setColor(Pal::SunGold);display.drawHLine(0,stripY-1,w);
            display.resetPen();
        }
        if(button.pressing()){unsigned w=unsigned(button.holdElapsed(now)*128/GestureInput::HoldTime);display.setColor(Pal::Carrot);display.drawHLine(0,8,w>128?128:w);display.resetPen();}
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
const Page ROOT_PAGES[]={Page::Care,Page::Focus,Page::Habits,Page::Tasks,Page::Quests,Page::World,Page::Bag,Page::Shop,Page::Stats,Page::Settings,Page::Network,Page::Studio,Page::Help,Page::Garden,Page::LakeGroup,Page::Workshop,Page::Fishing,Page::Aquarium,Page::Craft,Page::Games,Page::Haptics,Page::Motion,Page::Sound};
const char* ROOT_NAMES[]={"care","focus","habits","tasks","quests","adventures","inventory","shop","rabbit stats","settings","network","animation studio","how to use","garden","lake","workshop","fishing","aquarium","crafting","memory game","haptics","motion","8-bit sound"};
// Put the user's day first: the launcher is a productivity surface, not a pet-game hub.
const Page LAUNCH[]={Page::TodayGroup,Page::RabbitGroup,Page::WorldGroup,Page::DeviceGroup};
const char* LAUNCH_NAMES[]={"today","buddy","explore","device"};
const Page RABBIT_GROUP[]={Page::Care,Page::Stats,Page::Games};
const Page TODAY_GROUP[]={Page::Focus,Page::Habits,Page::Tasks,Page::Quests};
const Page WORLD_GROUP[]={Page::World,Page::Garden,Page::LakeGroup,Page::Workshop};
const Page WORKSHOP_GROUP[]={Page::Bag,Page::Shop,Page::Craft};
const Page LAKE_GROUP[]={Page::Fishing,Page::Aquarium};
const Page DEVICE_GROUP[]={Page::Settings,Page::Network,Page::Studio,Page::Help};
const Page* groupItems(Page p,unsigned& n){
    switch(p){case Page::RabbitGroup:n=3;return RABBIT_GROUP;case Page::TodayGroup:n=4;return TODAY_GROUP;case Page::WorldGroup:n=4;return WORLD_GROUP;case Page::DeviceGroup:n=4;return DEVICE_GROUP;case Page::Workshop:n=3;return WORKSHOP_GROUP;case Page::LakeGroup:n=2;return LAKE_GROUP;default:n=0;return nullptr;}
}
const char* ROOT_HINTS[]={"Feed, pet, play, rest","Read together","Daily progress","Finish a task","Claim your rewards","Explore the world","Your discoveries","Decorate the burrow","How is your bunny?","Screen and presence","Open the web app","Preview the rabbit","One button, 3 gestures","Grow carrots","Cast and collect","Bag, shop, craft","Catch a fish","Your fish collection","Make decorations","Remember three icons","Tune feedback","Tilt & gesture scope","Chiptune buzzer"};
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
inline unsigned focusMinutesForIndex(unsigned index){return focusPresetMinutes(index);}
char toastText[26]={};uint32_t toastAt=0,confirmRevision=0;
Page confirmPage=Page::Home;uint8_t confirmIndex=0;
uint32_t shownRevision=0;Page shownPage=Page::Home;uint8_t shownIndex=0;
struct WorkFeedback {Page page=Page::Home;unsigned slot=WORK_SLOTS;uint32_t at=0,from=0,to=0,coins=0,xp=0;bool completed=false;} workFeedback;
void toast(const char* text,uint32_t now){snprintf(toastText,sizeof(toastText),"%s",text);toastAt=now;}
unsigned menuCount(Page page){
    unsigned n=0;if(groupItems(page,n))return n;
    switch(page){case Page::Root:return 4;case Page::Care:return 4;case Page::Focus:return work.focusDeadline||work.focusPaused?2:FOCUS_PRESET_COUNT;
    case Page::Habits:case Page::Tasks:return listCount(page);case Page::Quests:return 2;case Page::World:return adventure.active()?1:LOCATIONS;case Page::Bag:return ITEMS;case Page::Shop:return 3;case Page::Settings:return 6;case Page::Haptics:return 4;case Page::Sound:return 4;case Page::Motion:return 3;case Page::Reminder:return 3;case Page::Stats:return 1;case Page::Network:return 2;case Page::Studio:return uint8_t(Clip::Count);case Page::Help:return 4;case Page::Confirm:return 2;case Page::Garden:return 4;case Page::Craft:return RECIPES;case Page::Fishing:return 1;case Page::Aquarium:return 1;case Page::Games:return adventure.gamePhase==2?4:1;default:return 1;}
}
const char* pageName(Page page){for(unsigned i=0;i<4;i++)if(LAUNCH[i]==page)return LAUNCH_NAMES[i];for(unsigned i=0;i<sizeof(ROOT_PAGES)/sizeof(ROOT_PAGES[0]);i++)if(ROOT_PAGES[i]==page)return ROOT_NAMES[i];return page==Page::Root?"pocketpal":page==Page::Confirm?"are you sure?":page==Page::Reminder?"reminder":"pocketpal";}
MenuCard card(Page page,unsigned i){
    MenuCard c{};c.icon=0;
    unsigned n=0;const Page* group=groupItems(page,n);
    if(group&&i<n){for(unsigned k=0;k<sizeof(ROOT_PAGES)/sizeof(ROOT_PAGES[0]);k++)if(ROOT_PAGES[k]==group[i]){snprintf(c.title,sizeof(c.title),"%s",ROOT_NAMES[k]);snprintf(c.detail,sizeof(c.detail),"%s",ROOT_HINTS[k]);const uint8_t icons[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,16,7,16,16,7,14,9,9,17};c.icon=icons[k];return c;}}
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
    case Page::Sound:c.icon=17;snprintf(c.title,sizeof(c.title),"%s",i==0?"Buzzer":i==1?"Volume":i==2?"Voice":"Test jingle");
        if(i==0)snprintf(c.detail,sizeof(c.detail),"%s",soundSettings.enabled?"On - 2x mute":"Muted - 2x on");
        else if(i==1)snprintf(c.detail,sizeof(c.detail),"%u%% - 2x cycle",unsigned(soundSettings.volume));
        else if(i==2)snprintf(c.detail,sizeof(c.detail),"%s",soundVoiceName(soundSettings.voice));
        else snprintf(c.detail,sizeof(c.detail),"2x play 8-bit tune");break;
    case Page::Settings:c.icon=9;if(i==5){c.icon=17;snprintf(c.title,sizeof(c.title),"8-bit sound");snprintf(c.detail,sizeof(c.detail),"%s %u%%",soundSettings.enabled?soundVoiceName(soundSettings.voice):"Muted",unsigned(soundSettings.volume));}else if(i==4){snprintf(c.title,sizeof(c.title),"Motion");snprintf(c.detail,sizeof(c.detail),"%s",motionStateLabel(motionUiState()));}else if(i==3){snprintf(c.title,sizeof(c.title),"Haptics");snprintf(c.detail,sizeof(c.detail),"Feedback settings");}else if(i==0){snprintf(c.title,sizeof(c.title),"Brightness");snprintf(c.detail,sizeof(c.detail),"%s - 2x cycle",adventure.brightness==30?"Dim":adventure.brightness==90?"Normal":"Bright");}else{snprintf(c.title,sizeof(c.title),"%s",i==1?"I'm home":"I'm away");snprintf(c.detail,sizeof(c.detail),"Presence: %s",presence);}break;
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
#include "UiScreens.h"
void persistMenu(bool ok,uint32_t before,uint32_t coins,uint32_t now){
    if(!ok){toast(!work.today(localDay())?"sync clock / web app":"not available yet",now);return;}
    if(work.revision!=before){dirty=true;bool saved=savePet("button");if(work.focusPaused)life.setFocusPaused(true,millis());else life.setFocus(work.focusDeadline!=0,millis());if(pet.coins>coins)life.greet(millis());toast(saved?"saved":"save pending",millis());}
    else toast("already done",now);
}
void executeMenu(Page page,unsigned i,uint32_t now,bool confirmed=false){
    if(page==Page::Habits||page==Page::Tasks){i=listSlot(page,i);if(i==WORK_SLOTS)return;}
    const uint32_t before=work.revision,coins=pet.coins,xp=pet.xp,day=localDay();bool ok=false;
    uint32_t oldProgress=page==Page::Habits?work.habits[i].progress:0;
    if(page==Page::Reminder){int id=reminderId;bool habit=id>=int(WORK_SLOTS);unsigned slot=id<0?WORK_SLOTS:unsigned(id)%WORK_SLOTS;if(!adventure.reminders.pending(work,habit,slot,day)){clearPendingReminder();nav.enter(Page::Home,now);feedback(Effect::Soft);return;}if(i==1){if(!prefsOK||!adventure.reminders.snooze(work,id,day,utcNow())){toast("cannot snooze",now);feedback(Effect::Error);return;}work.changed();dirty=true;bool saved=savePet("snooze");feedback(saved?Effect::Click:Effect::Error);}else feedback(i==0?Effect::Click:Effect::Soft);clearPendingReminder();if(i==0){Page dest=habit?Page::Habits:Page::Tasks;unsigned ordinal=0;for(unsigned k=0;k<slot;k++)if(habit?work.habits[k].title[0]:work.tasks[k].title[0])++ordinal;nav.enter(Page::Home,now);nav.push(dest,now,ordinal);}else nav.enter(Page::Home,now);return;}
    if(page==Page::Root){nav.push(LAUNCH[i],now);feedback(Effect::Click);return;}
    unsigned groupSize=0;const Page* children=groupItems(page,groupSize);if(children&&i<groupSize){Page dest=children[i];nav.push(dest,now,dest==Page::Focus&&!work.focusDeadline&&!work.focusPaused?4:0);feedback(Effect::Click);return;}
    if(page==Page::Care){static const Action a[]={Action::Feed,Action::Pet,Action::Play,Action::Rest};if(applyAction(a[i],now))nav.enter(Page::Home,now);else toast("give bunny a moment",now);return;}
    if(page==Page::Stats||page==Page::Aquarium){nav.back(now);feedback(Effect::Soft);return;}
    if(page==Page::Help||page==Page::Bag||page==Page::Network){toast("tap next / hold back",now);feedback(Effect::Soft);return;}
    if(page==Page::Studio){if(work.focusDeadline){toast("pause focus first",now);feedback(Effect::Error);return;}life.preview(Clip(i),now);nav.enter(Page::Home,now);feedback(Effect::Click);return;}
    if(page==Page::Settings&&i==3){nav.push(Page::Haptics,now);feedback(Effect::Click);return;}
    if(page==Page::Settings&&i==4){nav.push(Page::Motion,now);feedback(Effect::Click);return;}
    if(page==Page::Settings&&i==5){nav.push(Page::Sound,now);feedback(Effect::Click);return;}
    if(page==Page::Sound){
        static uint8_t jukeIdx=0;
        if(i==3){
            static const Effect tunes[]={Effect::Celebrate,Effect::Heartbeat,Effect::Munch,Effect::FocusDone,Effect::Bite,Effect::Craft};
            static const char* tuneNames[]={"Victory tune!","Bunny purr!","Carrot crunch!","Focus melody!","Fish splash!","Craft chime!"};
            const unsigned pick=jukeIdx%6;++jukeIdx;
            if(!soundPreview(tunes[pick]))toast(soundSettings.enabled?"paused in focus":"unmute buzzer first",now);
            else toast(tuneNames[pick],now);
            return;
        }
        SoundSettings s=soundSettings;
        if(i==0)s.enabled=!s.enabled;
        else if(i==1)s.volume=s.volume>=100?25:(s.volume<50?50:(s.volume<75?75:100));
        else s.voice=uint8_t((s.voice+1)%3);
        if(!s.enabled){
            soundSettings=s;soundApply();
            if(prefsOK)saveSoundSettings(s);
            toast("buzzer muted",now);feedback(Effect::Soft);return;
        }
        if(prefsOK&&!saveSoundSettings(s)){toast("save failed",now);feedback(Effect::Error);return;}
        soundSettings=s;soundApply();
        toast(i==0?"8-bit sound on":i==1?"volume updated":soundVoiceName(s.voice),now);
        soundPreview(i==0?Effect::Celebrate:(i==2?Effect::Heartbeat:Effect::Click));
        return;
    }
    if(page==Page::Motion){
        if(i==2){motion.recenter(now);motionRig.reset();toast("centring pose",now);feedback(Effect::Click);return;}
        MotionSettings s=motionSettings;
        if(i==0)s.enabled=!s.enabled;
        else s.sensitivity=uint8_t((s.sensitivity+1)%3);
        // Turning motion off must work even if storage is unavailable.
        if(!s.enabled){motionSettings=s;applyMotionSettings();motionRig.reset();toast("motion off",now);feedback(Effect::Soft);return;}
        if(!saveMotionSettings(s)){toast("storage unavailable",now);feedback(Effect::Error);return;}
        motionSettings=s;applyMotionSettings();
        toast(i==0?"motion on":motionSensitivityName(s.sensitivity),now);feedback(Effect::Click);return;
    }
    if(page==Page::Haptics){if(i==3){if(!feedback(Effect::Knock,FeedbackSource::Preview))toast("preview unavailable",now);else toast("preview requested",now);return;}HapticSettings s=hapticSettings;if(i==0)s.enabled=!s.enabled;else if(i==1)s.intensity=s.intensity>=100?25:s.intensity<50?50:s.intensity<75?75:100;else s.profile=(s.profile+1)%3;if(!s.enabled){hapticSettings=s;hapticApply();}if(saveHapticSettings(s)){hapticSettings=s;hapticApply();toast("haptics saved",now);}else toast("save failed",now);return;}
    if(!prefsOK){toast("storage unavailable",now);feedback(Effect::Error);return;}
    if(!confirmed&&((page==Page::Shop&&!(work.owned&(1<<i)))||(page==Page::Focus&&(work.focusDeadline||work.focusPaused)&&i==1)||(page==Page::World&&!adventure.active())||(page==Page::Craft&&!(adventure.crafted&(1u<<i))&&adventure.canCraft(i)))){confirmPage=page;confirmIndex=uint8_t(i);confirmRevision=work.revision;nav.confirm(now);feedback(Effect::Click);return;}
    const char* op="setting";
    switch(page){
    case Page::Focus:op=(work.focusDeadline||work.focusPaused)?(i==1?"focusCancel":work.focusDeadline?"focusPause":"focusResume"):"focusStart";if(work.focusDeadline||work.focusPaused){if(i==1)ok=work.cancelFocus();else ok=work.focusDeadline?work.pauseFocus(utcNow()):work.resumeFocus(utcNow(),day);}else if(i<FOCUS_PRESET_COUNT&&!confirmed)ok=work.startFocus(utcNow(),day,focusMinutesForIndex(i));break;
    case Page::Habits:op="habitprogress";if(i<WORK_SLOTS){const Habit& h=work.habits[i];if(h.title[0]&&h.progress<h.target)ok=work.progressHabit(i,h.progress+1,day,pet);else if(checklistState(work,true,i)==CheckState::Done){toast("already complete",now);feedback(Effect::Soft);return;}}break;
    case Page::Tasks:op="taskFinish";if(i<WORK_SLOTS)ok=work.finishTask(i,day,pet);break;
    case Page::Quests:op=i?"weeklyClaim":"questClaim";ok=i?work.claimWeekly(day,pet):work.claim(day,pet);break;
    case Page::World:op=adventure.active()?"tripCollect":"tripStart";if(adventure.active()){ok=work.today(day)&&adventure.collect(utcNow(),pet);}else if(confirmed)ok=work.today(day)&&adventure.start(i,utcNow(),esp_random());if(ok)work.changed();break;
    case Page::Garden:op=i==3?"carrotFeed":!adventure.plots[i].deadline?"plant":utcNow()&&utcNow()>=adventure.plots[i].deadline?"harvest":"water";ok=worldAction(op,i,day);break;
    case Page::Craft:op=adventure.crafted&(1u<<i)?"craftToggle":"craft";ok=adventure.crafted&(1u<<i)?worldAction("craftToggle",i,day):confirmed&&worldAction("craft",i,day);break;
    case Page::Fishing:op=adventure.fishingDeadline?"reel":"cast";ok=worldAction(op,0,day);break;
    case Page::Games:op=adventure.gamePhase==1?"gameRecall":adventure.gamePhase==2?(i==3?"gameReset":"gameGuess"):"gameStart";if(adventure.gamePhase==1)ok=worldAction("gameRecall",0,day);else if(adventure.gamePhase==2)ok=worldAction(i==3?"gameReset":"gameGuess",i,day);else ok=worldAction("gameStart",0,day);if(ok)nav.index=0;break;
    case Page::Shop:op=work.owned&(1<<i)?"equip":"buy";ok=work.owned&(1<<i)?work.equip(i,!(work.equipped&(1<<i))):confirmed&&work.buy(i,pet);break;
    case Page::Settings:if(i==0){adventure.brightness=adventure.brightness==30?90:adventure.brightness==90?180:30;display.setContrast(adventure.brightness);work.changed();ok=true;}else{presence=i==1?"home":"away";presenceAt=millis();if(i==1)life.greet(now);toast("presence updated",now);feedback(i==1?Effect::Heartbeat:Effect::Soft);return;}break;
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
        if(!dirty&&!saveFault&&workFeedback.completed){char reward[26];if(workFeedback.coins||workFeedback.xp)snprintf(reward,sizeof(reward),"+%lu coins +%lu xp",(unsigned long)workFeedback.coins,(unsigned long)workFeedback.xp);else snprintf(reward,sizeof(reward),"nicely done");toast(reward,millis());}
        else if(!dirty&&!saveFault)toast("progress saved",millis());
    }
    if(ok&&(page==Page::Garden||page==Page::Fishing||page==Page::Games||page==Page::Craft)&&!dirty&&!saveFault){if(pet.coins>coins){char reward[26];snprintf(reward,sizeof(reward),"+%lu coins +%lu xp",(unsigned long)(pet.coins-coins),(unsigned long)(pet.xp-xp));toast(reward,millis());}else if(page==Page::Garden)toast(i==3?"yummy carrot":adventure.plots[i].deadline?(adventure.plots[i].watered?"watered":"seed planted"):"harvested",millis());else if(page==Page::Craft)toast("decoration saved",millis());}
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
    if(nav.page==Page::Confirm){if(shownPage!=nav.page||shownIndex!=nav.index){return;}bool yes=nav.index==1;nav.back(now);if(!yes)feedback(Effect::Soft);if(yes){if(confirmRevision!=work.revision){toast("changed - try again",now);feedback(Effect::Error);return;}executeMenu(confirmPage,confirmIndex,now,true);}return;}
    if(shownPage!=nav.page||shownIndex!=nav.index||shownRevision!=work.revision){toast("updated - 2x again",now);feedback(Effect::Error);return;}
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
    snprintf(b,sizeof(b),"{\"ready\":%s,\"enabled\":%s,\"armed\":%s,\"state\":\"%s\",\"tier\":%u,\"progress\":%u,\"need\":%u,\"sensitivity\":%u,\"roll\":%d,\"pitch\":%d,\"tilt\":%u,\"enter\":%d,\"exit\":%d,\"settle\":%lu,\"still\":%lu,\"rockStill\":%lu,\"autoRecenters\":%lu,\"axisLocked\":%s,\"axis\":%u,\"neutralFor\":%lu,\"event\":\"%s\",\"lifted\":%s,\"flipped\":%s,\"navAllowed\":%s,\"companionAllowed\":%s,\"samples\":%lu,\"events\":%lu,\"gated\":%lu,\"coalesced\":%lu,\"faults\":%lu}",
        motion.available()?"true":"false",motionSettings.enabled?"true":"false",c.baselineArmed()?"true":"false",
        motionStateLabel(motionUiState()),unsigned(c.armTier()),unsigned(c.baselineProgress()),unsigned(c.baselineNeed()),
        unsigned(motionSettings.sensitivity),int(c.rollAngle()),int(c.pitchAngle()),unsigned(c.tiltFromNeutral()),
        int(c.enterThreshold()),int(c.exitThreshold()),(unsigned long)c.settleWindow(),(unsigned long)c.stillFor(millis()),
        (unsigned long)c.rockStillFor(millis()),(unsigned long)c.autoRecenterCount(),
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
    server.on("/api/sound",HTTP_GET,[]{if(!auth())return;
        const auto& s=soundSettings;char b[240];
        snprintf(b,sizeof(b),"{\"ready\":%s,\"pin\":%d,\"enabled\":%s,\"web\":%s,\"ambient\":%s,\"quiet\":%s,\"volume\":%u,\"voice\":%u,\"voiceName\":\"%s\"}",
            hapticReady?"true":"false",int(POCKETPAL_BUZZER_PIN),s.enabled?"true":"false",s.web?"true":"false",
            s.ambient?"true":"false",s.quiet?"true":"false",unsigned(s.volume),unsigned(s.voice),soundVoiceName(s.voice));
        server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",b);
    });
    server.on("/api/sound",HTTP_POST,[]{if(!auth(true))return;uint32_t e=0,vol=100,v=0;
        if(!numberArg("enabled",e)||e>1||!numberArg("volume",vol)||vol<10||vol>100||!numberArg("voice",v)||v>2){
            server.send(400,"application/json","{\"error\":\"invalid sound settings\"}");return;
        }
        SoundSettings s=soundSettings;s.enabled=e!=0;s.volume=uint8_t(vol);s.voice=uint8_t(v);
        if(server.hasArg("web")){uint32_t w=0;if(!numberArg("web",w)||w>1){server.send(400,"application/json","{\"error\":\"invalid web flag\"}");return;}s.web=w!=0;}
        if(server.hasArg("ambient")){uint32_t a=0;if(!numberArg("ambient",a)||a>1){server.send(400,"application/json","{\"error\":\"invalid ambient flag\"}");return;}s.ambient=a!=0;}
        if(server.hasArg("quiet")){uint32_t q=0;if(!numberArg("quiet",q)||q>1){server.send(400,"application/json","{\"error\":\"invalid quiet flag\"}");return;}s.quiet=q!=0;}
        if(!s.enabled){soundSettings=s;soundApply();}
        if(prefsOK&&!saveSoundSettings(s)&&s.enabled){server.send(503,"application/json","{\"error\":\"storage unavailable\"}");return;}
        soundSettings=s;soundApply();if(s.enabled)soundPreview(Effect::Click);
        char b[160];snprintf(b,sizeof(b),"{\"enabled\":%s,\"volume\":%u,\"voice\":%u}",s.enabled?"true":"false",unsigned(s.volume),unsigned(s.voice));
        server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",b);
    });
    server.on("/api/sound-preview",HTTP_POST,[]{if(!auth(true))return;uint32_t i=0;
        if(!numberArg("effect",i)||!i||i>=unsigned(Effect::Count)||!soundPreview(Effect(i))){
            server.send(400,"application/json","{\"error\":\"sound preview unavailable\"}");return;
        }
        server.send(200,"application/json","{\"ok\":true}");
    });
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
    // With saved credentials the station stays alive while the setup portal is
    // served, so a router reboot or a brief dropout no longer strands the device
    // in AP mode until someone power-cycles it.
    if(ssid.length()&&WiFi.mode(WIFI_AP_STA)){
        WiFi.setSleep(false);
        if(WiFi.status()!=WL_CONNECTED)WiFi.begin(ssid.c_str(),wifiPass.c_str());
    }else{
        WiFi.mode(WIFI_OFF); delay(150);
        if(!WiFi.mode(WIFI_AP)){Serial.println("[wifi] AP mode failed");return false;}
    }
    delay(150);
    bool powerOK=WiFi.setTxPower(POCKETPAL_WIFI_TX_POWER);
    Serial.printf("[wifi] TX power configuration %s; actual=%d quarter-dBm\n",powerOK?"OK":"FAILED",int(WiFi.getTxPower()));
    IPAddress ip(192,168,4,1), mask(255,255,255,0);
    if(!WiFi.softAPConfig(ip,ip,mask)){Serial.println("[wifi] AP IP configuration failed");return false;}
    if(!WiFi.softAP(apName.c_str(),apPassword.c_str(),POCKETPAL_WIFI_CHANNEL,0,2)){Serial.println("[wifi] softAP failed");return false;}
    apReady=true;apSince=millis();manualSetupView=false;showQR=true;setupViewAt=millis();buildWifiQR();
    wifi_config_t cfg{};
    esp_err_t err=esp_wifi_get_config(WIFI_IF_AP,&cfg);
    Serial.printf("[wifi] AP ready: %s, IP %s, requested channel %d, BSSID %s\n",apName.c_str(),WiFi.softAPIP().toString().c_str(),POCKETPAL_WIFI_CHANNEL,WiFi.softAPmacAddress().c_str());
    if(err==ESP_OK)Serial.printf("[wifi] Driver config: channel=%u hidden=%u auth=%d beacon=%u ms\n",unsigned(cfg.ap.channel),unsigned(cfg.ap.ssid_hidden),int(cfg.ap.authmode),unsigned(cfg.ap.beacon_interval));
    else Serial.printf("[wifi] Driver config read failed: %d\n",int(err));
    return true;
}
void setup(){
    Serial.begin(115200);delay(750);
    pinMode(POCKETPAL_BUTTON_PIN,INPUT_PULLUP);
    Serial.printf("\n[PocketPal] Boot; reset reason=%d, free heap=%lu\n",int(esp_reset_reason()),(unsigned long)ESP.getFreeHeap());
    Serial.printf("[boot] Initializing ST7735 TFT 160x128 native 1:1 (SPI=%lu Hz)\n",(unsigned long)POCKETPAL_TFT_SPI_HZ);delay(50);display.begin();display.setContrast(90);
    // The boot log showed esp32-hal-i2c bringing the master up at 100000 Hz even
    // though U8g2 was told to use 400 kHz, so a full SH1106 frame cost ~30 ms
    // (measured avg_us=30701) and crowded the 50 Hz motion window. Re-assert the
    // documented clock on the shared bus; set POCKETPAL_I2C_SET_CLOCK=0 to A/B it.
    Wire.begin(POCKETPAL_SDA, POCKETPAL_SCL);
    #if POCKETPAL_I2C_SET_CLOCK
    Wire.setClock(POCKETPAL_I2C_HZ);
    Serial.printf("[boot] Shared I2C master requested at %lu Hz\n",(unsigned long)POCKETPAL_I2C_HZ);
    #endif
    // The MPU6050 shares the OLED's already-initialized I2C bus. It is optional:
    // a missing sensor must never prevent normal PocketPal startup.
    if(motion.begin(Wire))Serial.println("[motion] transport up on shared I2C bus; gestures arm after the neutral pose is acquired");
    else Serial.println("[motion] MPU6050 unavailable; clicky button controls remain active");
    applyMotionSettings();
    Serial.println("[boot] Opening preferences");prefsOK=prefs.begin("pocketpal",false);if(prefsOK){loadPet();loadHapticSettings();loadSoundSettings();loadMotionSettings();apPassword=prefs.getString("admin","");ssid=prefs.getString("ssid","");wifiPass=prefs.getString("wifi-pass","");}
    else {saveFault=true;Serial.println("[boot] Preferences unavailable; setup will not persist");}
    display.setContrast(adventure.brightness);
    if(apPassword.length()!=16){char b[17];snprintf(b,sizeof(b),"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());apPassword=b;if(prefsOK)prefs.putString("admin",apPassword);}
    char name[24];snprintf(name,sizeof(name),"PocketPal-%04X",unsigned(ESP.getEfuseMac()&0xffff));apName=name;
    WiFi.persistent(false);
    if(ssid.length()){
        Serial.println("[wifi] Saved network found; trying station mode");
        WiFi.mode(WIFI_STA);WiFi.setTxPower(POCKETPAL_WIFI_TX_POWER);WiFi.setSleep(false);WiFi.begin(ssid.c_str(),wifiPass.c_str());uint32_t start=millis();while(WiFi.status()!=WL_CONNECTED&&uint32_t(millis()-start)<15000){display.clearBuffer();display.setFont(u8g2_font_5x7_tr);display.drawStr(0,20,"connecting wi-fi...");display.sendBuffer();delay(250);}
    }
    if(WiFi.status()!=WL_CONNECTED){Serial.printf("[wifi] No station connection; status=%d\n",int(WiFi.status()));startSetupAP();}
    else{MDNS.begin("pocketpal");MDNS.addService("http","tcp",80);Serial.printf("[wifi] Home Wi-Fi connected: %s (setup AP off)\n",WiFi.localIP().toString().c_str());}
    if(esp_reset_reason()==ESP_RST_BROWNOUT||!prefsOK){hapticSettings.enabled=false;soundSettings.enabled=false;Serial.println("[feedback] disabled after brownout");}
    hapticBegin();if(!setupMode&&soundSettings.enabled&&!work.focusDeadline)soundPreview(Effect::Heartbeat);weatherBegin();life.begin(millis(),esp_random());if(work.focusPaused)life.setFocusPaused(true,millis());else life.setFocus(work.focusDeadline!=0,millis());routes();lastMinute=lastSave=lastRetry=millis();render();nextFrameUs=micros()+POCKETPAL_FRAME_US;
}
void loop(){
    server.handleClient();uint32_t now=millis();pollButton(now);now=millis();
    // Where the input policy lives now. Setup mode blocks all motion; an active or
    // paused focus session blocks navigation but keeps companion reactions. Both are
    // counted inside MotionCore, so serial can distinguish "not recognised" from
    // "recognised but not allowed" instead of silently discarding it.
    applyMotionSettings();
    motion.setCompanionAllowed(!setupMode);
    motion.setNavigationAllowed(!setupMode&&(!work.focusDeadline||nav.page==Page::Focus||nav.page==Page::Confirm));
    motion.tick(now);
    motion.report(now);
    {
        // Guidance, not decoration: the arm cue fires the instant either axis passes
        // the threshold (so the user knows the device has taken the input and only
        // needs to hold), and a blocked tilt is audible instead of silently ignored.
        const MotionCore& mc=motion.state();
        const bool readyState=motionUiState()==MotionInputState::Ready;
        const float th=mc.enterThreshold();
        const bool hot=readyState&&(fabsf(mc.rollAngle())>=th||fabsf(mc.pitchAngle())>=th);
        static bool armedCue=false;static uint32_t cueAt=0;
        if(hot&&!armedCue&&uint32_t(now-cueAt)>=180u){armedCue=true;cueAt=now;feedback(Effect::TiltArm,FeedbackSource::Ambient);}
        else if(!hot)armedCue=false;
        static uint32_t seenGates=0,gatedAt=0;
        const uint32_t gates=mc.gateCount();
        if(gates!=seenGates){seenGates=gates;if(uint32_t(now-gatedAt)>=1200u){gatedAt=now;feedback(Effect::TiltBlocked,FeedbackSource::Ambient);}}
    }
    for(MotionEvent event=motion.takeEvent();event!=MotionEvent::None;event=motion.takeEvent()){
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
            feedback(Effect::TiltStep,FeedbackSource::Ambient);continue;
        }
        if(event==MotionEvent::Tap){
            if(nav.page==Page::Home&&!work.focusDeadline)
                life.preview(motion.state().rollAngle()>=0.0f?Clip::EarRight:Clip::EarLeft,now);
            if(nav.page==Page::Home||nav.page==Page::Motion)
                feedback(Effect::TiltStep,FeedbackSource::Ambient);
            continue;
        }
        if(event==MotionEvent::TiltLeft||event==MotionEvent::TiltRight){
            if(nav.page==Page::Home){
                if(event==MotionEvent::TiltRight){
                    focusDialAnim.reset();
                    focusHoldStepAt=now+600u;
                    nav.push(Page::Focus,now,work.focusDeadline||work.focusPaused?0:FOCUS_DEFAULT_INDEX);
                }else{
                    nav.push(Page::Tasks,now,0);
                }
                feedback(Effect::Knock,FeedbackSource::Ambient);continue;
            }else if(nav.page==Page::Focus&&!work.focusDeadline&&!work.focusPaused){
                // Non-wrapping mechanical stops at 5 min and 120 min on the Focus Dial.
                focusHoldStepAt=now+420u;
                if(event==MotionEvent::TiltRight){
                    if(unsigned(nav.index)+1<FOCUS_PRESET_COUNT){++nav.index;nav.changedAt=nav.lastInput=now;feedback(Effect::TiltStep,FeedbackSource::Ambient);}
                    else{nav.lastInput=now;feedback(Effect::Soft,FeedbackSource::Ambient);}
                }else{
                    if(nav.index>0){--nav.index;nav.changedAt=nav.lastInput=now;feedback(Effect::TiltStep,FeedbackSource::Ambient);}
                    else{nav.lastInput=now;feedback(Effect::Soft,FeedbackSource::Ambient);}
                }
                continue;
            }else if(nav.page!=Page::Reminder){
                focusHoldStepAt=now+440u;
                unsigned count=menuCount(nav.page);
                if(count){
                    if(event==MotionEvent::TiltRight)nav.next(count,now);
                    else {nav.index=uint8_t((nav.index+count-1)%count);nav.changedAt=nav.lastInput=now;}
                }
            }
            feedback(Effect::TiltStep,FeedbackSource::Ambient);continue;
        }
        if(event==MotionEvent::TiltBack){
            if(nav.page!=Page::Home&&nav.page!=Page::Motion){
                nav.back(now);feedback(Effect::Soft,FeedbackSource::Ambient);
            }
            continue;
        }
        if(event==MotionEvent::TiltForward||event==MotionEvent::DoubleTap){
            if(nav.page==Page::Motion){
                feedback(Effect::Click,FeedbackSource::Ambient);continue;
            }
            // Motion-first Focus: forward tilt or double-tap starts/pauses/resumes directly!
            if(nav.page==Page::Focus){
                shownPage=nav.page;shownIndex=nav.index;shownRevision=work.revision;
                executeMenu(Page::Focus,nav.index,now);
                continue;
            }
            if(nav.page==Page::Confirm&&confirmPage==Page::Focus){
                const bool yes=nav.index==1;
                nav.back(now);
                if(!yes)feedback(Effect::Soft,FeedbackSource::Ambient);
                else if(confirmRevision==work.revision)executeMenu(confirmPage,confirmIndex,now,true);
                else{toast("changed - try again",now);feedback(Effect::Error,FeedbackSource::Ambient);}
                continue;
            }
            if(nav.page==Page::Home){
                if(reminderId>=0)nav.push(Page::Reminder,now);
                else nav.push(Page::TodayGroup,now,0);
            }else if(nav.page==Page::Root&&nav.index<4){
                nav.push(LAUNCH[nav.index],now);
            }else if(nav.page==Page::Settings&&(nav.index>=3&&nav.index<=5)){
                nav.push(nav.index==3?Page::Haptics:(nav.index==4?Page::Motion:Page::Sound),now);
            }else if(nav.page==Page::Studio&&!work.focusDeadline){
                life.preview(Clip(nav.index<uint8_t(Clip::Count)?nav.index:0),now);
                nav.enter(Page::Home,now);
            }else if(nav.page==Page::Stats||nav.page==Page::Aquarium){
                nav.back(now);
            }else{
                unsigned count=0;const Page* children=groupItems(nav.page,count);
                if(children&&nav.index<count){
                    Page dest=children[nav.index];
                    if(dest==Page::Focus){focusDialAnim.reset();focusHoldStepAt=now+500u;}
                    nav.push(dest,now,dest==Page::Focus&&!work.focusDeadline&&!work.focusPaused?FOCUS_DEFAULT_INDEX:0);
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
    // Hold-to-glide scrub on Focus Dial and long lists (Studio, Bag, Checklists, Settings):
    // holding a settled roll tilt past enterThreshold() steps smoothly without fighting MotionCore.
    if(nav.page!=Page::Home&&nav.page!=Page::Confirm&&nav.page!=Page::Reminder&&nav.page!=Page::Motion&&motionUiState()==MotionInputState::Ready){
        const MotionCore& mc=motion.state();
        const unsigned cnt=menuCount(nav.page);
        if(cnt>=3&&mc.navigationAxis()==1&&mc.stillFor(now)>=420u&&fabsf(mc.rollAngle())>=mc.enterThreshold()){
            if(int32_t(now-focusHoldStepAt)>=0){
                focusHoldStepAt=now+(fabsf(mc.rollAngle())>=mc.enterThreshold()+10.0f?135u:225u);
                if(nav.page==Page::Focus&&!work.focusDeadline&&!work.focusPaused){
                    if(mc.rollAngle()>0.0f&&unsigned(nav.index)+1<cnt){
                        ++nav.index;nav.changedAt=nav.lastInput=now;feedback(Effect::TiltStep,FeedbackSource::Ambient);
                    }else if(mc.rollAngle()<0.0f&&nav.index>0){
                        --nav.index;nav.changedAt=nav.lastInput=now;feedback(Effect::TiltStep,FeedbackSource::Ambient);
                    }
                }else{
                    if(mc.rollAngle()>0.0f)nav.next(cnt,now);
                    else{nav.index=uint8_t((nav.index+cnt-1)%cnt);nav.changedAt=nav.lastInput=now;}
                    feedback(Effect::TiltStep,FeedbackSource::Ambient);
                }
            }
        }
    }
    if(!clockStarted&&WiFi.status()==WL_CONNECTED){configTime(0,0,"pool.ntp.org","time.nist.gov");clockStarted=true;}
    if(uint32_t(now-presenceAt)>=12u*60u*60u*1000u){presence="Unknown";presenceAt=now;}
    tickWork();tickWeather();
    {
        // Section change: one short blip so moving between screens is heard, not
        // only seen. Rate-limited so a fast scroll cannot machine-gun it.
        static uint8_t lastPageSeen=255;static uint32_t navAt=0;
        if(uint8_t(nav.page)!=lastPageSeen){
            lastPageSeen=uint8_t(nav.page);
            if(!setupMode&&uint32_t(millis()-navAt)>=140u){navAt=millis();feedback(Effect::Nav,FeedbackSource::Ambient);}
        }
    }
    nav.tick(millis());
    life.tick(pet,millis(),nightTime());
    if(uint32_t(now-lastDiagnostic)>=5000){lastDiagnostic=now;Serial.printf("[animation] frames=%lu transfers=%lu unchanged=%lu rects=%lu px=%lu avg_us=%lu peak_us=%lu missed=%lu spicfg=%lu i2ccfg=%lu\n",(unsigned long)displayFrames,(unsigned long)displayTransfers,(unsigned long)displaySkipped,(unsigned long)displayRects,(unsigned long)displayPixels,(unsigned long)(displayTransfers?displayMicros/displayTransfers:0),(unsigned long)displayPeak,(unsigned long)missedFrames,(unsigned long)POCKETPAL_TFT_SPI_HZ,(unsigned long)POCKETPAL_I2C_HZ);missedFrames=0;displayFrames=displayTransfers=displaySkipped=displayMicros=displayPeak=displayRects=displayPixels=0;Serial.printf("[status] uptime=%lus heap=%lu mode=%d STA=%d AP=%s clients=%u IP=%s\n",(unsigned long)(now/1000),(unsigned long)ESP.getFreeHeap(),int(WiFi.getMode()),int(WiFi.status()),apReady?"ready":"off",unsigned(WiFi.softAPgetStationNum()),(setupMode?WiFi.softAPIP():WiFi.localIP()).toString().c_str());}if(restarting&&uint32_t(now-restartAt)>1000){hapticSettings.enabled=false;soundSettings.enabled=false;hapticApply();soundApply();ESP.restart();}
    if(uint32_t(now-lastMinute)>=60000){lastMinute+=60000;pet.minute();dirty=true;}
    if(dirty&&uint32_t(millis()-lastSave)>=(saveFault?5000u:60000u))savePet(saveFault?"retry":"periodic");
    if(setupMode){
        if(!apReady&&uint32_t(now-lastRetry)>=10000){startSetupAP();lastRetry=millis();}
        else if(apReady&&ssid.length()&&uint32_t(now-lastStaRetry)>=30000){
            lastStaRetry=now;
            if(WiFi.status()==WL_CONNECTED){
                // The home network came back on its own: leave setup mode instead of
                // demanding a re-provision. The portal then answers on the station IP.
                Serial.printf("[wifi] Station recovered while AP was up: %s; leaving setup mode\n",WiFi.localIP().toString().c_str());
                setupMode=false;WiFi.softAPdisconnect(true);WiFi.mode(WIFI_STA);
                MDNS.begin("pocketpal");MDNS.addService("http","tcp",80);
                disconnected=false;
            }else WiFi.begin(ssid.c_str(),wifiPass.c_str());
        }
        // No client ever joined a recovery AP: restart rather than sit unreachable.
        if(apReady&&uint32_t(now-apSince)>=15u*60u*1000u&&WiFi.softAPgetStationNum()==0){
            Serial.println("[wifi] Recovery AP idle for 15 min; restarting to retry the saved network");
            ESP.restart();
        }
    }else if(WiFi.status()!=WL_CONNECTED){
        if(!disconnected){disconnected=true;disconnectedAt=now;Serial.println("[wifi] Station disconnected");}
        // Keep retrying the saved network first: a short dropout must not spawn an AP.
        if(uint32_t(now-disconnectedAt)>=180000){Serial.println("[wifi] Falling back to setup AP");startSetupAP();lastRetry=millis();}
        else if(uint32_t(now-lastRetry)>=10000){lastRetry=now;WiFi.begin(ssid.c_str(),wifiPass.c_str());}
    }else{disconnected=false;}
    const uint32_t us=micros();
    if(int32_t(us-nextFrameUs)>=0){
        const uint32_t late=us-nextFrameUs,slots=late/POCKETPAL_FRAME_US;
        missedFrames+=slots;nextFrameUs+=(slots+1)*POCKETPAL_FRAME_US;render();
    }
    delay(1);
}
