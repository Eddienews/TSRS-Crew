#pragma once
#include <atomic>
// Arduino ships a conflicting esp_crt_bundle.h. Use the bundled IDF trust store.
extern "C" esp_err_t esp_crt_bundle_attach(void *conf);
#include <esp_http_client.h>
#include <cJSON.h>
#include "ClockConfig.hpp"
#include "Zones.hpp"

namespace autozone {
static const zones::Zone *active=nullptr;
static zones::Lookup lookup;
static bool changed=false;
// Picked on the menu. It wins over the network's answer, and the network is
// not asked while it is set.
static const zones::Zone *chosen=nullptr;
// Where the network places the clock, to about a kilometre, for the weather.
struct Spot { int16_t lat, lon; bool known; };
static Spot spot{0,0,false};
static bool rechosen=false;

inline const zones::Zone *current() { return chosen ? chosen : active; }
inline bool settled() { return clockcfg::timezone || chosen || lookup.complete; }
inline void choose(const zones::Zone *zone) {
    if (zone==chosen) return;
    chosen=zone;
    rechosen=true;
    if (!zone) lookup.connect(); // Back to automatic: ask again.
}

inline void localTime(time_t utc, tm &local) {
    const zones::Zone *active=current();
    if (!active) {
        localtime_r(&utc,&local); // Manual POSIX TZ or the fallback zone
        return;
    }
    time_t adjusted=utc+zones::offset(*active,utc);
    gmtime_r(&adjusted,&local);
}

struct Response {
    char bytes[256]={};
    size_t size=0;
    bool overflow=false;
};

inline esp_err_t collect(esp_http_client_event_t *event) {
    if (event->event_id==HTTP_EVENT_ON_DATA) {
        auto &r=*static_cast<Response *>(event->user_data);
        if (size_t(event->data_len)>=sizeof(r.bytes)-r.size) r.overflow=true;
        else {
            memcpy(r.bytes+r.size,event->data,event->data_len);
            r.size+=event->data_len;
        }
    }
    return ESP_OK;
}

static Spot found{0,0,false}; // The request task's answer, taken with its zone.

inline const zones::Zone *request() {
    Response r;
    esp_http_client_config_t cfg={};
    cfg.url="https://ipwho.is/?fields=success,timezone.id,latitude,longitude";
    cfg.timeout_ms=5000;
    cfg.disable_auto_redirect=true;
    cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.event_handler=collect;
    cfg.user_data=&r;
    auto client=esp_http_client_init(&cfg);
    if (!client) return nullptr;
    bool ok=esp_http_client_perform(client)==ESP_OK &&
            esp_http_client_get_status_code(client)==200 && !r.overflow;
    esp_http_client_cleanup(client);
    if (!ok) return nullptr;
    auto root=cJSON_ParseWithOpts(r.bytes,nullptr,true);
    if (!root) return nullptr;
    auto tz=cJSON_GetObjectItemCaseSensitive(root,"timezone");
    auto id=cJSON_GetObjectItemCaseSensitive(tz,"id");
    const zones::Zone *zone=nullptr;
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root,"success")) && cJSON_IsString(id))
        zone=zones::find(id->valuestring);
    auto lat=cJSON_GetObjectItemCaseSensitive(root,"latitude");
    auto lon=cJSON_GetObjectItemCaseSensitive(root,"longitude");
    found=Spot{0,0,false};
    if (zone && cJSON_IsNumber(lat) && cJSON_IsNumber(lon) && lat->valuedouble>=-90 && lat->valuedouble<=90 &&
        lon->valuedouble>=-180 && lon->valuedouble<=180)
        found=Spot{int16_t(lround(lat->valuedouble*100)),int16_t(lround(lon->valuedouble*100)),true};
    cJSON_Delete(root);
    return zone;
}

// TLS and DNS run off the display loop. Publish only pointers into the static table.
static const zones::Zone *result=nullptr;
static std::atomic<bool> ready{false};
inline void worker(void *) {
    result=request();
    ready=true;
    vTaskDelete(nullptr);
}

inline void tick(bool online, bool connected, bool synced) {
    changed=rechosen;
    rechosen=false;
    if (clockcfg::timezone) return;
    if (connected) lookup.connect();
    if (ready.exchange(false)) {
        bool valid=lookup.finish(online && result);
        if (!lookup.stale && online) {
            const auto *next=valid ? result : nullptr;
            changed|=next!=active;
            active=next;
            spot=valid ? found : Spot{0,0,false};
            if (active) Serial.printf("Zone detected via Wi-Fi %s\n",active->name);
            else Serial.printf("Zone lookup failed, using %s\n",scene::fallbackLog);
        }
    }
    if (!chosen && online && synced && lookup.start(millis())) {
        if (xTaskCreate(worker,"zone",8192,nullptr,1,nullptr)!=pdPASS) {
            lookup.finish(false);
            changed|=active!=nullptr;
            active=nullptr;
            Serial.printf("Zone task unavailable, using %s\n",scene::fallbackLog);
        }
    }
}
}
