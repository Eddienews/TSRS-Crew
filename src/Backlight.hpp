#pragma once
#include <Arduino.h>
#include "Brightness.hpp"

// Dims the backlight in a dark room using the on-board light sensor.
namespace backlight {
constexpr int sensorPin=34, channel=7;
constexpr brightness::Limits limits{CREW_LIGHT_NIGHT_MV,CREW_LIGHT_DAY_MV,1500};
constexpr int nightDuty=brightness::full*CREW_LIGHT_NIGHT_PERCENT/100;
static brightness::Sensor sensor;
static int filteredMv=-1, duty=brightness::full;
static bool ready=false;
static uint8_t mode=0; // 0 = follow the sensor, 1 = always bright, 2 = always dim, 3 = off

inline void begin() {
    pinMode(sensorPin,INPUT);
    // The useful signal is below 300 mV, where the default range is blind.
    analogSetPinAttenuation(sensorPin,ADC_0db);
    // Attach first: a level written before the pin is attached is discarded,
    // and tick() only writes when the level changes, so a clock that starts
    // at full brightness would stay dark.
    ledcSetup(channel,5000,12);
    ledcAttachPin(TFT_BL,channel);
    ledcWrite(channel,duty);
    ready=true;
}

inline void tick(uint32_t now) {
    static uint32_t sampled=0, stepped=0, reported=0;
    if(!ready) return;
    if(now-sampled>=50) {
        sampled=now;
        int mv=int(analogReadMilliVolts(sensorPin));
        filteredMv=filteredMv<0 ? mv : filteredMv+(mv-filteredMv)/8;
        bool was=sensor.night;
        if(brightness::update(sensor,filteredMv,now,limits)!=was)
            Serial.printf("Light %s at %d mV\n",sensor.night?"night":"day",filteredMv);
    }
    const int goal=mode==1 ? brightness::full : mode==2 ? nightDuty : mode==3 ? 0 :
                   sensor.night ? nightDuty : brightness::full;
    if(now-stepped>=40 && duty!=goal) {
        stepped=now;
        duty=brightness::step(duty,goal);
        ledcWrite(channel,duty);
    }
#ifdef CREW_LIGHT_DEBUG
    if(now-reported>=1000) {
        reported=now;
        Serial.printf("Light sensor=%d mV backlight=%d%%\n",filteredMv,duty*100/brightness::full);
    }
#endif
}
}
