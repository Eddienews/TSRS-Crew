#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Rules for updates over Wi-Fi, free of Arduino calls for host tests.
namespace updatemodel {
struct Version {
    int part[3];
    bool ok;
};

// "v0.7.1-beta" reads as 0.7.1. Text after the numbers is ignored, so a
// pre-release and its final release count as the same version.
inline Version parse(const char *text) {
    Version v{{0,0,0},false};
    if(!text) return v;
    if(*text=='v' || *text=='V') ++text;
    for(int i=0;i<3;++i) {
        if(*text<'0' || *text>'9') return v;
        long n=0;
        for(int digits=0;*text>='0' && *text<='9';++text) {
            if(++digits>6) return v;
            n=n*10+(*text-'0');
        }
        v.part[i]=int(n);
        v.ok=true;
        if(*text!='.' || i==2) break;
        ++text;
    }
    return v;
}

// Only a strictly higher version installs. Unreadable versions never do,
// which also stops an older release replacing a newer one.
inline bool newer(const char *candidate,const char *current) {
    Version a=parse(candidate), b=parse(current);
    if(!a.ok || !b.ok) return false;
    for(int i=0;i<3;++i) if(a.part[i]!=b.part[i]) return a.part[i]>b.part[i];
    return false;
}

inline bool digest(const char *hex,uint8_t out[32]) {
    if(!hex || strlen(hex)!=64) return false;
    for(int i=0;i<64;++i) {
        char c=hex[i];
        int v=c>='0' && c<='9' ? c-'0' : c>='a' && c<='f' ? c-'a'+10 :
              c>='A' && c<='F' ? c-'A'+10 : -1;
        if(v<0) return false;
        out[i/2]=uint8_t(i%2 ? out[i/2] | v : v<<4);
    }
    return true;
}

// Decodes hex of any even length up to the buffer. Returns the byte count, or 0.
inline size_t unhex(const char *hex,uint8_t *out,size_t max) {
    if(!hex) return 0;
    size_t length=strlen(hex);
    if(!length || length%2 || length/2>max) return 0;
    for(size_t i=0;i<length;++i) {
        char c=hex[i];
        int v=c>='0' && c<='9' ? c-'0' : c>='a' && c<='f' ? c-'a'+10 :
              c>='A' && c<='F' ? c-'A'+10 : -1;
        if(v<0) return 0;
        out[i/2]=uint8_t(i%2 ? out[i/2] | v : v<<4);
    }
    return length/2;
}

// The text a signature covers. It ties one version to one image, so a signed
// old image cannot be offered again under a higher version number. Must match
// message() in tools/sign-update.py byte for byte.
inline size_t message(const char *version,const uint8_t sum[32],char *out,size_t size) {
    static const char intro[]="crew-update-v1\n", digits[]="0123456789abcdef";
    size_t name=version ? strlen(version) : 0;
    if(!name || strchr(version,'\n') || sizeof(intro)-1+name+1+64+1>=size) return 0;
    size_t used=sizeof(intro)-1;
    memcpy(out,intro,used);
    memcpy(out+used,version,name);
    used+=name;
    out[used++]='\n';
    for(int i=0;i<32;++i) {
        out[used++]=digits[sum[i]>>4];
        out[used++]=digits[sum[i]&15];
    }
    out[used++]='\n';
    out[used]=0;
    return used;
}

inline bool starts(const char *text,const char *prefix) {
    return !strncmp(text,prefix,strlen(prefix));
}

// Updates travel over HTTPS. Plain HTTP is for bench builds only.
inline bool allowed(const char *url,bool plainOk) {
    return url && (starts(url,"https://") || (plainOk && starts(url,"http://")));
}

// The image path in a manifest is relative to the manifest, or a full URL.
inline bool resolve(const char *manifest,const char *path,char *out,size_t size) {
    if(!manifest || !path || !*path || !size) return false;
    out[0]=0;
    if(starts(path,"https://") || starts(path,"http://")) {
        if(strlen(path)>=size) return false;
        strcpy(out,path);
        return true;
    }
    const char *host=strstr(manifest,"://");
    if(!host || path[0]=='/' || strstr(path,"..")) return false;
    const char *slash=strrchr(host+3,'/');
    size_t base=slash ? size_t(slash-manifest)+1 : strlen(manifest);
    if(base+(slash?0:1)+strlen(path)>=size) return false;
    memcpy(out,manifest,base);
    if(!slash) out[base++]='/';
    strcpy(out+base,path);
    return true;
}

// When to look quietly for a newer version: a little after the clock first
// comes online, then once a day, at a time that differs from clock to clock
// so that they do not all ask together. A look that failed is tried again
// in an hour.
#ifndef CREW_UPDATE_WATCH_FIRST_MS
#define CREW_UPDATE_WATCH_FIRST_MS 120000u
#endif
constexpr uint32_t firstMs=CREW_UPDATE_WATCH_FIRST_MS, dayMs=24u*60u*60u*1000u,
                   spreadMs=60u*60u*1000u, retryMs=60u*60u*1000u;
struct Watch {
    bool started=false;
    uint32_t at=0;
    bool due(uint32_t now,bool ready) {
        if(!ready) return false;
        if(!started) {
            started=true;
            at=now+firstMs;
            return false;
        }
        return int32_t(now-at)>=0;
    }
    void done(uint32_t now,bool ok,uint32_t random) {
        at=now+(ok ? dayMs+random%spreadMs : retryMs);
    }
};
}
