#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "Themes.hpp"

// Screen text in English, Portuguese and Spanish, free of Arduino calls for
// host tests. The code names every text in English, and tr() swaps in the
// chosen language where the table has it. Text the table lacks, such as a
// number or a version, passes through unchanged.
namespace lang {
enum Language : uint8_t { English, Portuguese, Spanish, count };
static uint8_t now=English;
constexpr const char *names[count]={"English","Português","Español"};

// A key may carry the row's English label before a bar, for words that need
// a different translation in different rows.
struct Entry { const char *en, *pt, *es; };
constexpr Entry table[]={
    // Menu page titles and the buttons under them. No accents: the
    // capitals fill the whole height of the font.
    {"SETTINGS","AJUSTES","AJUSTES"},{"TIMER","TIMER","TIMER"},{"LOOK","VISUAL","ASPECTO"},{"ALARM","ALARME","ALARMA"},
    {"RING","TOQUE","AVISO"},{"NIGHT","NOITE","NOCHE"},{"TIME","HORA","HORA"},
    {"DATE","DATA","FECHA"},{"ZONE","FUSO","ZONA"},{"WEATHER","CLIMA","CLIMA"},{"SYSTEM","SISTEMA","SISTEMA"},
    {"DONE","PRONTO","LISTO"},
    // Row labels.
    {"Language","Idioma","Idioma"},{"Hours","Formato","Formato"},{"Date","Data","Fecha"},
    {"Light","Brilho","Brillo"},{"Theme","Tema","Tema"},{"Crew","Equipe","Equipo"},
    {"Alarm","Alarme","Alarma"},{"Hour","Hora","Hora"},{"Minute","Minuto","Minuto"},
    {"Sound","Som","Sonido"},{"Days","Dias","Días"},{"Snooze","Soneca","Repetir"},
    {"Tone","Toque","Tono"},{"Screen","Tela","Pantalla"},{"From","De","Desde"},
    {"Until","Até","Hasta"},{"Day","Dia","Día"},{"Month","Mês","Mes"},{"Year","Ano","Año"},
    {"Set by","Origem","Origen"},{"Clock chip","Módulo","Módulo"},
    {"Offset","Diferença","Diferencia"},{"Source","Origem","Origen"},
    {"Version","Versão","Versión"},{"Update","Atualizar","Actualizar"},
    // Row values.
    {"24-hour","24 horas","24 horas"},{"12-hour","12 horas","12 horas"},
    {"DD/MM/YYYY","DD/MM/AAAA","DD/MM/AAAA"},{"MM/DD/YYYY","MM/DD/AAAA","MM/DD/AAAA"},
    {"YYYY-MM-DD","AAAA-MM-DD","AAAA-MM-DD"},
    {"Bright","Forte","Fuerte"},{"Light|Dim","Fraco","Tenue"},
    {"Set up","Configurar","Configurar"},{"Tap again","Toque de novo","Toca otra vez"},
    {"Site","Obra","Obra"},{"Amber","Laranja","Naranja"},{"Ice","Gelo","Hielo"},
    {"Paper","Papel","Papel"},{"Builders","Construtores","Obreros"},{"Robots","Robôs","Robots"},
    {"Astronauts","Astronautas","Astronautas"},
    CUSTOM_CREW_NAMES
    {"Alarm|On","Ligado","Activada"},{"Alarm|Off","Desligado","Apagada"},
    {"Play","Tocar","Probar"},{"Every day","Todo dia","Cada día"},{"Mon-Fri","Seg-Sex","Lun-Vie"},
    {"Sat-Sun","Sáb-Dom","Sáb-Dom"},{"Snooze|Off","Desligada","No"},
    {"Chime","Suave","Suave"},{"Beeps","Bipes","Pitidos"},
    {"Screen|Dim","Fraca","Tenue"},{"Screen|Off","Apagada","Apagada"},
    {"Set by|Not set","Sem ajuste","Sin ajustar"},{"Hand","Manual","Manual"},
    {"Battery","Bateria","Batería"},{"None","Nenhum","Ninguno"},
    {"Clock chip|Not set","Sem hora","Sin hora"},{"Running","Ativo","Activo"},
    {"Automatic","Automático","Automático"},{"Source|Not set","Sem fuso","Sin zona"},
    {"Default","Padrão","Estándar"},{"Checking","Buscando","Buscando"},
    {"Chosen","Escolhido","Elegida"},{"Check","Verificar","Buscar"},{"Available","Disponível","Disponible"},
    {"Feb","Fev","Feb"},{"Apr","Abr","Abr"},{"May","Mai","May"},{"Aug","Ago","Ago"},
    {"Sep","Set","Sep"},{"Oct","Out","Oct"},{"Dec","Dez","Dic"},{"Jan","Jan","Ene"},
    // Cities on the ZONE page that have their own name in the language.
    {"Mexico City","Cid. do México","Ciudad de México"},{"Bogota","Bogotá","Bogotá"},
    {"New York","Nova York","Nueva York"},{"Sao Paulo","São Paulo","São Paulo"},
    {"Azores","Açores","Azores"},{"London","Londres","Londres"},{"Lisbon","Lisboa","Lisboa"},
    {"Paris","Paris","París"},{"Berlin","Berlim","Berlín"},{"Rome","Roma","Roma"},
    {"Johannesburg","Joanesburgo","Johannesburgo"},{"Cairo","Cairo","El Cairo"},
    {"Athens","Atenas","Atenas"},{"Kyiv","Kiev","Kiev"},{"Jerusalem","Jerusalém","Jerusalén"},
    {"Istanbul","Istambul","Estambul"},{"Moscow","Moscou","Moscú"},{"Riyadh","Riad","Riad"},
    {"Tehran","Teerã","Teherán"},{"Kolkata","Calcutá","Calcuta"},{"Jakarta","Jacarta","Yakarta"},
    {"Shanghai","Xangai","Shanghái"},{"Singapore","Singapura","Singapur"},
    {"Tokyo","Tóquio","Tokio"},{"Seoul","Seul","Seúl"},{"Sydney","Sydney","Sídney"},
    // The clock face, the opening screen and the ringing alarm.
    {"TAP TO SET THE TIME","TOQUE PARA AJUSTAR","TOCA PARA AJUSTAR"},
    {"Wi-Fi connected","Wi-Fi conectado","Wi-Fi conectado"},
    {"Wi-Fi offline","Sem Wi-Fi","Sin Wi-Fi"},
    {"Wi-Fi connecting","Conectando ao Wi-Fi","Conectando al Wi-Fi"},
    {"Waiting for time","Aguardando a hora","Esperando la hora"},
    {"Time from battery clock","Hora do módulo","Hora del módulo"},
    {"Time synchronized","Hora sincronizada","Hora sincronizada"},
    {"Time zone chosen","Fuso escolhido","Zona elegida"},
    {"Time zone from Wi-Fi","Fuso pelo Wi-Fi","Zona por Wi-Fi"},
    {"Checking Wi-Fi zone","Buscando o fuso","Buscando la zona"},
    {"Time zone fallback","Fuso padrão","Zona estándar"},
    {"SNOOZE","SONECA","REPETIR"},{"STOP","PARAR","PARAR"},
    // Timer and stopwatch.
    {"Minutes","Minutos","Minutos"},{"Timer","Regressiva","Regresiva"},
    {"Stopwatch","Cronômetro","Cronómetro"},{"Start","Iniciar","Iniciar"},
    // Weather.
    {"Show","Mostrar","Mostrar"},{"Show|Off","Desligado","No"},{"Now","Agora","Ahora"},
    {"Data from MET Norway","Dados do MET Norway","Datos de MET Norway"},
    {"No place","Sem local","Sin lugar"},{"Waiting","Aguardando","Esperando"},
    // Touch calibration.
    {"Touch","Tela tátil","Táctil"},{"Calibrate","Calibrar","Calibrar"},
    {"Press the cross","Toque na cruz","Toca la cruz"},{"Release","Solte","Suelta"},
    {"Try again","Tente de novo","Otra vez"},{"Touch calibrated","Toque calibrado","Táctil calibrado"},
    {"Touch not changed","Nada foi alterado","Sin cambios"},
    // Updates.
    {"UPDATE","ATUALIZAR","ACTUALIZAR"},{"This clock has","Este relógio tem","Este reloj tiene"},
    {"Checking...","Verificando...","Buscando..."},
    {"Up to date","Já está atualizado","Ya está al día"},
    {"Tap to go back","Toque para voltar","Toca para volver"},
    {"Could not update","Falha ao atualizar","No se pudo actualizar"},
    {"Done. Restarting","Pronto. Reiniciando","Listo. Reiniciando"},
    {"Installing","Instalando","Instalando"},
    {"Keep the clock plugged in","Mantenha o relógio ligado","Mantén el reloj enchufado"},
    {"is ready","disponível","disponible"},
    {"Takes about two minutes","Leva uns dois minutos","Tarda unos dos minutos"},
    {"INSTALL","INSTALAR","INSTALAR"},{"LATER","DEPOIS","LUEGO"},
    {"Out of memory","Sem memória","Sin memoria"},
    {"Server unreachable","Servidor fora do ar","Servidor no disponible"},
    {"Bad update list","Lista inválida","Lista no válida"},
    {"No checksum","Sem verificação","Sin verificación"},{"Not signed","Sem assinatura","Sin firma"},
    {"Bad signature","Assinatura inválida","Firma no válida"},
    {"Bad download link","Link inválido","Enlace no válido"},
    {"No update slot","Sem espaço","Sin espacio"},
    {"Download failed","Falha no download","Falló la descarga"},
    {"Update too large","Arquivo grande demais","Archivo demasiado grande"},
    {"Cannot write","Erro ao gravar","Error al grabar"},
    {"Download cut short","Download incompleto","Descarga incompleta"},
    {"Checksum mismatch","Arquivo corrompido","Archivo dañado"},
    {"Bad image","Arquivo inválido","Archivo no válido"},
    {"Cannot switch","Erro ao ativar","Error al activar"},
    {"No update server set","Sem servidor","Sin servidor"},
    {"Bad server address","Endereço inválido","Dirección no válida"},
    {"No Wi-Fi","Sem Wi-Fi","Sin Wi-Fi"},
    // Wi-Fi setup on the clock's screen.
    {"WI-FI SETUP","CONFIGURAR WI-FI","CONFIGURAR WI-FI"},
    {"Starting Wi-Fi setup","Abrindo o Wi-Fi","Abriendo el Wi-Fi"},
    {"1. Scan with your phone","1. Aponte a câmera do","1. Escanea con la cámara"},
    {"   camera, or join:","   celular, ou entre em:","   del móvil, o únete a:"},
    {"   Password:","   Senha:","   Clave:"},
    {"2. Follow the page that","2. Siga a página que","2. Sigue la página que"},
    {"   opens, or browse to","   abrir, ou acesse","   se abre, o visita"},
    {"Phone connected","Celular conectado","Móvil conectado"},
    {"Waiting for phone","Aguardando o celular","Esperando el móvil"},
    {"No Wi-Fi? Tap the screen to set the time by hand",
     "Sem Wi-Fi? Toque na tela para acertar a hora",
     "Sin Wi-Fi? Toca la pantalla para poner la hora"},
    {"Tap the screen to cancel","Toque na tela para cancelar","Toca la pantalla para cancelar"},
    {"Joining your Wi-Fi","Conectando ao Wi-Fi","Conectando al Wi-Fi"},
    {"This can take 30 seconds","Pode levar 30 segundos","Puede tardar 30 segundos"},
    {"Could not join","Sem conexão","Sin conexión"},
    {"Network not found","Rede não encontrada","Red no encontrada"},
    {"Wrong password?","Senha errada?","Clave incorrecta?"},
    {"No answer","Sem resposta","Sin respuesta"},{"Network refused","Rede recusou","Red rechazada"},
    {"Restarting","Reiniciando","Reiniciando"},{"Connected!","Conectado!","Conectado!"},
    {"Save failed","Erro ao salvar","Error al guardar"},
    {"Wi-Fi setup failed","Falha no Wi-Fi","Fallo del Wi-Fi"},
    {"Without Wi-Fi","Sem Wi-Fi","Sin Wi-Fi"},
    {"Setup cancelled","Cancelado","Cancelado"},{"Setup timed out","Tempo esgotado","Tiempo agotado"}};

inline const char *find(const char *key) {
    for(const Entry &entry : table)
        if(!strcmp(key,entry.en)) return now==Portuguese ? entry.pt : entry.es;
    return nullptr;
}

inline const char *tr(const char *text) {
    if(now==English || now>=count) return text;
    const char *found=find(text);
    return found ? found : text;
}

// For a word that reads differently in another row: looks for "row|word" first.
inline const char *tr(const char *row,const char *text) {
    if(now==English || now>=count) return text;
    char key[48];
    const int length=snprintf(key,sizeof(key),"%s|%s",row,text);
    const char *found=length>0 && length<int(sizeof(key)) ? find(key) : nullptr;
    return found ? found : tr(text);
}

// The built-in font has no accented letters. Each is drawn as its plain
// letter with a mark added: two rows of five dots above a lower-case letter,
// or one row below it for the cedilla.
enum Mark : uint8_t { Plain, Acute, Circumflex, Tilde, Diaeresis, Cedilla };
struct Glyph { char letter; Mark mark; };

// Reads one character of UTF-8 text and moves past it. Anything the font
// cannot show comes back as a question mark.
inline Glyph next(const char *&text) {
    const unsigned char first=(unsigned char)*text++;
    if(first<0x80) return {char(first),Plain};
    unsigned code=0;
    int more=first>=0xf0 ? 3 : first>=0xe0 ? 2 : first>=0xc0 ? 1 : 0;
    code=first&(0x3f>>more);
    for(;more>0 && ((unsigned char)*text&0xc0)==0x80;--more) code=code<<6|((unsigned char)*text++&0x3f);
    switch(code) {
    case 0xe1: return {'a',Acute};      case 0xe9: return {'e',Acute};
    case 0xed: return {'i',Acute};      case 0xf3: return {'o',Acute};
    case 0xfa: return {'u',Acute};      case 0xe2: return {'a',Circumflex};
    case 0xea: return {'e',Circumflex}; case 0xf4: return {'o',Circumflex};
    case 0xe3: return {'a',Tilde};      case 0xf5: return {'o',Tilde};
    case 0xf1: return {'n',Tilde};      case 0xfc: return {'u',Diaeresis};
    case 0xe7: return {'c',Cedilla};
    }
    return {'?',Plain};
}

inline int length(const char *text) {
    int n=0;
    while(*text) { next(text); ++n; }
    return n;
}

// True when every character can be drawn.
inline bool drawable(const char *text) {
    while(*text) {
        const unsigned char first=(unsigned char)*text;
        const Glyph glyph=next(text);
        if(first<32 || first==127 || (first>=0x80 && glyph.mark==Plain)) return false;
    }
    return true;
}

// The mark's dots, five bits a row with the left column highest. top and
// under are the two rows above the letter, below is the row beneath it.
// The tilde keeps to the top row: any lower and it joins the n into an M.
struct Dots { uint8_t top, under, below; };
constexpr Dots dots(Mark mark) {
    return mark==Acute ? Dots{0b00010,0b00100,0} : mark==Circumflex ? Dots{0b00100,0b01010,0} :
           mark==Tilde ? Dots{0b01101,0,0} : mark==Diaeresis ? Dots{0b01010,0,0} :
           mark==Cedilla ? Dots{0,0,0b00100} : Dots{0,0,0};
}
}
