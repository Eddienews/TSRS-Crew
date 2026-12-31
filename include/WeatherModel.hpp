#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Weather on the clock face, free of Arduino calls for host tests. The
// forecast comes from MET Norway's Locationforecast, whose terms shape the
// schedule here: hours between requests, never on the hour, and a pause
// when the service refuses.
namespace weathermodel {
enum Sky : uint8_t { Clear, Partly, Cloudy, Fog, Rain, Snow, Thunder };
struct Reading {
    int tenths=0; // Air temperature in tenths of a degree Celsius
    Sky sky=Clear;
    bool night=false;
};

// Hundredths of a degree, about a kilometre. The service asks for no more
// than four decimals, and the clock has no use for a closer position.
struct Place {
    int16_t lat, lon;
    bool known;
    constexpr Place(int16_t latitude=0,int16_t longitude=0,bool isKnown=false)
        : lat(latitude), lon(longitude), known(isKnown) {}
};
inline bool same(Place a,Place b) { return a.known==b.known && (!a.known || (a.lat==b.lat && a.lon==b.lon)); }

inline void coordinate(int hundredths,char *out,size_t size) {
    const int whole=abs(hundredths)/100, part=abs(hundredths)%100;
    snprintf(out,size,"%s%d.%02d",hundredths<0 ? "-" : "",whole,part);
}
inline bool url(Place place,char *out,size_t size) {
    char lat[12], lon[12];
    coordinate(place.lat,lat,sizeof(lat));
    coordinate(place.lon,lon,sizeof(lon));
    const int length=snprintf(out,size,"https://api.met.no/weatherapi/locationforecast/2.0/compact?lat=%s&lon=%s",lat,lon);
    return place.known && length>0 && size_t(length)<size;
}

// The service's symbol names, such as partlycloudy_night or
// heavyrainshowersandthunder_day.
inline Sky sky(const char *symbol) {
    return strstr(symbol,"thunder") ? Thunder : strstr(symbol,"snow") ? Snow :
           strstr(symbol,"sleet") || strstr(symbol,"rain") ? Rain : strstr(symbol,"fog") ? Fog :
           strstr(symbol,"partlycloudy") || strstr(symbol,"fair") ? Partly :
           strstr(symbol,"cloudy") ? Cloudy : Clear;
}

// Reads the first forecast step from the start of the reply. The whole
// reply is far larger than the clock needs, so it keeps only the beginning.
inline bool parse(const char *text,Reading &out) {
    const char *series=strstr(text,"\"timeseries\"");
    if(!series) return false;
    const char *air=strstr(series,"\"air_temperature\":");
    if(!air) return false;
    air+=18;
    char *end=nullptr;
    const double degrees=strtod(air,&end);
    if(end==air || degrees<-100 || degrees>100) return false;
    // The next hour's symbol where there is one, or else the next six hours'.
    const char *step=strstr(air,"\"next_1_hours\"");
    if(!step) step=strstr(air,"\"next_6_hours\"");
    const char *symbol=step ? strstr(step,"\"symbol_code\":\"") : nullptr;
    if(!symbol) return false;
    symbol+=15;
    char name[48];
    size_t length=0;
    while(symbol[length] && symbol[length]!='"' && length<sizeof(name)-1) { name[length]=symbol[length]; ++length; }
    name[length]=0;
    if(!length || symbol[length]!='"') return false;
    out.tenths=int(degrees*10+(degrees<0 ? -0.5 : 0.5));
    out.sky=sky(name);
    out.night=strstr(name,"_night")!=nullptr;
    return true;
}

// Whole degrees for the clock face, at most three characters.
inline int shown(int tenths,bool fahrenheit) {
    const int scaled=fahrenheit ? tenths*9/5+320 : tenths;
    return (scaled+(scaled<0 ? -5 : 5))/10;
}
inline void whole(int tenths,bool fahrenheit,char *out,size_t size) {
    int value=shown(tenths,fahrenheit);
    if(value>199) value=199;
    if(value<-99) value=-99;
    snprintf(out,size,"%d",value);
}

// A compressed reply starts with a gzip header of variable length. This
// steps over it, however the bytes are split between packets.
struct GzipHeader {
    uint8_t stage=0, flags=0;
    uint16_t count=0, extra=0;
    bool bad=false, done=false;
    // Takes bytes from the front of the data. True once the header is passed.
    bool skip(const uint8_t *&data,size_t &size) {
        while(size && !done && !bad) {
            const uint8_t byte=*data++;
            --size;
            if(stage==0) { // Ten fixed bytes
                if((count==0 && byte!=0x1f) || (count==1 && byte!=0x8b) || (count==2 && byte!=8)) bad=true;
                if(count==3) flags=byte;
                if(++count==10) { count=0; stage=1; }
            } else if(stage==1) { // Extra field: a length, then that many bytes
                if(count==0) extra=byte;
                else if(count==1) extra|=uint16_t(byte)<<8;
                if(++count>=2 && count-2>=extra) { count=0; stage=2; }
            } else if(stage==2 || stage==3) { // File name, then comment, each ending in zero
                if(!byte) ++stage;
            } else if(stage==4) { // Header checksum
                if(++count==2) stage=5;
            }
            // Move past the parts this header does not have.
            if(stage==1 && !(flags&4)) stage=2;
            if(stage==2 && !(flags&8)) stage=3;
            if(stage==3 && !(flags&16)) stage=4;
            if(stage==4 && !(flags&2)) stage=5;
            if(stage==5) done=true;
        }
        return done;
    }
};

// When to ask. Outside the Nordic countries the forecast changes every six
// hours and the service asks for at least half of that between requests.
enum Outcome : uint8_t { Fetched, Failed, Refused };
constexpr uint32_t firstMs=20000, firstSpreadMs=40000, soonMs=10000,
                   everyMs=3u*60u*60u*1000u, spreadMs=30u*60u*1000u,
                   retryMs=30u*60u*1000u, refusedMs=24u*60u*60u*1000u,
                   staleMs=9u*60u*60u*1000u;
struct Schedule {
    bool started=false;
    uint32_t at=0;
    bool due(uint32_t now,bool ready,uint32_t random) {
        if(!ready) return false;
        if(!started) {
            started=true;
            at=now+firstMs+random%firstSpreadMs;
            return false;
        }
        return int32_t(now-at)>=0;
    }
    void done(uint32_t now,Outcome outcome,uint32_t random) {
        at=now+(outcome==Fetched ? everyMs+random%spreadMs : outcome==Refused ? refusedMs : retryMs);
    }
    // The place changed: ask again shortly, once the owner has finished choosing.
    void soon(uint32_t now) {
        started=true;
        at=now+soonMs;
    }
};

// The clock on a wall minute boundary would ask in step with every other
// clock. Hold back a request that falls in the first minute of an hour.
constexpr bool onTheHour(int minute) { return minute==0; }

// A reading this old is no longer shown.
constexpr bool fresh(uint32_t now,uint32_t fetchedAt) { return now-fetchedAt<staleMs; }

// Nine columns by ten rows, drawn at twice the size like the bell.
constexpr uint16_t icons[][10]={
    {0x010,0x082,0x038,0x07c,0x17d,0x07c,0x038,0x082,0x010,0x000}, // Sun
    {0x004,0x011,0x00e,0x06f,0x0fe,0x1ff,0x1ff,0x0fe,0x000,0x000}, // Sun behind cloud
    {0x000,0x000,0x038,0x07c,0x0fe,0x1ff,0x1ff,0x0fe,0x000,0x000}, // Cloud
    {0x000,0x0fe,0x000,0x1ff,0x000,0x0fe,0x000,0x1ff,0x000,0x000}, // Fog
    {0x038,0x07c,0x0fe,0x1ff,0x1ff,0x000,0x092,0x124,0x000,0x000}, // Rain
    {0x038,0x07c,0x0fe,0x1ff,0x1ff,0x000,0x092,0x000,0x049,0x000}, // Snow
    {0x038,0x07c,0x0fe,0x1ff,0x1ff,0x018,0x030,0x078,0x018,0x030}, // Thunder
    {0x038,0x070,0x0e0,0x0e0,0x0e0,0x0f1,0x07e,0x03c,0x000,0x000}};// Moon
// A clear or fair night shows the moon.
constexpr int icon(Sky sky,bool night) { return night && (sky==Clear || sky==Partly) ? 7 : int(sky); }
}
