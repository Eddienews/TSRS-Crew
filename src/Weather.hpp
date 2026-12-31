#pragma once
#include <Arduino.h>
#include <atomic>
#include <memory>
#include <new>
#include <esp_http_client.h>
#include <rom/miniz.h>
#include "WeatherModel.hpp"
#include "ProductConfig.hpp"

// Temperature and sky on the clock face, from MET Norway's Locationforecast
// (api.met.no, CC BY 4.0: "Data from MET Norway"). Its terms ask each
// request to name the application and a contact, so the feature exists only
// in a build whose product.local.json gives a weather_contact. Each maker
// of builds names their own.
extern "C" esp_err_t esp_crt_bundle_attach(void *conf);

namespace weather {
constexpr const char *contact=productcfg::weatherContact; // From product.local.json, or no weather.
constexpr size_t keep=4096; // The first forecast step sits well inside this.

static weathermodel::Reading reading;
static bool have=false;
static uint32_t fetchedAt=0;
static weathermodel::Schedule schedule;
static weathermodel::Place place, asked;
static const char *version="";
static char lastModified[40]="";

// Written by the request task, read by the display loop once finished is set.
static weathermodel::Reading found;
static char foundModified[40];
static int foundStatus=0;
static bool foundOk=false, foundGzip=false;
static size_t foundSize=0;
static std::atomic<bool> busy{false}, finished{false};

struct Fetch {
    char *text=nullptr;
    size_t used=0;
    bool gzip=false, stopped=false;
    weathermodel::GzipHeader header;
    tinfl_decompressor *inflator=nullptr;
    char modified[40]={};
};

inline void take(Fetch &f,const uint8_t *data,size_t size) {
    if(f.stopped) return;
    if(!f.gzip) {
        const size_t room=keep-f.used, n=size<room ? size : room;
        memcpy(f.text+f.used,data,n);
        f.used+=n;
        f.stopped=f.used==keep;
        return;
    }
    if(!f.header.skip(data,size)) {
        f.stopped=f.header.bad;
        return;
    }
    while(size && !f.stopped) {
        size_t in=size, out=keep-f.used;
        const tinfl_status status=tinfl_decompress(f.inflator,data,&in,(mz_uint8 *)f.text,
            (mz_uint8 *)f.text+f.used,&out,TINFL_FLAG_HAS_MORE_INPUT|TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
        data+=in;
        size-=in;
        f.used+=out;
        // Full, finished or broken: the clock has what it is going to get.
        if(status!=TINFL_STATUS_NEEDS_MORE_INPUT) f.stopped=true;
    }
}

inline esp_err_t collect(esp_http_client_event_t *event) {
    auto &f=*static_cast<Fetch *>(event->user_data);
    if(event->event_id==HTTP_EVENT_ON_HEADER) {
        if(!strcasecmp(event->header_key,"Last-Modified"))
            snprintf(f.modified,sizeof(f.modified),"%s",event->header_value);
        else if(!strcasecmp(event->header_key,"Content-Encoding"))
            f.gzip=strstr(event->header_value,"gzip")!=nullptr;
    } else if(event->event_id==HTTP_EVENT_ON_DATA) {
        const int status=esp_http_client_get_status_code(event->client);
        if(status==200 || status==203) take(f,(const uint8_t *)event->data,size_t(event->data_len));
    }
    return ESP_OK;
}

inline void request(void *) {
    char address[112], agent[80];
    Fetch f;
    std::unique_ptr<char[]> text(new(std::nothrow) char[keep+1]);
    std::unique_ptr<tinfl_decompressor> inflator(new(std::nothrow) tinfl_decompressor);
    foundOk=false;
    foundStatus=0;
    foundModified[0]=0;
    if(text && inflator && weathermodel::url(asked,address,sizeof(address))) {
        tinfl_init(inflator.get());
        f.text=text.get();
        f.inflator=inflator.get();
        snprintf(agent,sizeof(agent),"TSRSCrew/%s %s",version[0]=='v' ? version+1 : version,contact);
        esp_http_client_config_t cfg={};
        cfg.url=address;
        cfg.timeout_ms=8000;
        cfg.user_agent=agent;
        cfg.crt_bundle_attach=esp_crt_bundle_attach;
        cfg.event_handler=collect;
        cfg.user_data=&f;
        if(auto client=esp_http_client_init(&cfg)) {
            esp_http_client_set_header(client,"Accept-Encoding","gzip");
            if(lastModified[0]) esp_http_client_set_header(client,"If-Modified-Since",lastModified);
            if(esp_http_client_perform(client)==ESP_OK) foundStatus=esp_http_client_get_status_code(client);
            esp_http_client_cleanup(client);
        }
        text[f.used]=0;
        if(foundStatus==200 || foundStatus==203) foundOk=weathermodel::parse(text.get(),found);
        snprintf(foundModified,sizeof(foundModified),"%s",f.modified);
        foundGzip=f.gzip;
        foundSize=f.used;
    }
    finished=true;
    vTaskDelete(nullptr);
}

// Call from the main loop. ready: online with the time. minute: of the hour
// on the clock. show: the owner wants weather.
inline void tick(uint32_t now,bool ready,bool show,weathermodel::Place where,int minute) {
    if(!contact) return;
    if(finished.exchange(false)) {
        busy=false;
        weathermodel::Outcome outcome=weathermodel::Failed;
        if(foundOk || (foundStatus==304 && have)) {
            if(foundOk) reading=found;
            if(foundModified[0]) memcpy(lastModified,foundModified,sizeof(lastModified));
            have=true;
            fetchedAt=now;
            outcome=weathermodel::Fetched;
        } else if(foundStatus==403 || foundStatus==429) outcome=weathermodel::Refused;
        Serial.printf("Weather status %d, %s, %u bytes read: %s",foundStatus,foundGzip ? "gzip" : "plain",
                      unsigned(foundSize),outcome==weathermodel::Fetched ? "" :
                      outcome==weathermodel::Refused ? "refused, waiting a day\n" : "failed\n");
        if(outcome==weathermodel::Fetched)
            Serial.printf("%d.%d C, sky %d%s\n",reading.tenths/10,abs(reading.tenths%10),int(reading.sky),
                          reading.night ? " night" : "");
        if(foundStatus==203) Serial.println("Weather service version is deprecated");
        schedule.done(now,outcome,esp_random());
    }
    if(have && !weathermodel::fresh(now,fetchedAt)) have=false;
    if(!show) {
        have=false;
        return;
    }
    if(!weathermodel::same(where,place)) { // Another city, or the network placed the clock.
        place=where;
        have=false;
        lastModified[0]=0;
        if(schedule.started) schedule.soon(now);
    }
    if(busy.load() || weathermodel::onTheHour(minute) ||
       !schedule.due(now,ready && place.known,esp_random())) return;
    asked=place;
    busy=true;
    if(xTaskCreate(request,"weather",12288,nullptr,1,nullptr)!=pdPASS) {
        busy=false;
        schedule.done(now,weathermodel::Failed,0);
    }
}

inline bool showing() { return have; }
}
