#pragma once

#include <Arduino.h>
#include <Wire.h>
#include "MotionCore.h"
#include "MotionMount.h"

namespace pocketpal {

// Optional MPU6050 / GY-521 transport layer.
//
// Uses the caller's already-initialized Wire instance and never calls
// Wire.begin(), so it cannot take I2C ownership away from the OLED. All gesture
// judgement lives in MotionCore, which is host-testable; this class only moves
// bytes and reports bus health.
//
// Two behaviours changed deliberately, because each one used to disable motion
// silently and permanently on real hardware:
//  - the identity check is now a DATA sanity check (a live accelerometer at rest
//    must read ~1 g) instead of demanding WHO_AM_I == 0x68, since many GY-521
//    boards are MPU-6050 clones and one boot-time bus glitch used to switch the
//    whole feature off for the session;
//  - repeated read failures PAUSE the transport and re-probe it later instead of
//    killing it until the next reboot.
class MotionSense {
public:
    static constexpr uint8_t Address=0x68;
    static constexpr uint32_t SampleIntervalMs=MotionCore::SampleIntervalMs;
    enum : uint32_t { RecoverMs=3000 };
    enum : uint8_t { MaxReadErrors=5 };
    enum : uint32_t { ReportMs=2000 };

private:
    TwoWire* bus=nullptr;
    uint8_t address=Address, whoAmI=0, readErrors=0;
    float axBias=0, ayBias=0, azBias=0, gxBias=0, gyBias=0, gzBias=0;
    bool ready=false, calibrated=false, faultLogged=false, recoverable=false, inputEnabled=true;
    uint32_t lastSample=0, disabledAt=0, lastReport=0, lastSampleCount=0;
    MotionCore core;

    static int16_t signed16(const uint8_t* p) { return int16_t((uint16_t(p[0])<<8)|p[1]); }

