#pragma once

#include <Arduino.h>
#include <esp_arduino_version.h>

#ifndef POCKETPAL_BUZZER_PIN
#define POCKETPAL_BUZZER_PIN 5
#endif

namespace pocketpal {

// Hardware PWM piezo buzzer driver on GPIO 5.
//
// Isolated from ServoDriver (GPIO 4, 50 Hz):
//  - On Arduino-ESP32 v3.x, uses `ledcAttachChannel(..., channel=2)` so LEDC
//    assigns a separate timer from the 50 Hz servo channel (channel 0), allowing
//    simultaneous haptic kicks and variable-frequency 8-bit chiptune notes!
//  - On Arduino-ESP32 v2.x, uses LEDC channel 2 (Timer 1) vs ServoDriver's
//    channel 0 (Timer 0).
//  - Drives GPIO 5 actively LOW whenever silent so zero DC leakage reaches the
//    piezo or magnetic transducer.
class BuzzerDriver {
    bool attached=false;
    uint16_t lastHz=0;
    static constexpr uint8_t Channel=2;
    static constexpr uint8_t Resolution=8;

public:
    void tone(uint16_t hz,uint8_t duty){
        if(!hz||!duty){ off(); return; }
#if ESP_ARDUINO_VERSION_MAJOR >= 3
        if(!attached){
            if(!ledcAttachChannel(POCKETPAL_BUZZER_PIN,hz,Resolution,Channel)) return;
            attached=true;
            lastHz=hz;
        } else if(hz!=lastHz){
            ledcChangeFrequency(POCKETPAL_BUZZER_PIN,hz,Resolution);
            lastHz=hz;
        }
        ledcWrite(POCKETPAL_BUZZER_PIN,duty);
#else
        if(!attached){
            if(!ledcSetup(Channel,hz,Resolution)) return;
            ledcAttachPin(POCKETPAL_BUZZER_PIN,Channel);
            attached=true;
            lastHz=hz;
        } else if(hz!=lastHz){
            ledcChangeFrequency(Channel,hz,Resolution);
            lastHz=hz;
        }
        ledcWrite(Channel,duty);
#endif
    }

    void off(){
        if(attached){
#if ESP_ARDUINO_VERSION_MAJOR >= 3
            ledcWrite(POCKETPAL_BUZZER_PIN,0);
            ledcDetach(POCKETPAL_BUZZER_PIN);
#else
            ledcWrite(Channel,0);
            ledcDetachPin(POCKETPAL_BUZZER_PIN);
#endif
            attached=false;
            lastHz=0;
        }
        pinMode(POCKETPAL_BUZZER_PIN,OUTPUT);
        digitalWrite(POCKETPAL_BUZZER_PIN,LOW);
    }
};

} // namespace pocketpal
