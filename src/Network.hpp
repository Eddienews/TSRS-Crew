#pragma once
#include <WiFi.h>
#include <atomic>
#include "KnownWifi.hpp"
#include "PhoneProfiles.hpp"

inline void reportHeap() {
    Serial.printf("Heap free=%u largest=%u\n",ESP.getFreeHeap(),ESP.getMaxAllocHeap());
}

namespace network {
enum State { Offline, Scanning, Joining, Waiting, Connected };
static State state = Offline;
static uint32_t since;
constexpr unsigned slots=known::count+phone::Profiles::capacity;
static known::Network networks[slots];
static unsigned count;
static bool visible[slots];

inline void configure(const phone::Profiles *saved) {
    count=0;
    if(saved) for(unsigned i=0;i<saved->count;++i) {
        const auto &p=saved->entries[i];
        networks[count++]={p.ssid,p.password};
    }
    for(unsigned i=0;i<known::count;++i) {
        bool duplicate=false;
        for(unsigned k=0;k<count;++k)
            if(!strcmp(networks[k].ssid,known::entries[i].ssid)) duplicate=true;
        if(!duplicate) networks[count++]=known::entries[i];
    }
}
static unsigned cursor;
// Only the application loop changes connection state and draws the icon.
static std::atomic<unsigned> reason{0};

inline void waitForRetry() {
    since = millis();
    state = Waiting;
}

inline void tryNext() {
    while (cursor < count) {
        const unsigned index=cursor++;
        if (!visible[index]) continue;
        reason=0;
        state=Joining;
        since=millis();
        Serial.printf("Wi-Fi joining profile %u\n",index+1);
        const auto &ap=networks[index];
        WiFi.begin(ap.ssid,ap.password[0] ? ap.password : nullptr);
        return;
    }
    waitForRetry();
}

inline void search() {
    cursor=0;
    if (count==1) {
        visible[0]=true;
        tryNext();
        return;
    }
    Serial.println("Wi-Fi scanning");
    state=Scanning;
    since=millis();
    if (WiFi.scanNetworks(true)==WIFI_SCAN_FAILED) waitForRetry();
}

inline void start(const phone::Profiles *saved=nullptr) {
    configure(saved);
    if (!count) {
        Serial.println("Wi-Fi offline (no credentials)");
        return;
    }
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
        reason = info.wifi_sta_disconnected.reason;
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    WiFi.mode(WIFI_STA);
    search();
}

inline void tick(uint32_t now) {
    if (state == Offline) return;
    if (state == Waiting) {
        if (now-since >= 30000) search();
        return;
    }
    if (state == Scanning) {
        int found=WiFi.scanComplete();
        if (found==WIFI_SCAN_RUNNING && now-since<10000) return;
        for (unsigned i=0;i<count;++i) visible[i]=false;
        // Arduino-ESP32 2.x indexes scan results with a uint8_t.
        for (int n=0;n<found && n<256;++n) {
            auto name=WiFi.SSID(n);
            for (unsigned i=0;i<count;++i)
                if (name==networks[i].ssid) visible[i]=true;
        }
        WiFi.scanDelete();
        tryNext();
        return;
    }
    if (WiFi.status() == WL_CONNECTED && uint32_t(WiFi.localIP())) {
        if (state != Connected) {
            state = Connected;
            Serial.print("Wi-Fi connected DHCP ");
            Serial.println(WiFi.localIP());
            reportHeap();
        }
    } else if (state == Connected || now-since >= 15000) {
        Serial.printf("Wi-Fi %s status=%d reason=%u\n",
                      state == Connected ? "disconnected" : "timeout",
                      int(WiFi.status()), reason.load());
        WiFi.disconnect();
        if (state==Joining) tryNext();
        else waitForRetry();
    }
}
}
