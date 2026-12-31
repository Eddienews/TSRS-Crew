#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <atomic>
#include <esp_http_client.h>
#include <esp_ota_ops.h>
#include <cJSON.h>
#include <mbedtls/sha256.h>
#include <mbedtls/pk.h>
#include "UpdateKey.hpp"
#include "ProductConfig.hpp"
#include "AutoZone.hpp"
#include "Touch.hpp"
#include "Text.hpp"
#include "UpdateModel.hpp"
#include <memory>
#include <new>

// Updates over Wi-Fi. The clock reads the same manifest the browser
// installer uses, downloads the application image into the idle slot, checks
// its SHA-256 and restarts into it. The new image must reach the network
// before it is kept. Otherwise the bootloader returns to the old one.
//
// When the build holds a public key, the manifest must also carry a
// signature over the version and checksum, made with the matching private
// key. That is checked before anything is downloaded.
namespace update {
#ifdef CREW_UPDATE_URL
constexpr const char *source=CREW_UPDATE_URL;
#else
constexpr const char *source=productcfg::updateUrl; // From product.local.json, or nowhere.
#endif
#ifdef CREW_UPDATE_PLAIN_HTTP
constexpr bool plainOk=true;
#else
constexpr bool plainOk=false;
#endif
constexpr uint16_t paper=0x10e4, rule=0x7410, accent=0x3fee, warn=0xff05, button=0x0842;

enum Phase : uint8_t { Idle, Checking, Current, Offered, Installing, Installed, Problem };
static std::atomic<Phase> phase{Idle};
static std::atomic<int> percent{0};
static const char *running="";  // This firmware's version, set at startup.
static const char *problem="";  // Always a string literal.
static char offered[24], imageUrl[256];
static uint8_t expected[32];
static bool active=false;

inline void fail(const char *why) {
    problem=why;
    Serial.printf("Update problem: %s\n",why);
    phase=Problem;
}

// ECDSA P-256 over SHA-256 of updatemodel::message().
inline bool signedBy(const char *version,const uint8_t sum[32],const char *signatureHex) {
    uint8_t signature[80], hash[32];
    char text[128];
    size_t length=updatemodel::unhex(signatureHex,signature,sizeof(signature));
    size_t size=updatemodel::message(version,sum,text,sizeof(text));
    if(!length || !size) return false;
    mbedtls_sha256_ret((const unsigned char *)text,size,hash,0);
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    bool ok=mbedtls_pk_parse_public_key(&key,updatekey::der,updatekey::size)==0 &&
            mbedtls_pk_verify(&key,MBEDTLS_MD_SHA256,hash,sizeof(hash),signature,length)==0;
    mbedtls_pk_free(&key);
    return ok;
}

struct Body {
    char bytes[2048]={};
    size_t size=0;
    bool overflow=false;
};

inline esp_err_t collect(esp_http_client_event_t *event) {
    if(event->event_id==HTTP_EVENT_ON_DATA) {
        auto &b=*static_cast<Body *>(event->user_data);
        if(size_t(event->data_len)>=sizeof(b.bytes)-b.size) b.overflow=true;
        else {
            memcpy(b.bytes+b.size,event->data,event->data_len);
            b.size+=event->data_len;
        }
    }
    return ESP_OK;
}

// What the manifest offers this chip.
struct Offer {
    char version[24]={}, url[256]={};
    uint8_t sum[32]={};
    bool found=false;
};

// Looks for a newer application image for this chip in the manifest.
// Returns what went wrong, or nullptr. Holds nothing shared, so the quiet
// daily look and the update screen can both be at it.
inline const char *look(Offer &offer) {
    std::unique_ptr<Body> held(new(std::nothrow) Body);
    if(!held) return "Out of memory";
    Body &body=*held;
    esp_http_client_config_t cfg={};
    cfg.url=source;
    cfg.timeout_ms=8000;
    cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.event_handler=collect;
    cfg.user_data=&body;
    auto client=esp_http_client_init(&cfg);
    if(!client) return "Out of memory";
    bool ok=esp_http_client_perform(client)==ESP_OK &&
            esp_http_client_get_status_code(client)==200 && !body.overflow;
    esp_http_client_cleanup(client);
    if(!ok) return "Server unreachable";
    auto root=cJSON_ParseWithOpts(body.bytes,nullptr,true);
    if(!root) return "Bad update list";
    const char *version=nullptr, *path=nullptr, *sum=nullptr, *mark=nullptr;
    auto item=cJSON_GetObjectItemCaseSensitive(root,"version");
    if(cJSON_IsString(item)) version=item->valuestring;
    cJSON *build=nullptr;
    cJSON_ArrayForEach(build,cJSON_GetObjectItemCaseSensitive(root,"builds")) {
        auto chip=cJSON_GetObjectItemCaseSensitive(build,"chipFamily");
        if(!cJSON_IsString(chip) || strcmp(chip->valuestring,"ESP32")) continue;
        cJSON *part=nullptr;
        cJSON_ArrayForEach(part,cJSON_GetObjectItemCaseSensitive(build,"parts")) {
            auto offset=cJSON_GetObjectItemCaseSensitive(part,"offset");
            auto file=cJSON_GetObjectItemCaseSensitive(part,"path");
            auto sha=cJSON_GetObjectItemCaseSensitive(part,"sha256");
            auto sig=cJSON_GetObjectItemCaseSensitive(part,"signature");
            // The application always sits at 0x10000 in the installer's list.
            if(!cJSON_IsNumber(offset) || offset->valueint!=0x10000 || !cJSON_IsString(file)) continue;
            path=file->valuestring;
            sum=cJSON_IsString(sha) ? sha->valuestring : nullptr;
            mark=cJSON_IsString(sig) ? sig->valuestring : nullptr;
        }
    }
#ifdef CREW_UPDATE_PIN_SHA
    if(!sum) sum=CREW_UPDATE_PIN_SHA; // Bench builds: a manifest without checksums.
#endif
#ifdef CREW_UPDATE_PIN_SIG
    if(!mark) mark=CREW_UPDATE_PIN_SIG;
#endif
    const char *why=nullptr;
    if(!version || !path) why="Bad update list";
    else if(!updatemodel::newer(version,running)) offer.found=false;
    else if(!updatemodel::digest(sum,offer.sum)) why="No checksum";
    else if(updatekey::size && !mark) why="Not signed";
    else if(updatekey::size && !signedBy(version,offer.sum,mark)) why="Bad signature";
    else if(!updatemodel::resolve(source,path,offer.url,sizeof(offer.url)) ||
            !updatemodel::allowed(offer.url,plainOk)) why="Bad download link";
    else {
        snprintf(offer.version,sizeof(offer.version),"%.23s",version);
        offer.found=true;
    }
    Serial.printf("Update check: running %s, offered %s\n",running,version?version:"?");
    cJSON_Delete(root);
    return why;
}

// A newer version is known to be there. Shown on the clock face and the menu.
static std::atomic<bool> waiting{false};

// The update screen's check.
inline void check() {
    static Offer offer;
    offer=Offer{};
    const char *why=look(offer);
    if(why) return fail(why);
    waiting=offer.found;
    if(offer.found) {
        memcpy(offered,offer.version,sizeof(offered));
        memcpy(imageUrl,offer.url,sizeof(imageUrl));
        memcpy(expected,offer.sum,sizeof(expected));
    }
    phase=offer.found ? Offered : Current;
}

inline void install() {
    static uint8_t chunk[4096];
    const esp_partition_t *slot=esp_ota_get_next_update_partition(nullptr);
    if(!slot) return fail("No update slot");
    esp_http_client_config_t cfg={};
    cfg.url=imageUrl;
    cfg.timeout_ms=15000;
    cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.buffer_size=4096;
    auto client=esp_http_client_init(&cfg);
    if(!client) return fail("Out of memory");
    const char *why=nullptr;
    int64_t length=-1;
    // Follow a few redirects by hand. Release hosts hand out a storage address.
    for(int hop=0;;++hop) {
        if(esp_http_client_open(client,0)!=ESP_OK) { why="Download failed"; break; }
        length=esp_http_client_fetch_headers(client);
        int status=esp_http_client_get_status_code(client);
        if(status==200) break;
        if((status==301 || status==302 || status==307 || status==308) && hop<3) {
            esp_http_client_set_redirection(client);
            esp_http_client_close(client);
            continue;
        }
        why="Download failed";
        break;
    }
    if(!why && length>int64_t(slot->size)) why="Update too large";
    esp_ota_handle_t handle=0;
    bool writing=false;
    if(!why) {
        // Erase as the image arrives. Erasing the whole slot first holds the
        // flash for several seconds and trips the task watchdog.
        if(esp_ota_begin(slot,OTA_WITH_SEQUENTIAL_WRITES,&handle)==ESP_OK) writing=true;
        else why="Cannot write";
    }
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts_ret(&sha,0);
    int64_t total=0;
    while(!why) {
        int n=esp_http_client_read(client,(char *)chunk,sizeof(chunk));
        if(n<0) why="Download failed";
        else if(n==0) {
            if(!esp_http_client_is_complete_data_received(client)) why="Download cut short";
            break;
        } else if(total+n>int64_t(slot->size)) why="Update too large";
        else if(esp_ota_write(handle,chunk,n)!=ESP_OK) why="Cannot write";
        else {
            mbedtls_sha256_update_ret(&sha,chunk,n);
            total+=n;
            if(length>0) percent=int(total*100/length);
        }
    }
    uint8_t actual[32];
    mbedtls_sha256_finish_ret(&sha,actual);
    mbedtls_sha256_free(&sha);
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    // Nothing is switched until the checksum agrees with the manifest.
    if(!why && memcmp(actual,expected,32)) why="Checksum mismatch";
    if(why) {
        if(writing) esp_ota_abort(handle);
        return fail(why);
    }
    if(esp_ota_end(handle)!=ESP_OK) return fail("Bad image");
    if(esp_ota_set_boot_partition(slot)!=ESP_OK) return fail("Cannot switch");
    Serial.printf("Update installed %s in %s, %lld bytes\n",offered,slot->label,total);
    phase=Installed;
}

// TLS needs more stack than the display loop has.
inline bool run(void (*job)()) {
    return xTaskCreate([](void *arg) {
        reinterpret_cast<void (*)()>(arg)();
        vTaskDelete(nullptr);
    },"update",12288,reinterpret_cast<void *>(job),1,nullptr)==pdPASS;
}

// The quiet look: about once a day the clock asks whether a newer version
// exists, and shows a mark if so. It installs nothing.
static updatemodel::Watch watching;
static std::atomic<bool> peeking{false}, peeked{false}, peekOk{false};

inline void peek() {
    static Offer offer;
    offer=Offer{};
    const char *why=look(offer);
    if(why) Serial.printf("Update look failed: %s\n",why);
    else {
        waiting=offer.found;
        Serial.printf("Update look: %s\n",offer.found ? offer.version : "nothing newer");
    }
    peekOk=!why;
    peeked=true;
}

// Call from the main loop. ready: online, with the time, and the screen idle.
inline void watch(uint32_t now,bool ready) {
    if(!source || !updatemodel::allowed(source,plainOk)) return;
    if(peeked.exchange(false)) {
        peeking=false;
        watching.done(now,peekOk.load(),esp_random());
    }
    if(peeking.load() || !watching.due(now,ready)) return;
    peeking=true;
    if(!run(peek)) {
        peeking=false;
        watching.done(now,false,0);
    }
}

// A new image starts on probation. Call with true once the clock has joined
// Wi-Fi and set its time, which proves it could fetch another update.
inline void confirm(bool healthy) {
    static bool done=false;
    if(done || !healthy) return;
    done=true;
    esp_ota_img_states_t state;
    if(esp_ota_get_state_partition(esp_ota_get_running_partition(),&state)==ESP_OK &&
       state==ESP_OTA_IMG_PENDING_VERIFY) {
        esp_ota_mark_app_valid_cancel_rollback();
        Serial.println("Update confirmed");
    }
}

inline void message(TFT_eSPI &lcd,const char *text,uint16_t color,const char *detail="") {
    lcd.fillRect(0,80,320,160,paper);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextSize(2);
    lcd.setTextColor(color,paper);
    text::say(lcd,text,160,100);
    lcd.setTextSize(1);
    lcd.setTextColor(TFT_WHITE,paper);
    text::say(lcd,detail,160,124);
}

inline void begin(TFT_eSPI &lcd,bool online) {
    active=true;
    percent=0;
    lcd.fillScreen(paper);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextSize(2);
    lcd.setTextColor(TFT_WHITE,paper);
    text::say(lcd,"UPDATE",160,20);
    lcd.drawFastHLine(0,39,320,rule);
    char line[48];
    snprintf(line,sizeof(line),"%s %.20s",lang::tr("This clock has"),running);
    lcd.setTextSize(1);
    text::draw(lcd,line,160,58);
    if(!source) fail("No update server set");
    else if(!updatemodel::allowed(source,plainOk)) fail("Bad server address");
    else if(!online) fail("No Wi-Fi");
    else {
        phase=Checking;
        if(!run(check)) fail("Out of memory");
    }
}

// Returns false once the screen can go back to the clock.
inline bool tick(TFT_eSPI &lcd,uint32_t now) {
    static Phase drawn=Idle;
    static uint32_t since=0;
    static int bar=-1;
    const Phase p=phase.load();
    const bool tapped=touch::poll(now).fresh;
    if(p!=drawn) {
        drawn=p;
        since=now;
        bar=-1;
        char text[48];
        if(p==Checking) message(lcd,"Checking...",TFT_WHITE);
        else if(p==Current) message(lcd,"Up to date",accent,"Tap to go back");
        else if(p==Problem) message(lcd,"Could not update",warn,problem);
        else if(p==Installed) message(lcd,"Done. Restarting",accent);
        else if(p==Installing) {
            snprintf(text,sizeof(text),"%s %.20s",lang::tr("Installing"),offered);
            message(lcd,text,TFT_WHITE,"Keep the clock plugged in");
            lcd.drawRect(40,150,240,16,rule);
        } else if(p==Offered) {
            snprintf(text,sizeof(text),"%.20s %s",offered,lang::tr("is ready"));
            message(lcd,text,accent,"Takes about two minutes");
            lcd.setTextSize(2);
            lcd.fillRoundRect(20,196,130,36,6,accent);
            lcd.setTextColor(button,accent);
            text::say(lcd,"INSTALL",85,214);
            lcd.drawRoundRect(170,196,130,36,6,accent);
            lcd.setTextColor(accent,paper);
            text::say(lcd,"LATER",235,214);
        }
    }
    if(p==Installing) {
        int width=percent.load()*236/100;
        if(width>bar) {
            lcd.fillRect(42,152,width,12,accent);
            bar=width;
        }
    } else if(p==Installed) {
        if(now-since>=2500) ESP.restart();
    } else if(p==Offered) {
        if(tapped && touch::landed.y>=180 && touch::landed.x<160) {
            phase=Installing;
            if(!run(install)) fail("Out of memory");
        } else if((tapped && touch::landed.y>=180) || now-since>=60000) phase=Idle;
    } else if(p==Current || p==Problem) {
        if(tapped || now-since>=10000) phase=Idle;
    }
    if(phase.load()==Idle) {
        drawn=Idle;
        active=false;
        lcd.setTextDatum(TL_DATUM);
        return false;
    }
    return true;
}
}
