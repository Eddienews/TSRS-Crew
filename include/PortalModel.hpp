#pragma once
#include <stddef.h>
#include <string.h>

// Rules for the Wi-Fi setup page, free of Arduino calls for host tests.
namespace portalmodel {
// WPA2 accepts 8 to 63 bytes or a 64-digit hex key. Empty means an open network.
inline bool passwordOk(const char *text,size_t length) {
    for(size_t i=0;i<length;++i) if((unsigned char)text[i]<32 || text[i]==127) return false;
    if(length==64) {
        for(size_t i=0;i<length;++i) {
            char c=text[i];
            if(!((c>='0' && c<='9') || (c>='a' && c<='f') || (c>='A' && c<='F'))) return false;
        }
        return true;
    }
    return length==0 || (length>=8 && length<=63);
}

// Network names can hold any bytes, including markup. They cross to the page
// as hex and are shown there as plain text.
inline void hex(const char *text,size_t length,char *out) {
    static const char digits[]="0123456789abcdef";
    for(size_t i=0;i<length;++i) {
        *out++=digits[(unsigned char)text[i]>>4];
        *out++=digits[(unsigned char)text[i]&15];
    }
    *out=0;
}

// What to tell the owner, from the Wi-Fi disconnect reason. 0 = no answer.
inline const char *why(unsigned reason) {
    return reason==201 ? "The clock cannot see that network." :
           reason==2 || reason==15 || reason==202 || reason==204 ? "The password looks wrong." :
           reason==0 ? "The network did not answer." : "The network refused the clock.";
}

// Same wording, short enough for one line of the clock's screen.
inline const char *brief(unsigned reason) {
    return reason==201 ? "Network not found" :
           reason==2 || reason==15 || reason==202 || reason==204 ? "Wrong password?" :
           reason==0 ? "No answer" : "Network refused";
}

// Join-network QR text. These characters need a backslash.
inline bool wifiQr(const char *name,const char *password,char *out,size_t size) {
    size_t used=0;
    auto put=[&](const char *text,bool escape) {
        for(;*text;++text) {
            if(escape && strchr("\\;,:\"",*text)) {
                if(used+1>=size) return false;
                out[used++]='\\';
            }
            if(used+1>=size) return false;
            out[used++]=*text;
        }
        return true;
    };
    bool ok=put("WIFI:T:WPA;S:",false) && put(name,true) && put(";P:",false) &&
            put(password,true) && put(";;",false);
    out[ok?used:0]=0;
    return ok;
}
}