    bool writeReg(uint8_t reg,uint8_t value) {
        bus->beginTransmission(address); bus->write(reg); bus->write(value);
        return bus->endTransmission()==0;
    }
    bool readBytes(uint8_t reg,uint8_t* dst,size_t count) {
        bus->beginTransmission(address); bus->write(reg);
        if(bus->endTransmission(false)!=0) return false;
        size_t got=bus->requestFrom(address,uint8_t(count),uint8_t(true));
        if(got!=count) return false;
        for(size_t i=0;i<count;i++) dst[i]=uint8_t(bus->read());
        return true;
    }
    bool readRaw(MotionReading& out) {
        uint8_t b[14];
        if(!readBytes(0x3B,b,sizeof(b))) return false;
        // Convert accel and gyro to the enclosure frame BEFORE calibration.
        // Biases are consequently stored in PocketPal logical axes as well.
        const MotionVector3 accel=mpu6050ToPocketPal({
            float(signed16(b))/16384.0f,
            float(signed16(b+2))/16384.0f,
            float(signed16(b+4))/16384.0f
        });
        const MotionVector3 gyro=mpu6050ToPocketPal({
            float(signed16(b+8))/131.0f,
            float(signed16(b+10))/131.0f,
            float(signed16(b+12))/131.0f
        });
        out.ax=accel.x-axBias; out.ay=accel.y-ayBias; out.az=accel.z-azBias;
        out.gx=gyro.x-gxBias; out.gy=gyro.y-gyBias; out.gz=gyro.z-gzBias;
        out.valid=true;
        return true;
    }
    // Find the board: GY-521 modules normally use 0x68 but AD0 can be high for 0x69.
    bool probe() {
        const uint8_t candidates[2]={address,uint8_t(address==0x68?0x69:0x68)};
        for(uint8_t i=0;i<2;i++){
            bus->beginTransmission(candidates[i]);
            if(bus->endTransmission()==0){ address=candidates[i]; return true; }
        }
        return false;
    }
    bool configure() {
        return writeReg(0x6B,0x01)&&writeReg(0x1C,0x00)&&writeReg(0x1B,0x00)&&writeReg(0x1A,0x03);
    }
    // Replace an identity assertion with evidence: a connected, working
    // accelerometer cannot read 0 g or 0xFFFF at rest.
    bool dataSane(float& magOut) {
        MotionReading s;
        if(!readRaw(s)) return false;
        const float mag=sqrtf(s.ax*s.ax+s.ay*s.ay+s.az*s.az);
        magOut=mag;
        return mag>0.70f&&mag<1.30f;
    }
    bool startTransport() { return probe()&&readBytes(0x75,&whoAmI,1)&&configure(); }

public:
    bool begin(TwoWire& wire,uint8_t addr=Address) {
        bus=&wire; address=addr; ready=false; calibrated=false;
        faultLogged=false; recoverable=false; readErrors=0;
        disabledAt=0; lastReport=0; lastSampleCount=0; axBias=ayBias=azBias=0;
        gxBias=gyBias=gzBias=0; core.begin(millis());
        if(!probe()){
            Serial.printf("[motion] No I2C ACK at 0x%02X or 0x%02X; check VCC/GND/SDA/SCL and shared-bus wiring\n",
                          addr,uint8_t(addr==0x68?0x69:0x68));
            return false;
        }
        if(!readBytes(0x75,&whoAmI,1)){
            Serial.printf("[motion] ACK at 0x%02X but WHO_AM_I read failed\n",address);
            return false;
        }
        if(whoAmI!=0x68)
            Serial.printf("[motion] note: WHO_AM_I=0x%02X (not 0x68); accepting only if live data validates\n",whoAmI);
        if(!configure()){
            Serial.printf("[motion] Device at 0x%02X responded but configuration failed\n",address);
            return false;
        }
        delay(100);
        float mag=0;
        if(!dataSane(mag)){
            Serial.printf("[motion] Device at 0x%02X answered but |accel|=%.2fg is not ~1g; motion disabled\n",address,mag);
            return false;
        }
        ready=true; lastSample=millis();
        Serial.printf("[motion] MPU6050 class device at I2C 0x%02X WHO_AM_I=0x%02X |accel|=%.2fg\n",address,whoAmI,mag);
        // Bias capture is the difference between an armable neutral pose and a
        // sensor that reads "moving" forever. Runtime only - nothing is persisted.
        if(calibrate(32))
            Serial.printf("[motion] bias gyro=(%.1f,%.1f,%.1f)deg/s accel=(%+.3f,%+.3f,%+.3f)g\n",
                          gxBias,gyBias,gzBias,axBias,ayBias,azBias);
        else Serial.println("[motion] bias capture skipped (device was not still at boot); tilt tiers will widen instead");
        return true;
    }

    // Assumes a flat, still device. Runtime-only: no persistence, no V8 changes.
    bool calibrate(uint8_t samples=32) {
        if(!ready||samples<8) return false;
        float sums[6]={0,0,0,0,0,0};
        for(uint8_t i=0;i<samples;i++){
            MotionReading s; if(!readRaw(s)) return false;
            const float mag=sqrtf(s.ax*s.ax+s.ay*s.ay+s.az*s.az);
            const float gmax=fmaxf(fabsf(s.gx),fmaxf(fabsf(s.gy),fabsf(s.gz)));
            if(fabsf(mag-1.0f)>0.25f||gmax>25.0f) return false;
            sums[0]+=s.ax; sums[1]+=s.ay; sums[2]+=s.az;
            sums[3]+=s.gx; sums[4]+=s.gy; sums[5]+=s.gz;
            delay(3);
        }
        const float n=float(samples);
        axBias=sums[0]/n; ayBias=sums[1]/n;
        azBias=sums[2]/n-(sums[2]>=0?1.0f:-1.0f);
        gxBias=sums[3]/n; gyBias=sums[4]/n; gzBias=sums[5]/n;
        calibrated=true;
        return true;
    }

