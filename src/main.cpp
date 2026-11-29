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
String apPassword, ssid, wifiPass, apName;
// Public development defaults for local web login only.
static const char WEB_USER[] = "sahoor";
static const char WEB_PASSWORD[] = "1209";
bool setupMode=false, apReady=false, dirty=false, restarting=false, prefsOK=false, acted=false;
uint32_t disconnectedAt=0; bool disconnected=false;
uint32_t lastDiagnostic=0;
uint32_t lastFrame=0,lastMinute=0,lastSave=0,lastAction=0,restartAt=0,lastRetry=0;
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
    acted=true;lastAction=now;Pet previous=pet;pet.act(action);reaction=action;reactionAt=now;reacting=true;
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
struct LegacySave { uint32_t magic; Pet data; };
const char* const SAVE_KEYS[]={"pet-v2-a","pet-v2-b"};
bool readSave(int slot,Pet& out,uint32_t& seq){
    const char* key=SAVE_KEYS[slot];
    if(!prefs.isKey(key))return false;
    uint8_t bytes[SAVE_SIZE];
    if(prefs.getBytesLength(key)!=SAVE_SIZE||prefs.getBytes(key,bytes,sizeof(bytes))!=sizeof(bytes)||!decodeSave(bytes,sizeof(bytes),out,seq)){
        Serial.printf("[save] Invalid slot %s; ignoring\n",key);return false;
    }
    return true;
}
bool savePet(const char* reason){
    lastSave=millis();
    if(!prefsOK){saveFault=true;Serial.println("[save] FAILED: NVS unavailable");return false;}
    const int slot=activeSaveSlot==0?1:0;
    const uint32_t next=saveGeneration+1;
    uint8_t bytes[SAVE_SIZE],verify[SAVE_SIZE];
    encodeSave(pet,next,bytes);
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
    const bool va=readSave(0,a,sa),vb=readSave(1,b,sb);
    if(va||vb){
        activeSaveSlot=vb&&(!va||newerSave(sb,sa))?1:0;
        pet=activeSaveSlot==0?a:b;saveGeneration=activeSaveSlot==0?sa:sb;
        Serial.printf("[save] RESTORED slot=%s gen=%lu bond=%u age=%lu happiness=%u energy=%u fullness=%u\n",SAVE_KEYS[activeSaveSlot],(unsigned long)saveGeneration,unsigned(pet.bond),(unsigned long)pet.ageMinutes,unsigned(pet.happiness),unsigned(pet.energy),unsigned(pet.fullness));
        return;
    }
    if(prefs.isKey("pet-v1")){
        LegacySave old{};
        if(prefs.getBytesLength("pet-v1")==sizeof(old)&&prefs.getBytes("pet-v1",&old,sizeof(old))==sizeof(old)&&old.magic==0x50504C31u&&old.data.valid()){
            pet=old.data;dirty=true;Serial.printf("[save] RESTORED legacy bond=%u age=%lu\n",unsigned(pet.bond),(unsigned long)pet.ageMinutes);savePet("migration");return;
        }
        Serial.println("[save] Legacy save invalid or incompatible");
    }
    Serial.println("[save] No valid save; starting with default pet");
    // Keep the legacy key intact, even after a successful migration.
    dirty=true;savePet("initial");
}
void drawRabbit(int x,int y,bool blink){
    display.drawBox(x+4,y,5,19); display.drawBox(x+15,y,5,19);
    display.drawRBox(x,y+15,24,20,4);display.drawBox(x+3,y+33,7,4);display.drawBox(x+15,y+33,7,4);display.drawRBox(x+23,y+25,5,7,2);
    display.setDrawColor(0);display.drawVLine(x+6,y+3,12);display.drawVLine(x+17,y+3,12);
    if(blink||pet.mood()==Mood::Sleepy){display.drawHLine(x+5,y+22,4);display.drawHLine(x+15,y+22,4);}else{display.drawBox(x+5,y+20,3,5);display.drawBox(x+15,y+20,3,5);}display.drawHLine(x+10,y+29,4);display.setDrawColor(1);
}
void render(){
    display.clearBuffer(); display.setFont(u8g2_font_5x7_tr); uint32_t now=millis();
    if(setupMode&&!apReady){display.drawStr(0,10,"WI-FI AP FAILED");display.drawStr(0,24,"Retrying setup...");display.drawStr(0,38,"Check serial log");}
    else if(setupMode&&qrReady&&(manualSetupView?showQR:uint32_t(now-setupViewAt)%28000<20000)){drawSetupQR();}
    else if(setupMode){display.drawStr(0,7,"JOIN WI-FI:");display.drawStr(0,17,apName.c_str());display.drawStr(0,28,"Wi-Fi password:");display.drawStr(0,38,apPassword.c_str());display.drawStr(0,49,"Open 192.168.4.1");display.drawStr(0,60,"Web: sahoor / 1209");}
    else {
        display.drawFrame(6,8,31,23);display.drawVLine(21,8,23);display.drawHLine(6,19,31);display.drawCircle(29,14,3);
        display.drawHLine(0,52,128);display.drawFrame(98,36,24,16);display.drawVLine(110,36,16);display.drawFrame(9,44,11,8);display.drawVLine(14,30,14);display.drawLine(14,36,8,31);display.drawLine(14,34,21,28);
        bool active=reacting && uint32_t(now-reactionAt)<2600; if(!active)reacting=false;
        int x=48+int((now/1800)%9);int y=15;
        if(active&&reaction==Action::Play)y-=int((now/150)%4)*2;
        if(active&&reaction==Action::Rest)y+=2;
        drawRabbit(x,y,(now%5000)<180);
        if(active){const char* msg=reaction==Action::Feed?"Yum!":reaction==Action::Pet?"<3":reaction==Action::Play?"Hop!":"Zzz";display.drawStr(83,12,msg);}
        else display.drawStr(83,12,moodName(pet.mood()));
        String ip=WiFi.status()==WL_CONNECTED?WiFi.localIP().toString():"Wi-Fi reconnecting";display.drawStr(0,63,ip.c_str());
    }
    display.sendBuffer();
}
bool auth(bool mutation=false){
    if(!server.authenticate(WEB_USER,WEB_PASSWORD)){server.requestAuthentication();return false;}
    if(mutation&&server.header("X-PocketPal")!="1"){server.send(403,"application/json","{\"error\":\"header required\"}");return false;}return true;
}
void sendState(){char json[320];snprintf(json,sizeof(json),"{\"happiness\":%u,\"energy\":%u,\"fullness\":%u,\"bond\":%u,\"mood\":\"%s\",\"ageMinutes\":%lu,\"saveStatus\":\"%s\",\"saveGeneration\":%lu}",unsigned(pet.happiness),unsigned(pet.energy),unsigned(pet.fullness),unsigned(pet.bond),moodName(pet.mood()),(unsigned long)pet.ageMinutes,(!prefsOK||saveFault)?"error":dirty?"pending":"saved",(unsigned long)saveGeneration);server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",json);}
void routes(){
    const char* headers[]={"X-PocketPal"};server.collectHeaders(headers,1);
    server.on("/",HTTP_GET,[]{if(auth()){server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html; charset=utf-8",PORTAL);}});
    server.on("/api/state",HTTP_GET,[]{if(auth())sendState();});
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
    Serial.println("[boot] Initializing OLED");display.begin();display.setContrast(90);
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
    routes();lastMinute=lastSave=lastFrame=lastRetry=millis();render();
}
void loop(){
    server.handleClient();uint32_t now=millis();pollFSR(now);
    if(uint32_t(now-lastDiagnostic)>=5000){lastDiagnostic=now;Serial.printf("[status] uptime=%lus heap=%lu mode=%d STA=%d AP=%s clients=%u IP=%s\n",(unsigned long)(now/1000),(unsigned long)ESP.getFreeHeap(),int(WiFi.getMode()),int(WiFi.status()),apReady?"ready":"off",unsigned(WiFi.softAPgetStationNum()),(setupMode?WiFi.softAPIP():WiFi.localIP()).toString().c_str());}if(restarting&&uint32_t(now-restartAt)>1000)ESP.restart();
    if(uint32_t(now-lastMinute)>=60000){lastMinute+=60000;pet.minute();dirty=true;}
    if(dirty&&uint32_t(now-lastSave)>=(saveFault?5000u:60000u))savePet(saveFault?"retry":"periodic");
    if(setupMode){
        if(!apReady&&uint32_t(now-lastRetry)>=10000){startSetupAP();lastRetry=millis();}
    }else if(WiFi.status()!=WL_CONNECTED){
        if(!disconnected){disconnected=true;disconnectedAt=now;Serial.println("[wifi] Station disconnected");}
        if(uint32_t(now-disconnectedAt)>=60000){Serial.println("[wifi] Falling back to setup AP");startSetupAP();lastRetry=millis();}
        else if(uint32_t(now-lastRetry)>=15000){lastRetry=now;WiFi.reconnect();}
    }else{disconnected=false;}
    if(uint32_t(now-lastFrame)>=125){lastFrame=now;render();}delay(2);
}
