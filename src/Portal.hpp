#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <qrcode.h>
#include <esp_wifi.h>
#include <atomic>
#include "PhoneStorage.hpp"
#include "PortalModel.hpp"
#include "Text.hpp"
#include "Touch.hpp"
#include "UsbWifi.hpp"

// Wi-Fi setup from any phone, with no app. The clock opens its own
// password-protected network and serves one page that lists nearby networks.
// Runs as a dedicated boot, like Bluetooth setup, so nothing else competes
// for the radio or the screen.
namespace portal {
constexpr uint16_t paper=0x10e4, rule=0x7410, accent=0x3fee, warn=0xff05;
constexpr uint32_t idleMs=300000, joinMs=20000;
enum State : uint8_t { Idle, Joining, Joined, Failed, Leaving };
static bool active=false, cancellable=false, begun=false;
static bool firstRun=false; // No network saved yet: a tap chooses to do without one.
static State state=Idle;
static TFT_eSPI *screen;
static WebServer *server;
static DNSServer *dns;
static phone::Entry pending;
static uint32_t started=0, since=0;
static unsigned drops=0, lastReason=0;
static std::atomic<unsigned> reason{0};
static std::atomic<bool> dropped{false}, visitor{false};
static char apName[16], apPassword[9];

inline bool request() {
    Preferences prefs;
    return prefs.begin("crew-wifi",false) && prefs.putBool("portal",true);
}

// One-shot, consumed before anything starts so a failure cannot loop.
// The owner chose to run without Wi-Fi and set the time by hand.
inline bool offline() {
    Preferences prefs;
    return prefs.begin("crew-wifi",false) && prefs.getBool("offline",false);
}

inline bool requested() {
    Preferences prefs;
    return prefs.begin("crew-wifi",false) && prefs.getBool("portal",false) && prefs.remove("portal");
}

inline void status(const char *words,uint16_t color,const char *detail="") {
    screen->fillRect(0,192,320,48,paper);
    screen->drawFastHLine(0,191,320,rule);
    screen->setTextDatum(MC_DATUM);
    screen->setTextSize(2);
    screen->setTextColor(color,paper);
    text::say(*screen,words,160,208);
    screen->setTextSize(1);
    screen->setTextColor(TFT_WHITE,paper);
    text::say(*screen,detail,160,229);
}

inline void idleStatus() {
    status(visitor ? "Phone connected" : "Waiting for phone",TFT_WHITE,
           firstRun ? "No Wi-Fi? Tap the screen to set the time by hand" :
           cancellable ? "Tap the screen to cancel" : "");
}

inline void drawQr(esp_qrcode_handle_t qr) {
    const int n=esp_qrcode_get_size(qr), scale=120/n>0 ? 120/n : 1;
    const int left=8+(148-scale*n)/2, top=36+(148-scale*n)/2;
    screen->fillRect(8,36,148,148,TFT_WHITE);
    for(int y=0;y<n;++y) for(int x=0;x<n;++x)
        if(esp_qrcode_get_module(qr,x,y))
            screen->fillRect(left+x*scale,top+y*scale,scale,scale,TFT_BLACK);
}

inline void draw() {
    screen->fillScreen(paper);
    screen->setTextDatum(MC_DATUM);
    screen->setTextSize(2);
    screen->setTextColor(TFT_WHITE,paper);
    text::say(*screen,"WI-FI SETUP",160,16);
    char payload[96];
    esp_qrcode_config_t qr={drawQr,6,ESP_QRCODE_ECC_LOW};
    if(!portalmodel::wifiQr(apName,apPassword,payload,sizeof(payload)) ||
       esp_qrcode_generate(&qr,payload)!=ESP_OK)
        screen->drawRect(8,36,148,148,rule);
    screen->setTextDatum(TL_DATUM);
    struct { int y; uint8_t size; uint16_t color; const char *text; } lines[]={
        {38,1,TFT_WHITE,"1. Scan with your phone"},
        {50,1,TFT_WHITE,"   camera, or join:"},
        {66,2,accent,apName},
        {92,1,TFT_WHITE,"   Password:"},
        {106,2,accent,apPassword},
        {136,1,TFT_WHITE,"2. Follow the page that"},
        {148,1,TFT_WHITE,"   opens, or browse to"},
        {162,2,accent,"192.168.4.1"},
    };
    for(const auto &line : lines) {
        screen->setTextSize(line.size);
        screen->setTextColor(line.color,paper);
        text::say(*screen,line.text,166,line.y);
    }
    idleStatus();
}

static const char page[] PROGMEM = R"HTML(<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>TSRS Crew Wi-Fi setup</title>
<style>
body{margin:0;background:#101719;color:#eef5f1;font:17px/1.45 system-ui,sans-serif}
main{max-width:440px;margin:auto;padding:20px}
h1{font-size:24px;margin:8px 0 4px}
p{color:#bbcbcc;margin:6px 0 14px}
button,input{font:inherit;width:100%;box-sizing:border-box;border-radius:9px;padding:13px 14px;margin:5px 0}
button{background:#1c2a2d;color:#eef5f1;border:1px solid #445458;text-align:left;display:flex;justify-content:space-between;gap:12px}
button.go{background:#86f0a7;color:#0e2217;border:0;font-weight:700;justify-content:center}
button.pick{border-color:#86f0a7}
button:disabled{opacity:.5}
input{background:#0b1012;color:#fff;border:1px solid #607276}
label{display:block;margin-top:12px;font-weight:600}
label.show{font-weight:400}
label.show input{width:auto;margin-right:6px}
small{color:#bbcbcc;white-space:nowrap}
#msg{min-height:1.5em;font-weight:600}
#msg.ok{color:#86f0a7}
#msg.bad{color:#ffbe63}
</style>
<main><h1 data-t>TSRS Crew Wi-Fi setup</h1>
<p data-t>Choose your home Wi-Fi. The clock uses 2.4 GHz networks.</p>
<div id="list"></div>
<button id="again" type="button" data-t>Search again</button>
<button id="other" type="button" data-t>My network is not listed</button>
<form id="form" hidden>
<div id="manual"><label for="name" data-t>Network name</label>
<input id="name" maxlength="32" autocapitalize="none" autocorrect="off" spellcheck="false"></div>
<div id="secret"><label for="pass" data-t>Wi-Fi password</label>
<input id="pass" type="password" maxlength="64" autocapitalize="none" autocorrect="off" spellcheck="false">
<label class="show"><input id="show" type="checkbox"><span data-t>Show password</span></label></div>
<button class="go" id="go" data-t>Connect the clock</button></form>
<p id="msg" role="status"></p></main>
<script>
const $=id=>document.getElementById(id),enc=new TextEncoder,dec=new TextDecoder;
const hex=s=>Array.from(enc.encode(s),b=>b.toString(16).padStart(2,'0')).join('');
const unhex=h=>dec.decode(new Uint8Array((h.match(/../g)||[]).map(x=>parseInt(x,16))));
const wait=ms=>new Promise(r=>setTimeout(r,ms));
let chosen=null,open=false;
// The page follows the phone's language, not the clock's.
const T={pt:{
'TSRS Crew Wi-Fi setup':'Configurar o Wi-Fi do TSRS Crew',
'Choose your home Wi-Fi. The clock uses 2.4 GHz networks.':'Escolha o Wi-Fi da sua casa. O relógio usa redes de 2,4 GHz.',
'Search again':'Buscar de novo','My network is not listed':'Minha rede não está na lista',
'Network name':'Nome da rede','Wi-Fi password':'Senha do Wi-Fi','Show password':'Mostrar a senha',
'Connect the clock':'Conectar o relógio',
'No networks found. Search again or enter the name.':'Nenhuma rede encontrada. Busque de novo ou digite o nome.',
'open, ':'aberta, ','strong':'forte','good':'bom','weak':'fraco',
'Looking for networks…':'Procurando redes…','Enter the network name.':'Digite o nome da rede.',
'Wi-Fi passwords have at least 8 characters.':'Senhas de Wi-Fi têm pelo menos 8 caracteres.',
'Connecting the clock. This can take 30 seconds.':'Conectando o relógio. Pode levar 30 segundos.',
'The clock did not accept that. Check the name and password.':'O relógio não aceitou. Confira o nome e a senha.',
'Connected. The clock is restarting and will show the time shortly. You can close this page.':'Conectado. O relógio está reiniciando e logo mostrará a hora. Você pode fechar esta página.',
' Try again.':' Tente de novo.',
'Lost contact with the clock. Look at its screen: if it shows the time, setup worked.':'Perdi o contato com o relógio. Olhe a tela dele: se mostrar a hora, a configuração funcionou.',
'The clock cannot see that network.':'O relógio não encontra essa rede.','The password looks wrong.':'A senha parece errada.',
'The network did not answer.':'A rede não respondeu.','The network refused the clock.':'A rede recusou o relógio.'
},es:{
'TSRS Crew Wi-Fi setup':'Configurar el Wi-Fi del TSRS Crew',
'Choose your home Wi-Fi. The clock uses 2.4 GHz networks.':'Elige el Wi-Fi de tu casa. El reloj usa redes de 2,4 GHz.',
'Search again':'Buscar de nuevo','My network is not listed':'Mi red no aparece',
'Network name':'Nombre de la red','Wi-Fi password':'Contraseña del Wi-Fi','Show password':'Mostrar la contraseña',
'Connect the clock':'Conectar el reloj',
'No networks found. Search again or enter the name.':'No se encontraron redes. Busca de nuevo o escribe el nombre.',
'open, ':'abierta, ','strong':'fuerte','good':'buena','weak':'débil',
'Looking for networks…':'Buscando redes…','Enter the network name.':'Escribe el nombre de la red.',
'Wi-Fi passwords have at least 8 characters.':'Las contraseñas de Wi-Fi tienen al menos 8 caracteres.',
'Connecting the clock. This can take 30 seconds.':'Conectando el reloj. Puede tardar 30 segundos.',
'The clock did not accept that. Check the name and password.':'El reloj no lo aceptó. Revisa el nombre y la contraseña.',
'Connected. The clock is restarting and will show the time shortly. You can close this page.':'Conectado. El reloj se está reiniciando y pronto mostrará la hora. Puedes cerrar esta página.',
' Try again.':' Inténtalo de nuevo.',
'Lost contact with the clock. Look at its screen: if it shows the time, setup worked.':'Se perdió el contacto con el reloj. Mira su pantalla: si muestra la hora, la configuración funcionó.',
'The clock cannot see that network.':'El reloj no ve esa red.','The password looks wrong.':'La contraseña parece incorrecta.',
'The network did not answer.':'La red no respondió.','The network refused the clock.':'La red rechazó el reloj.'
}}[(navigator.language||'').slice(0,2).toLowerCase()]||{},t=s=>T[s]||s;
document.querySelectorAll('[data-t]').forEach(e=>e.textContent=t(e.textContent));
document.title=t(document.title);
function say(text,kind){$('msg').textContent=t(text);$('msg').className=kind||'';}
function note(text){const p=document.createElement('p');p.textContent=t(text);$('list').replaceChildren(p);}
function pick(net,button){
  chosen=net?net.s:null;open=!!net&&!net.l;
  document.querySelectorAll('.pick').forEach(b=>b.classList.remove('pick'));
  if(button)button.classList.add('pick');
  $('form').hidden=false;$('manual').hidden=!!net;$('secret').hidden=open;
  say('');(net?$('pass'):$('name')).focus();
}
function show(nets){
  if(!nets.length){note('No networks found. Search again or enter the name.');return;}
  $('list').replaceChildren(...nets.map(net=>{
    const b=document.createElement('button'),name=document.createElement('span'),info=document.createElement('small');
    b.type='button';name.textContent=unhex(net.s);
    info.textContent=t(net.l?'':'open, ')+t(net.r>-60?'strong':net.r>-75?'good':'weak');
    b.append(name,info);b.onclick=()=>pick(net,b);return b;}));
}
async function scan(fresh){
  note('Looking for networks…');
  for(let i=0;i<25;i++){
    try{const r=await(await fetch('/scan'+(fresh&&!i?'?fresh=1':''))).json();if(!r.busy){show(r.nets);return;}}catch(e){}
    await wait(1000);
  }
  note('No networks found. Search again or enter the name.');
}
$('again').onclick=()=>scan(true);
$('other').onclick=()=>pick(null,$('other'));
$('show').onchange=()=>{$('pass').type=$('show').checked?'text':'password';};
$('form').onsubmit=async event=>{
  event.preventDefault();
  const s=chosen||hex($('name').value),p=open?'':$('pass').value;
  if(!s){say('Enter the network name.','bad');return;}
  if(p.length&&p.length<8||chosen&&!open&&!p.length){say('Wi-Fi passwords have at least 8 characters.','bad');return;}
  $('go').disabled=true;say('Connecting the clock. This can take 30 seconds.');
  try{
    const r=await fetch('/join',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'s='+s+'&p='+encodeURIComponent(p)});
    if(!r.ok)throw 0;
  }catch(e){say('The clock did not accept that. Check the name and password.','bad');$('go').disabled=false;return;}
  let misses=0;
  for(let i=0;i<45;i++){
    await wait(1000);
    try{
      const r=await(await fetch('/status')).json();misses=0;
      if(r.state=='joined'){say('Connected. The clock is restarting and will show the time shortly. You can close this page.','ok');return;}
      if(r.state=='failed'){say(t(r.why)+t(' Try again.'),'bad');$('go').disabled=false;return;}
    }catch(e){if(++misses>=8)break;}
  }
  say('Lost contact with the clock. Look at its screen: if it shows the time, setup worked.','bad');$('go').disabled=false;
};
scan(false);
</script>)HTML";

inline void sendJson(int code,const String &body) {
    server->sendHeader("Cache-Control","no-store");
    server->send(code,"application/json",body);
}

inline void handleScan() {
    if(state==Joining || state==Joined) return sendJson(200,"{\"busy\":true}");
    int found=WiFi.scanComplete();
    if(server->hasArg("fresh") || found==WIFI_SCAN_FAILED) {
        if(found!=WIFI_SCAN_RUNNING) {
            WiFi.scanDelete();
            WiFi.scanNetworks(true);
        }
        return sendJson(200,"{\"busy\":true}");
    }
    if(found==WIFI_SCAN_RUNNING) return sendJson(200,"{\"busy\":true}");
    String body="{\"busy\":false,\"nets\":[";
    int listed=0;
    for(int i=0;i<found && i<64 && listed<24;++i) {
        String name=WiFi.SSID(i);
        if(!name.length() || name.length()>32) continue;
        bool repeat=false;
        for(int k=0;k<i && !repeat;++k) repeat=WiFi.SSID(k)==name;
        if(repeat) continue;
        char encoded[65];
        portalmodel::hex(name.c_str(),name.length(),encoded);
        if(listed++) body+=',';
        body+="{\"s\":\"";
        body+=encoded;
        body+="\",\"r\":";
        body+=WiFi.RSSI(i);
        body+=",\"l\":";
        body+=WiFi.encryptionType(i)==WIFI_AUTH_OPEN ? 0 : 1;
        body+='}';
    }
    body+="]}";
    sendJson(200,body);
}

inline void handleJoin() {
    if(state==Joining || state==Joined) return sendJson(409,"{\"ok\":false}");
    String name=server->arg("s"), password=server->arg("p");
    phone::Entry entry{};
    if(!name.length() || !usbwifi::decode(name.c_str(),name.length(),entry.ssid) ||
       !portalmodel::passwordOk(password.c_str(),password.length()))
        return sendJson(400,"{\"ok\":false}");
    memcpy(entry.password,password.c_str(),password.length());
    pending=entry;
    state=Joining;
    begun=false;
    drops=0;
    started=millis();
    status("Joining your Wi-Fi",TFT_WHITE,"This can take 30 seconds");
    sendJson(200,"{\"ok\":true}");
}

inline void handleStatus() {
    String body="{\"state\":\"";
    body+=state==Joining ? "joining" : state==Joined ? "joined" : state==Failed ? "failed" : "idle";
    body+="\",\"why\":\"";
    body+=state==Failed ? portalmodel::why(lastReason) : "";
    body+="\"}";
    sendJson(200,body);
}

inline void fail(unsigned code) {
    WiFi.disconnect();
    lastReason=code;
    state=Failed;
    started=millis();
    Serial.printf("Portal join failed reason=%u\n",code);
    status("Could not join",warn,portalmodel::brief(code));
}

inline void leave(const char *text) {
    state=Leaving;
    since=millis();
    status(text,TFT_WHITE,"Restarting");
}

inline void begin(TFT_eSPI &lcd,bool mayCancel,bool first=false) {
    active=true;
    cancellable=mayCancel;
    firstRun=first;
    screen=&lcd;
    lcd.fillScreen(paper);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextSize(2);
    lcd.setTextColor(TFT_WHITE,paper);
    text::say(lcd,"Starting Wi-Fi setup",160,115);
    pinMode(CREW_SETUP_BUTTON,INPUT_PULLUP);
    touch::begin();
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    WiFi.onEvent([](WiFiEvent_t event,WiFiEventInfo_t info) {
        if(event==ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
            reason=info.wifi_sta_disconnected.reason;
            dropped=true;
        } else if(event==ARDUINO_EVENT_WIFI_AP_STACONNECTED) visitor=true;
    });
    WiFi.mode(WIFI_AP_STA);
    uint8_t mac[6];
    esp_wifi_get_mac(WIFI_IF_STA,mac);
    snprintf(apName,sizeof(apName),"TSRS-%02X%02X",mac[4],mac[5]);
    // The radio is running, so esp_random() is seeded from hardware noise.
    static const char alphabet[]="abcdefghjkmnpqrstuvwxyz23456789";
    for(int i=0;i<8;++i) apPassword[i]=alphabet[esp_random()%(sizeof(alphabet)-1)];
    apPassword[8]=0;
    if(!WiFi.softAP(apName,apPassword,1,0,2)) {
        Serial.println("Portal network failed to start");
        return leave("Wi-Fi setup failed");
    }
    WiFi.scanNetworks(true);
    dns=new DNSServer;
    dns->start(53,"*",WiFi.softAPIP());
    server=new WebServer(80);
    server->on("/",HTTP_GET,[] {
        server->sendHeader("Cache-Control","no-store");
        server->send_P(200,"text/html",page);
    });
    server->on("/scan",HTTP_GET,handleScan);
    server->on("/join",HTTP_POST,handleJoin);
    server->on("/status",HTTP_GET,handleStatus);
    // Phones probe a known address after joining. Any other request is sent
    // to the setup page, which makes them offer it straight away.
    server->onNotFound([] {
        server->sendHeader("Location","http://192.168.4.1/");
        server->send(302,"text/plain","");
    });
    server->begin();
    started=millis();
    draw();
    Serial.printf("Portal ready network=%s cancellable=%d\n",apName,int(cancellable));
}

inline void tick() {
    const uint32_t now=millis();
    if(state==Leaving) {
        if(now-since>=2500) ESP.restart();
        return;
    }
    dns->processNextRequest();
    server->handleClient();
    if(state==Joined) {
        if(now-since>=5000) ESP.restart(); // Time for the page to read the result.
        return;
    }
    if(state==Joining) {
        const bool attempt=!begun || dropped.exchange(false);
        if(!begun) {
            if(WiFi.scanComplete()==WIFI_SCAN_RUNNING && now-started<8000) return;
            WiFi.scanDelete();
            begun=true;
            since=now;
            reason=0;
            dropped=false;
        } else if(WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())) {
            const bool saved=phone::save(pending);
            Serial.println(saved ? "Portal profile saved" : "Portal save failed");
            state=Joined;
            since=now;
            status(saved ? "Connected!" : "Save failed",saved ? accent : warn,"Restarting");
            return;
        } else if(now-since>=joinMs) return fail(reason.load());
        if(attempt) {
            if(++drops>3) return fail(reason.load());
            WiFi.begin(pending.ssid,pending.password[0] ? pending.password : nullptr);
        }
        return;
    }
    static bool shown=false;
    if(visitor && !shown && state==Idle) {
        shown=true;
        idleStatus();
    }
    if(!cancellable) return;
    const bool tapped=touch::poll(now).fresh || digitalRead(CREW_SETUP_BUTTON)==LOW;
    if(firstRun) {
        if(!tapped) return; // Nothing else to show, so wait as long as it takes.
        Preferences prefs;
        const bool saved=prefs.begin("crew-wifi",false) && prefs.putBool("offline",true);
        Serial.printf("Portal skipped, running without Wi-Fi %s\n",saved ? "saved" : "not saved");
        leave("Without Wi-Fi");
    } else if(tapped) leave("Setup cancelled");
    else if(now-started>=idleMs) leave("Setup timed out");
}
}
