#pragma once
#include <atomic>
#include <esp_sntp.h>
#include "ClockFace.hpp"
#include "AutoZone.hpp"

namespace live {
#ifdef CREW_TOUCH_MENU
// Public time services ask for hours between requests, not minutes, and for
// clocks not to ask in step with each other. The clock drifts well under a
// second in this time.
constexpr uint32_t syncIntervalMs=3u*60u*60u*1000u, syncSpreadMs=30u*60u*1000u;
#else
constexpr uint32_t syncIntervalMs=10u*60u*1000u, syncSpreadMs=0;
#endif
static std::atomic<bool> synced{false};
static std::atomic<bool> received{false};
static std::atomic<bool> manual{false}; // Set on the menu, not by the network.
static uint32_t lastSyncMs=0;

inline bool next(bool online, tm &local) {
    static bool wasOnline = false;
    static time_t previous = 0;
    if (online && !wasOnline) {
        sntp_set_sync_interval(syncIntervalMs+(syncSpreadMs ? esp_random()%syncSpreadMs : 0));
        sntp_set_time_sync_notification_cb([](timeval *) { received = true; });
        const char *zone = clockcfg::timezone ? clockcfg::timezone : scene::fallbackZone;
        const char *ntp = clockcfg::ntp ? clockcfg::ntp : scene::fallbackNtp;
        configTzTime(zone, ntp, scene::secondNtp, scene::thirdNtp);
        Serial.printf("Time requesting NTP from %s, interval %u seconds\n",ntp,sntp_get_sync_interval()/1000u);
    }
    const bool connected=online && !wasOnline;
    wasOnline = online;
    if (received.exchange(false)) {
        lastSyncMs=millis();
        synced=true;
        manual=false;
        Serial.println("Time synchronized via NTP");
    }
    autozone::tick(online,connected,synced.load());
    if (!synced.load()) return false;
    // The system clock keeps ticking after Wi-Fi drops.
    const time_t now = time(nullptr);
    if (now == previous && !autozone::changed) return false;
    autozone::localTime(now,local);
    previous = now;
    return true;
}
}
