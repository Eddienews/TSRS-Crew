#include <cassert>
#include "Network.hpp"
void advance(unsigned ms) { nowMs+=ms; network::tick(nowMs); }
int main() {
    phone::Profiles profiles{};
    assert(profiles.valid() && !profiles.remember({}));
    for(int i=0;i<9;++i) {
        phone::Entry entry={"Place0","sample-key"};
        entry.ssid[5]+=i;
        assert(profiles.remember(entry));
    }
    assert(profiles.count==8 && !strcmp(profiles.entries[7].ssid,"Place1"));
    assert(profiles.remember({"Place1","replacement"}));
    assert(profiles.count==8 && !strcmp(profiles.entries[0].password,"replacement"));
    assert(!strcmp(profiles.entries[1].ssid,"Place8"));
    profiles.remember({"First","phone-password"});
    network::configure(&profiles);
    assert(network::count==8+(known::count==2));
    assert(!strcmp(network::networks[0].password,"phone-password"));
    if(known::count==2) assert(!strcmp(network::networks[8].ssid,"Second"));
    profiles.count=9;
    assert(!profiles.valid());
    nowMs=0xfffff000u;
    network::start();
    if(!known::count) {
        advance(60000);
        assert(network::state==network::Offline && WiFi.attempts.empty());
        return 0;
    }
    if(known::count==1) {
        assert(WiFi.attempts.size()==1 && !WiFi.scanning);
        return 0;
    }
    assert(network::state==network::Scanning);
    WiFi.names={"Other","Second","First","First"};
    WiFi.scanning=false;
    advance(50);
    assert(WiFi.attempts.at(0)=="First");
    advance(14999);
    assert(WiFi.attempts.size()==1);
    advance(1);
    assert(WiFi.attempts.at(1)=="Second");
    WiFi.online=true;
    advance(1);
    assert(network::state==network::Connected);
    WiFi.online=false;
    advance(1);
    advance(29999);
    assert(!WiFi.scanning);
    advance(1);
    assert(WiFi.scanning);
    WiFi.names={"Other"};
    WiFi.scanning=false;
    advance(1);
    assert(network::state==network::Waiting && WiFi.attempts.size()==2);
    advance(30000);
    WiFi.names={"Second"};
    WiFi.scanning=false;
    advance(1);
    assert(WiFi.attempts.at(2)=="Second");
}
