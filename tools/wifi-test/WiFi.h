#pragma once
#include <stdint.h>
#include <string>
#include <vector>

uint32_t nowMs=0;
uint32_t millis() { return nowMs; }
struct {
    template<class... T> void printf(T...) {}
    template<class T> void print(T) {}
    template<class T> void println(T) {}
} Serial;
struct {
    unsigned getFreeHeap() { return 0; }
    unsigned getMaxAllocHeap() { return 0; }
} ESP;
enum {WIFI_SCAN_RUNNING=-1,WIFI_SCAN_FAILED=-2,WIFI_STA=1,WL_CONNECTED=3,
      ARDUINO_EVENT_WIFI_STA_DISCONNECTED=4};
using WiFiEvent_t=int;
struct WiFiEventInfo_t { struct { int reason; } wifi_sta_disconnected; };
struct {
    std::vector<std::string> names,attempts;
    bool online=false, scanning=false;
    template<class F> void onEvent(F,int) {}
    void persistent(bool) {}
    void setAutoReconnect(bool) {}
    void mode(int) {}
    int scanNetworks(bool) { scanning=true; return WIFI_SCAN_RUNNING; }
    int scanComplete() { return scanning?WIFI_SCAN_RUNNING:int(names.size()); }
    void scanDelete() { names.clear(); }
    std::string SSID(int i) { return names.at(i); }
    void begin(const char *name,const char *) { attempts.push_back(name); }
    int status() { return online?WL_CONNECTED:0; }
    unsigned localIP() { return online; }
    void disconnect() { online=false; }
} WiFi;
