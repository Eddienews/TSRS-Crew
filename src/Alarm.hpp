#pragma once
#include <Arduino.h>
#include "AlarmModel.hpp"
#include "LiveTime.hpp"
#include "Settings.hpp"

// Daily alarm on the CYD speaker connector. The board has an amplifier on
// GPIO26 but ships without a speaker, so the menu offers a sound test.
namespace alarmclock {
constexpr int speakerPin=26, channel=0;
static alarmmodel::Ring ring;
static bool ringing=false, chirping=false;
static bool hold=false; // The clock is being set, so passing the alarm time means nothing.
static uint32_t began=0;
static int pitch=0, loudness=0;
static bool timerRing=false; // It is the countdown timer ringing, not the alarm.
static bool snoozing=false; // Stopped for now, due to ring again at snoozeAt.
static uint32_t snoozeAt=0;

inline void begin() {
    ledcSetup(channel,2300,10);
    ledcWrite(channel,0);
    ledcAttachPin(speakerPin,channel);
}

// level is a percentage. A narrower pulse is quieter.
inline void sound(int hertz,int level=100) {
    if(hertz==pitch && (!hertz || level==loudness)) return;
    pitch=hertz;
    loudness=level;
    ledcWriteTone(channel,hertz); // Leaves the pulse at half, the loudest.
    if(hertz && level<100) ledcWrite(channel,511*level/100);
}

inline void stop() {
    if(ringing) Serial.println(timerRing ? "Timer stopped" : "Alarm stopped");
    ringing=chirping=timerRing=false;
    sound(0);
}

// The owner is up: no more ringing until the next alarm time.
inline void dismiss() {
    snoozing=false;
    stop();
}

inline void snooze(uint32_t now) {
    const uint32_t wait=alarmmodel::snoozeMs(settings::now.alarmSnooze);
    if(!ringing || !wait) return dismiss();
    stop();
    snoozing=true;
    snoozeAt=now+wait;
    Serial.printf("Alarm snoozed for %u minutes\n",wait/60000u);
}

// The countdown timer is up. It rings as the alarm does, without snooze.
// An alarm already ringing carries on as it was.
inline void timeUp(uint32_t now) {
    Serial.println("Timer ringing");
    if(ringing) return;
    ringing=timerRing=true;
    chirping=false;
    began=now;
}

inline void chirp() {
    if(ringing) return;
    chirping=true;
    began=millis();
}

inline void tick(uint32_t now) {
    static time_t last=0;
    time_t utc=time(nullptr);
    if(live::synced.load() && utc!=last && !hold) {
        last=utc;
        tm local{};
        autozone::localTime(utc,local);
        if(alarmmodel::due(ring,settings::now,local)) {
            ringing=true;
            chirping=snoozing=timerRing=false;
            began=now;
            Serial.printf("Alarm ringing %02d:%02d\n",local.tm_hour,local.tm_min);
        }
    }
    if(snoozing && !settings::now.alarmOn) snoozing=false; // Switched off on the menu.
    if(snoozing && !hold && !ringing && int32_t(now-snoozeAt)>=0) {
        ringing=true;
        chirping=snoozing=timerRing=false;
        began=now;
        Serial.println("Alarm ringing after snooze");
    }
    if(ringing && now-began>=alarmmodel::ringMs) stop();
    else if(chirping && now-began>=alarmmodel::chirpMs) stop();
    else if(ringing || chirping) {
        const uint32_t elapsed=now-began;
        if(settings::now.alarmTone) sound(alarmmodel::toneAt(elapsed));
        else sound(alarmmodel::chimeAt(elapsed),chirping ? alarmmodel::testLevel : alarmmodel::chimeLevel(elapsed));
    }
}
}
