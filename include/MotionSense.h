#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <math.h>

namespace pocketpal {

// Optional MPU6050 / GY-521 input. Uses the caller's existing Wire instance;
// it never calls Wire.begin() and therefore cannot steal I2C ownership from OLED.
enum class MotionEvent : uint8_t {
    None, TiltLeft, TiltRight, TiltForward, TiltBack,
    Pickup, PutDown, FlipOver, Unflip, Tap, DoubleTap, Shake
};

struct MotionReading {
    float ax=0, ay=0, az=0;
    float gx=0, gy=0, gz=0;
    float roll=0, pitch=0;
    bool valid=false;
};

class MotionSense {
public:
    static constexpr uint8_t Address=0x68;
    static constexpr uint32_t SampleIntervalMs=20;
    static constexpr float TiltEnterDeg=14.0f;
    static constexpr float TiltExitDeg=7.0f;

private:
    TwoWire* bus=nullptr;
    uint8_t address=Address;
    bool ready=false, calibrated=false, lifted=false, flipped=false, baselineSet=false;
    uint8_t baselineSamples=0;
    float baselineX=0, baselineY=0, baselineZ=0;
    uint8_t readErrors=0;
    uint32_t lastSample=0, lastEvent=0, stillSince=0, movementSince=0, lastMovementAt=0;
    float axBias=0, ayBias=0, azBias=0, gxBias=0, gyBias=0, gzBias=0;
    float gravX=0, gravY=0, gravZ=1, baseRoll=0, basePitch=0;
    float prevMagnitude=1.0f, shakeEnergy=0;
    uint32_t tapAt=0;
    uint8_t tapCount=0;
    int8_t tiltState=0, pitchState=0;
    MotionReading reading{};
    MotionEvent pending=MotionEvent::None;

