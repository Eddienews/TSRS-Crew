#pragma once
#include <Preferences.h>
#include "PhoneProfiles.hpp"

namespace phone {
static Profiles profiles;

inline bool load() {
    Preferences prefs;
    if(!prefs.begin("crew-wifi",false)) return false;
    if(prefs.getBytesLength("profiles")==sizeof(profiles)) {
        if(prefs.getBytes("profiles",&profiles,sizeof(profiles))!=sizeof(profiles)
           || !profiles.valid()) profiles=Profiles{};
    }
    // Consume the one-shot request before starting BLE, even if setup fails.
    return prefs.getBool("setup",false) && prefs.remove("setup");
}

inline bool request() {
    Preferences prefs;
    return prefs.begin("crew-wifi",false) && prefs.putBool("setup",true);
}

inline bool save(const Entry &entry) {
    Preferences prefs;
    if(!profiles.remember(entry) || !prefs.begin("crew-wifi",false)) return false;
    return prefs.putBytes("profiles",&profiles,sizeof(profiles))==sizeof(profiles);
}
}