    void tick(uint32_t now) {
        if(!inputEnabled) return;          // switched off: no sampling, no bus traffic
        if(!ready){
            if(recoverable&&disabledAt&&uint32_t(now-disabledAt)>=RecoverMs) recover(now);
            return;
        }
        if(uint32_t(now-lastSample)<SampleIntervalMs) return;
        // Keep a fixed 20 ms grid instead of re-basing on arrival time: the loop
        // stalls for HTTP/Wi-Fi work, so lastSample=now silently dropped the rate to
        // whatever the loop achieved and stretched the filter with it.
        lastSample+=SampleIntervalMs;
        if(uint32_t(now-lastSample)>=SampleIntervalMs) lastSample=now; // resync after a stall
        MotionReading s;
        if(!readRaw(s)){
            core.noteBusFault();
            if(++readErrors>=MaxReadErrors){
                // recoverable must be set here or the re-probe path in tick() is
                // dead code and a bus fault burst kills motion until reboot.
                ready=false; recoverable=true; disabledAt=now; readErrors=0;
                if(!faultLogged){
                    Serial.println("[motion] I2C reads failing; motion paused, will re-probe periodically");
                    faultLogged=true;
                }
            }
            return;
        }
        readErrors=0;
        core.feed(s,now);
    }

    void recover(uint32_t now) {
        disabledAt=now;
        if(bus==nullptr) return;
        float mag=0;
        if(!startTransport()||!dataSane(mag)) return;
        ready=true; faultLogged=false; recoverable=false; calibrated=false;
        core.begin(now);
        Serial.printf("[motion] re-probe recovered at 0x%02X (|accel|=%.2fg); neutral pose re-acquiring\n",address,mag);
        calibrate(32);
    }

    MotionEvent takeEvent() { return core.takeEvent(); }
    bool available()const{ return ready; }
    bool isCalibrated()const{ return calibrated; }
    const MotionReading& latest()const{ return core.reading(); }
    const MotionCore& state()const{ return core; }

    // Policy gates. Counted inside MotionCore so serial output can explain a
    // gesture that was recognised but deliberately ignored.
    void setNavigationAllowed(bool v){ core.setNavigationAllowed(v); }
    void setCompanionAllowed(bool v){ core.setCompanionAllowed(v); }
    void setTuning(float enter,float exit,uint32_t settle){ core.setTuning(enter,exit,settle); }
    bool inputOn()const{ return inputEnabled; }
    void setInputEnabled(bool v){
        if(inputEnabled==v) return;
        inputEnabled=v;
        if(!v) while(core.takeEvent()!=MotionEvent::None){}   // drop anything in flight
    }
    // Re-acquire the neutral pose from the current resting position. Useful when
    // the enclosure is moved to a new surface; nothing is persisted.
    void recenter(uint32_t now){
        core.begin(now);
        Serial.println("[motion] neutral pose re-acquiring from the current resting position");
    }

    // One line every ReportMs while the transport is alive: this is the evidence
    // source the physical verification matrix in docs/MOTION_SENSE_PLAN.md needs.
    void report(uint32_t now) {
        if(!ready) return;
        if(uint32_t(now-lastReport)<ReportMs) return;
        const uint32_t window=uint32_t(now-lastReport);
        lastReport=now;
        const uint32_t got=core.sampleCount()-lastSampleCount;
        lastSampleCount=core.sampleCount();
        const MotionReading& r=core.reading();
        const float mag=sqrtf(r.ax*r.ax+r.ay*r.ay+r.az*r.az);
        Serial.printf("[motion] on=%d samples=%lu/s~%lu base=%d tier=%u prog=%u roll=%d.%d pitch=%d.%d |a|=%d.%d "
                      "gmax=%d still=%lu lifted=%d flip=%d gates nav=%d cmp=%d ev=%lu gated=%lu drop=%lu err=%lu\n",
                      int(inputEnabled),(unsigned long)core.sampleCount(),(unsigned long)(got*1000/(window?window:1)),
                      int(core.baselineArmed()),unsigned(core.armTier()),unsigned(core.baselineProgress()),
                      int(core.rollAngle()*10),int(abs(int(core.rollAngle()*10)))%10,
                      int(core.pitchAngle()*10),int(abs(int(core.pitchAngle()*10)))%10,
                      int(mag*100),int(abs(int(mag*100)))%100,
                      int(fmaxf(fabsf(r.gx),fmaxf(fabsf(r.gy),fabsf(r.gz)))),
                      (unsigned long)core.stillFor(now),int(core.isLifted()),int(core.isFlipped()),
                      int(core.navigationAllowed()),int(core.companionAllowed()),
                      (unsigned long)core.eventCount(),(unsigned long)core.gateCount(),
                      (unsigned long)core.coalesceCount(),(unsigned long)core.faultCount());
    }
};

} // namespace pocketpal
