#pragma once
#include <Arduino.h>
#include <esp_arduino_version.h>
#ifndef POCKETPAL_SERVO_PIN
#define POCKETPAL_SERVO_PIN 4
#endif
namespace pocketpal {
class ServoDriver {
    bool attached=false;
public:
    void write(unsigned us){
        if(!attached){
#if ESP_ARDUINO_VERSION_MAJOR >= 3
            if(!ledcAttach(POCKETPAL_SERVO_PIN,50,14))return;
#else
            if(!ledcSetup(0,50,14))return;
            ledcAttachPin(POCKETPAL_SERVO_PIN,0);
#endif
            attached=true;
        }
        uint32_t duty=uint32_t(us)*16384/20000;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
        ledcWrite(POCKETPAL_SERVO_PIN,duty);
#else
        ledcWrite(0,duty);
#endif
    }
    void off(){
        if(!attached)return;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
        ledcDetach(POCKETPAL_SERVO_PIN);
#else
        ledcDetachPin(POCKETPAL_SERVO_PIN);
#endif
        pinMode(POCKETPAL_SERVO_PIN,OUTPUT);digitalWrite(POCKETPAL_SERVO_PIN,LOW);attached=false;
    }
};
}