    bool writeReg(uint8_t reg,uint8_t value) {
        bus->beginTransmission(address); bus->write(reg); bus->write(value);
        return bus->endTransmission()==0;
    }
    bool readBytes(uint8_t reg,uint8_t* dst,size_t count) {
        bus->beginTransmission(address); bus->write(reg);
        if(bus->endTransmission(false)!=0)return false;
        size_t got=bus->requestFrom(address,uint8_t(count),uint8_t(true));
        if(got!=count)return false;
        for(size_t i=0;i<count;i++)dst[i]=uint8_t(bus->read());
        return true;
    }
    static int16_t signed16(const uint8_t* p) {
        return int16_t((uint16_t(p[0])<<8)|p[1]);
    }
    bool readRaw(MotionReading& out) {
        uint8_t b[14];
        if(!readBytes(0x3B,b,sizeof(b)))return false;
        out.ax=float(signed16(b))/16384.0f-axBias;
        out.ay=float(signed16(b+2))/16384.0f-ayBias;
        out.az=float(signed16(b+4))/16384.0f-azBias;
        out.gx=float(signed16(b+8))/131.0f-gxBias;
        out.gy=float(signed16(b+10))/131.0f-gyBias;
        out.gz=float(signed16(b+12))/131.0f-gzBias;
        out.valid=true;return true;
    }
    void emit(MotionEvent e,uint32_t now) {
        if(pending==MotionEvent::None&&uint32_t(now-lastEvent)>=180){
            pending=e;lastEvent=now;
        }
    }
    void updateOrientation(const MotionReading& s,uint32_t now) {
        constexpr float alpha=0.92f;
        gravX=alpha*gravX+(1.0f-alpha)*s.ax;
        gravY=alpha*gravY+(1.0f-alpha)*s.ay;
        gravZ=alpha*gravZ+(1.0f-alpha)*s.az;
        const float norm=sqrtf(gravX*gravX+gravY*gravY+gravZ*gravZ);
        if(norm>0.2f){gravX/=norm;gravY/=norm;gravZ/=norm;}
        const float rawRoll=atan2f(gravY,gravZ)*57.2957795f;
        const float rawPitch=atan2f(-gravX,sqrtf(gravY*gravY+gravZ*gravZ))*57.2957795f;
        const float magnitude=sqrtf(s.ax*s.ax+s.ay*s.ay+s.az*s.az);
        // Do not establish the neutral pose from a transient boot sample. Require
        // 24 consecutive still samples (~480 ms at 50 Hz), otherwise restart.
        if(!baselineSet){
            const bool stationary=fabsf(magnitude-1.0f)<0.12f&&
                fabsf(s.gx)<8.0f&&fabsf(s.gy)<8.0f&&fabsf(s.gz)<8.0f;
            if(!stationary){baselineSamples=0;baselineX=baselineY=baselineZ=0;return;}
            baselineX+=gravX;baselineY+=gravY;baselineZ+=gravZ;
            if(++baselineSamples<24)return;
            const float bx=baselineX/float(baselineSamples);
            const float by=baselineY/float(baselineSamples);
            const float bz=baselineZ/float(baselineSamples);
            baseRoll=atan2f(by,bz)*57.2957795f;
            basePitch=atan2f(-bx,sqrtf(by*by+bz*bz))*57.2957795f;
            baselineSet=true;
            stillSince=now;
            return;
        }
        reading.roll=rawRoll-baseRoll;
        reading.pitch=rawPitch-basePitch;
        const bool moving=fabsf(magnitude-1.0f)>0.22f||
            fabsf(s.gx)>45.0f||fabsf(s.gy)>45.0f||fabsf(s.gz)>45.0f;
        if(moving){if(!movementSince)movementSince=now;lastMovementAt=now;stillSince=0;}
        else {movementSince=0;if(!stillSince)stillSince=now;}

        // This is inferred presence, not reliable grip detection. Keep a short
        // movement history so the held orientation can settle before pickup fires.
        const bool stableHeld=fabsf(reading.pitch)>24.0f||fabsf(reading.roll)>24.0f;
        if(!lifted&&stableHeld&&lastMovementAt&&uint32_t(now-lastMovementAt)<1200&&
           uint32_t(now-lastMovementAt)>120){
            lifted=true;emit(MotionEvent::Pickup,now);
        }
        if(lifted&&stillSince&&uint32_t(now-stillSince)>900&&
           fabsf(reading.pitch)<12.0f&&fabsf(reading.roll)<12.0f){
            lifted=false;emit(MotionEvent::PutDown,now);
        }

        const bool upsideDown=gravZ< -0.72f;
        if(upsideDown&&!flipped&&stillSince&&uint32_t(now-stillSince)>350){
            flipped=true;emit(MotionEvent::FlipOver,now);
        } else if(!upsideDown&&flipped&&gravZ> -0.25f){
            flipped=false;emit(MotionEvent::Unflip,now);
        }

        // Require a brief settled pose before translating orientation into
        // navigation. Picking up or moving the enclosure must not browse menus.
        const bool settled=stillSince&&uint32_t(now-stillSince)>=120;
        if(settled){
            const int8_t next=(reading.roll>TiltEnterDeg)?1:
                (reading.roll< -TiltEnterDeg)?-1:
                (fabsf(reading.roll)<TiltExitDeg?0:tiltState);
            if(next!=tiltState){
                tiltState=next;
                if(next==1)emit(MotionEvent::TiltRight,now);
                else if(next==-1)emit(MotionEvent::TiltLeft,now);
            }
            const int8_t nextPitch=(reading.pitch>TiltEnterDeg)?1:
                (reading.pitch< -TiltEnterDeg)?-1:
                (fabsf(reading.pitch)<TiltExitDeg?0:pitchState);
            if(nextPitch!=pitchState){
                pitchState=nextPitch;
                if(nextPitch==1)emit(MotionEvent::TiltBack,now);
                else if(nextPitch==-1)emit(MotionEvent::TiltForward,now);
            }
        }

        // Acceleration transients approximate taps; enclosure tuning is mandatory.
        const float delta=fabsf(magnitude-prevMagnitude);
        if(delta>0.85f&&uint32_t(now-lastEvent)>180){
            if(tapCount&&uint32_t(now-tapAt)<=320){tapCount=0;emit(MotionEvent::DoubleTap,now);}
            else {tapCount=1;tapAt=now;emit(MotionEvent::Tap,now);}
        } else if(tapCount&&uint32_t(now-tapAt)>320)tapCount=0;

        shakeEnergy=0.82f*shakeEnergy+0.18f*(fabsf(s.gx)+fabsf(s.gy)+fabsf(s.gz));
        if(shakeEnergy>115.0f&&uint32_t(now-lastEvent)>700){
            shakeEnergy=0;emit(MotionEvent::Shake,now);
        }
        prevMagnitude=magnitude;
    }

public:
    bool begin(TwoWire& wire,uint8_t addr=Address) {
        bus=&wire;address=addr;ready=false;pending=MotionEvent::None;readErrors=0;
        baselineSet=false;baselineSamples=0;baselineX=baselineY=baselineZ=0;
        lastMovementAt=0;lifted=false;flipped=false;tiltState=pitchState=0;
        tapCount=0;shakeEnergy=0;reading=MotionReading{};
        // GY-521 boards normally use 0x68, but AD0 can be pulled high for 0x69.
        // Probe both addresses so a valid board is not silently missed.
        const uint8_t candidates[2]={addr,uint8_t(addr==0x68?0x69:0x68)};
        bool acknowledged=false;
        for(uint8_t candidate:candidates){
            bus->beginTransmission(candidate);
            if(bus->endTransmission()==0){address=candidate;acknowledged=true;break;}
        }
        if(!acknowledged){
            Serial.printf("[motion] No I2C ACK at 0x%02X or 0x%02X; check VCC/GND/SDA/SCL and shared-bus wiring\\n",candidates[0],candidates[1]);
            return false;
        }
        uint8_t who=0;
        if(!readBytes(0x75,&who,1)){
            Serial.printf("[motion] ACK at 0x%02X but WHO_AM_I read failed\\n",address);
            return false;
        }
        if(who!=0x68){
            Serial.printf("[motion] Device at 0x%02X returned WHO_AM_I=0x%02X (expected 0x68)\\n",address,who);
            return false;
        }
        if(!writeReg(0x6B,0x01)||!writeReg(0x1C,0x00)||
           !writeReg(0x1B,0x00)||!writeReg(0x1A,0x03)){
            Serial.printf("[motion] MPU6050 at 0x%02X responded but configuration failed\\n",address);
            return false;
        }
        delay(100);
        ready=true;lastSample=millis();
        Serial.printf("[motion] MPU6050 initialized at I2C 0x%02X\\n",address);
        return true;
    }
    bool available()const{return ready;}
    bool isCalibrated()const{return calibrated;}
    const MotionReading& latest()const{return reading;}

