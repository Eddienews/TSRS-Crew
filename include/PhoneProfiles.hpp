#pragma once
#include <string.h>

namespace phone {
struct Entry {
    char ssid[33];
    char password[65];
};

struct Profiles {
    static constexpr unsigned capacity=8;
    Entry entries[capacity]{};
    unsigned count=0;

    bool valid() const {
        if(count>capacity) return false;
        for(unsigned i=0;i<count;++i)
            if(!entries[i].ssid[0] || entries[i].ssid[32] || entries[i].password[64])
                return false;
        return true;
    }

    // Most recently verified network first. Updating a name reuses its slot.
    bool remember(const Entry &entry) {
        if(!entry.ssid[0] || entry.ssid[32] || entry.password[64]) return false;
        unsigned pos=0;
        while(pos<count && strcmp(entries[pos].ssid,entry.ssid)) ++pos;
        if(pos==count) {
            if(count==capacity) --pos;
            else ++count;
        }
        while(pos>0) { entries[pos]=entries[pos-1]; --pos; }
        entries[0]=entry;
        return true;
    }
};
}
