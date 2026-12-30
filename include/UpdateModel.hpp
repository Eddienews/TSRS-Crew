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
}