    // Calibration assumes a flat, still device. No persistence or V8 changes.
    bool calibrate(uint8_t samples=32) {
        if(!ready||samples<8)return false;
        float sums[6]={};
        for(uint8_t i=0;i<samples;i++){
            MotionReading s;if(!readRaw(s))return false;
            const float mag=sqrtf(s.ax*s.ax+s.ay*s.ay+s.az*s.az);
            if(fabsf(mag-1.0f)>0.18f||fabsf(s.gx)>8||fabsf(s.gy)>8||fabsf(s.gz)>8)return false;
            sums[0]+=s.ax;sums[1]+=s.ay;sums[2]+=s.az;
            sums[3]+=s.gx;sums[4]+=s.gy;sums[5]+=s.gz;
            delay(3);
        }
        axBias=sums[0]/samples;ayBias=sums[1]/samples;
        azBias=sums[2]/samples-(sums[2]>=0?1.0f:-1.0f);
        gxBias=sums[3]/samples;gyBias=sums[4]/samples;gzBias=sums[5]/samples;
        calibrated=true;return true;
    }

    // Call from loop(); samples at 50 Hz without waiting for the next sample.
    void tick(uint32_t now) {
        if(!ready||uint32_t(now-lastSample)<SampleIntervalMs)return;
        lastSample=now;MotionReading s;
        if(!readRaw(s)){
            if(++readErrors>=5){ready=false;reading.valid=false;}
            return;
        }
        readErrors=0;
        updateOrientation(s,now);
        reading.ax=s.ax;reading.ay=s.ay;reading.az=s.az;
        reading.gx=s.gx;reading.gy=s.gy;reading.gz=s.gz;reading.valid=true;
    }
    MotionEvent takeEvent() {
        MotionEvent e=pending;pending=MotionEvent::None;return e;
    }
};

} // namespace pocketpal
