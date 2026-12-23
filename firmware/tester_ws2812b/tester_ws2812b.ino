/*
  ==========================================================================
  Tester WS2812B - firmware ESP8266
  ==========================================================================
  Progetto : Tester WS2812B - https://www.emgi.it
  Data     : 21/12/2026
  Scheda   : NodeMCU ESP8266 ESP-12E  (FQBN esp8266:esp8266:nodemcuv2, flash 4MB FS 2MB)
  Librerie : NeoPixelBus (Makuna), WiFiManager (tzapu), LittleFS, ESP8266WebServer,
             ESP8266mDNS, ArduinoOTA (incluse nel core tranne le prime due)

  Collegamenti
  | Funzione                        | Pin NodeMCU | GPIO   | Note                                  |
  |---------------------------------|-------------|--------|---------------------------------------|
  | Dati WS2812B -> 74AHCT125 1A    | D4          | GPIO2  | UART1 (NeoEsp8266Uart1Ws2812xMethod)  |
  | Pulsante MODO                   | D5          | GPIO14 | INPUT_PULLUP, verso GND               |
  | Pulsante SU                     | D6          | GPIO12 | INPUT_PULLUP, verso GND               |
  | Pulsante GIU'                   | D7          | GPIO13 | INPUT_PULLUP, verso GND               |
  | Potenziometro (cursore)         | A0          | ADC    | estremi a 3,3V e GND                  |

  Uso
  - MODO breve : Rosso -> Verde -> Blu -> Bianco -> LED singolo -> Riempimento -> Spento
  - MODO 3 s   : salva numero LED e preferenze (lampeggio verde del primo LED)
  - SU / GIU'  : LED singolo = sposta il LED acceso (con giro); tenuto = scorre di 1 in 1
                 altre modalita' = numero LED +-1; tenuto = passi da 10 ripetuti
  - Potenziometro: luminosita' 0-100% (dopo un comando web torna a comandare solo se girato)
  - Web: http://tester-ws2812b.local  (oppure IP sulla seriale, 115200 baud)
  - WiFi: WiFiManager, AP di configurazione "Tester-WS2812B" (portale 3 min, poi il
          tester continua a funzionare coi pulsanti). Nessuna credenziale nel codice.
  - Limite di corrente software sempre attivo (max 1,8 A, stima 20 mA per canale a 255).
  ==========================================================================
*/

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <ArduinoOTA.h>
#include <LittleFS.h>
#include <WiFiManager.h>
#include <NeoPixelBus.h>

// ------------------------------------------------------------------------
// Costanti di configurazione
// ------------------------------------------------------------------------
static const uint16_t LED_MAX            = 300;     // LED massimi (buffer)
static const uint16_t LED_DEFAULT        = 8;       // numero LED al primo avvio

static const uint8_t  PIN_MODO           = 14;      // D5
static const uint8_t  PIN_SU             = 12;      // D6
static const uint8_t  PIN_GIU            = 13;      // D7
static const uint8_t  PIN_POT            = A0;

static const uint16_t LIMITE_MA_MAX      = 1800;    // limite assoluto (LM2596 ~2 A)
static const uint16_t LIMITE_MA_MIN      = 500;
static const uint16_t MA_PER_CANALE      = 20;      // stima mA per canale a 255

static const uint16_t VEL_RIEMP_MIN      = 10;      // ms per LED nel riempimento
static const uint16_t VEL_RIEMP_MAX      = 2000;
static const uint16_t VEL_RIEMP_DEFAULT  = 100;
static const uint16_t PAUSA_RIEMP_MS     = 1000;    // pausa a striscia piena

static const uint16_t ANTIRIMBALZO_MS    = 30;
static const uint16_t MODO_SALVA_MS      = 3000;    // MODO tenuto -> salva
static const uint16_t LUNGO_MS           = 600;     // SU/GIU' tenuti -> ripetizione
static const uint16_t RIPETI_N_MS        = 250;     // ripetizione passi da 10
static const uint16_t RIPETI_LED_MS      = 150;     // ripetizione LED singolo

static const uint16_t POT_PERIODO_MS     = 50;      // lettura A0 (non troppo spesso: disturba il WiFi)
static const uint8_t  POT_CAMPIONI       = 8;       // media mobile
static const uint16_t POT_ISTERESI       = 8;       // conteggi ADC (~0,8%)
static const uint16_t POT_RIPRESA        = 40;      // conteggi per riprendere il comando dopo il web

static const uint32_t PORTALE_TIMEOUT_S  = 180;     // portale WiFiManager
static const uint32_t CONNESSIONE_TIMEOUT_S = 10;   // tentativo con credenziali salvate

static const char*    NOME_AP            = "Tester-WS2812B";
static const char*    NOME_HOST          = "tester-ws2812b";
static const char*    FILE_CONFIG        = "/config.bin";
static const uint32_t CONFIG_MAGIC       = 0x57533132UL;   // "WS12"
static const uint8_t  CONFIG_VERSIONE    = 1;

// ------------------------------------------------------------------------
// Striscia: GRB 800 kHz su UART1 (GPIO2). L'ordine RGB si ottiene scambiando
// rosso e verde via software, cosi' il tipo della striscia resta unico.
// ------------------------------------------------------------------------
NeoPixelBus<NeoGrbFeature, NeoEsp8266Uart1Ws2812xMethod> striscia(LED_MAX);

ESP8266WebServer server(80);
WiFiManager wm;

// ------------------------------------------------------------------------
// Modalita' (macchina a stati)
// ------------------------------------------------------------------------
enum Modo : uint8_t { M_ROSSO = 0, M_VERDE, M_BLU, M_BIANCO, M_SINGOLO, M_RIEMPIMENTO, M_SPENTO, M_NUM };
static const char* const NOMI_MODO[M_NUM] = { "Rosso", "Verde", "Blu", "Bianco", "LED singolo", "Riempimento", "Spento" };

// Colori del riempimento
enum ColoreRiemp : uint8_t { CR_BIANCO_RID = 0, CR_ROSSO, CR_VERDE, CR_BLU, CR_BIANCO, CR_NUM };
static const char* const NOMI_COL_RIEMP[CR_NUM] = { "Bianco ridotto", "Rosso", "Verde", "Blu", "Bianco pieno" };

// Preferenze salvate in LittleFS
struct Config {
  uint32_t magic;
  uint8_t  versione;
  uint8_t  ordineRgb;     // 0 = GRB (WS2812B), 1 = RGB
  uint8_t  coloreRiemp;   // ColoreRiemp
  uint8_t  riservato;
  uint16_t numLed;        // 1..300
  uint16_t velRiemp;      // ms per LED
  uint16_t limiteMa;      // 500..1800
};
Config cfg;

// Stato di funzionamento
Modo     modo          = M_ROSSO;
uint16_t ledSingolo    = 0;       // indice 0-based
uint8_t  lumRichiesta  = 50;      // % richiesta (pot o web)
uint8_t  lumEffLivello = 0;       // livello 0-255 effettivamente applicato
uint16_t correnteMa    = 0;       // stima corrente del fotogramma
bool     ridotta       = false;   // true se il limite di corrente e' intervenuto

// Riempimento
uint16_t riempPos      = 0;       // LED accesi nel riempimento
bool     riempPausa    = false;
uint32_t riempT        = 0;

// Lampeggio di conferma salvataggio
uint32_t lampeggioInizio = 0;
bool     lampeggioAttivo = false;
static const uint16_t LAMPEGGIO_MS = 600;   // 3 lampi da 100 ms acceso/spento

// Potenziometro
uint16_t potBuf[POT_CAMPIONI];
uint8_t  potIdx        = 0;
uint32_t potSomma      = 0;
uint16_t potMedia      = 0;
uint16_t potUltimo     = 0;       // valore usato per l'ultima luminosita' (isteresi)
uint16_t potRif        = 0;       // valore al momento del comando web
bool     potComanda    = true;
uint32_t potT          = 0;

// Rete
bool     serverAvviato = false;
bool     portaleAttivo = false;
bool     otaInCorso    = false;

bool     daRidisegnare = true;
uint32_t ultimoShow    = 0;

// ------------------------------------------------------------------------
// Pulsanti con antirimbalzo su millis()
// ------------------------------------------------------------------------
struct Pulsante {
  uint8_t  pin;
  bool     premuto;        // stato stabile
  bool     lettura;        // ultima lettura grezza
  uint32_t tCambio;        // istante dell'ultimo cambio grezzo
  uint32_t tPressione;     // istante della pressione stabile
  uint32_t tRipeti;        // ultima ripetizione
  bool     lungoFatto;     // azione lunga gia' eseguita
};
Pulsante pMODO = { PIN_MODO, false, false, 0, 0, 0, false };
Pulsante pSU   = { PIN_SU,   false, false, 0, 0, 0, false };
Pulsante pGIU  = { PIN_GIU,  false, false, 0, 0, 0, false };

// Aggiorna lo stato del pulsante: restituisce +1 su pressione, -1 su rilascio, 0 altrimenti
int8_t aggiornaPulsante(Pulsante& p, uint32_t ora) {
  bool l = (digitalRead(p.pin) == LOW);
  if (l != p.lettura) { p.lettura = l; p.tCambio = ora; }
  if ((ora - p.tCambio) >= ANTIRIMBALZO_MS && l != p.premuto) {
    p.premuto = l;
    if (l) { p.tPressione = ora; p.tRipeti = ora; p.lungoFatto = false; return 1; }
    return -1;
  }
  return 0;
}

// ------------------------------------------------------------------------
// Configurazione (LittleFS)
// ------------------------------------------------------------------------
void configDefault() {
  cfg.magic       = CONFIG_MAGIC;
  cfg.versione    = CONFIG_VERSIONE;
  cfg.ordineRgb   = 0;
  cfg.coloreRiemp = CR_BIANCO_RID;
  cfg.riservato   = 0;
  cfg.numLed      = LED_DEFAULT;
  cfg.velRiemp    = VEL_RIEMP_DEFAULT;
  cfg.limiteMa    = LIMITE_MA_MAX;
}

// Riporta ogni valore nei limiti ammessi (anche dopo lettura da file)
void configLimiti() {
  if (cfg.numLed < 1) cfg.numLed = 1;
  if (cfg.numLed > LED_MAX) cfg.numLed = LED_MAX;
  if (cfg.velRiemp < VEL_RIEMP_MIN) cfg.velRiemp = VEL_RIEMP_MIN;
  if (cfg.velRiemp > VEL_RIEMP_MAX) cfg.velRiemp = VEL_RIEMP_MAX;
  if (cfg.limiteMa < LIMITE_MA_MIN) cfg.limiteMa = LIMITE_MA_MIN;
  if (cfg.limiteMa > LIMITE_MA_MAX) cfg.limiteMa = LIMITE_MA_MAX;   // mai oltre 1,8 A
  if (cfg.ordineRgb > 1) cfg.ordineRgb = 0;
  if (cfg.coloreRiemp >= CR_NUM) cfg.coloreRiemp = CR_BIANCO_RID;
}

void caricaConfig() {
  configDefault();
  if (!LittleFS.exists(FILE_CONFIG)) { Serial.println(F("Config: nessun file, valori di default")); return; }
  File f = LittleFS.open(FILE_CONFIG, "r");
  if (!f) return;
  Config letta;
  size_t n = f.read(reinterpret_cast<uint8_t*>(&letta), sizeof(letta));
  f.close();
  if (n == sizeof(letta) && letta.magic == CONFIG_MAGIC && letta.versione == CONFIG_VERSIONE) {
    cfg = letta;
    Serial.println(F("Config: caricata da LittleFS"));
  } else {
    Serial.println(F("Config: file non valido, valori di default"));
  }
  configLimiti();
}

bool salvaConfig() {
  configLimiti();
  File f = LittleFS.open(FILE_CONFIG, "w");
  if (!f) { Serial.println(F("Config: errore apertura in scrittura")); return false; }
  size_t n = f.write(reinterpret_cast<const uint8_t*>(&cfg), sizeof(cfg));
  f.close();
  bool ok = (n == sizeof(cfg));
  Serial.println(ok ? F("Config: salvata") : F("Config: errore di scrittura"));
  if (ok) { lampeggioAttivo = true; lampeggioInizio = millis(); daRidisegnare = true; }
  return ok;
}

// ------------------------------------------------------------------------
// Logica delle modalita'
// ------------------------------------------------------------------------
void riavviaRiempimento() {
  riempPos = 0;
  riempPausa = false;
  riempT = millis();
  daRidisegnare = true;
}

void impostaModo(uint8_t m) {
  if (m >= M_NUM) return;
  modo = static_cast<Modo>(m);
  if (modo == M_RIEMPIMENTO) riavviaRiempimento();
  daRidisegnare = true;
  Serial.printf("Modo: %s\n", NOMI_MODO[modo]);
}

void impostaNumLed(int32_t n) {
  if (n < 1) n = 1;
  if (n > LED_MAX) n = LED_MAX;
  cfg.numLed = static_cast<uint16_t>(n);
  if (ledSingolo >= cfg.numLed) ledSingolo = cfg.numLed - 1;
  if (riempPos > cfg.numLed) riempPos = cfg.numLed;
  daRidisegnare = true;
}

// Sposta il LED singolo con giro all'inizio/fine
void spostaLedSingolo(int8_t d) {
  int32_t i = static_cast<int32_t>(ledSingolo) + d;
  if (i < 0) i = cfg.numLed - 1;
  if (i >= cfg.numLed) i = 0;
  ledSingolo = static_cast<uint16_t>(i);
  daRidisegnare = true;
}

void impostaLedSingolo(int32_t idx) {   // idx 0-based
  if (idx < 0) idx = 0;
  if (idx >= cfg.numLed) idx = cfg.numLed - 1;
  ledSingolo = static_cast<uint16_t>(idx);
  daRidisegnare = true;
}

void impostaLuminosita(int32_t p) {
  if (p < 0) p = 0;
  if (p > 100) p = 100;
  if (lumRichiesta != p) { lumRichiesta = static_cast<uint8_t>(p); daRidisegnare = true; }
}

// Colore di base (a piena scala, prima di luminosita' e limite)
RgbColor coloreRiempimento() {
  switch (cfg.coloreRiemp) {
    case CR_ROSSO:  return RgbColor(255, 0, 0);
    case CR_VERDE:  return RgbColor(0, 255, 0);
    case CR_BLU:    return RgbColor(0, 0, 255);
    case CR_BIANCO: return RgbColor(255, 255, 255);
    default:        return RgbColor(128, 128, 128);   // bianco ridotto (~30 mA/LED)
  }
}

RgbColor coloreBase() {
  switch (modo) {
    case M_ROSSO:       return RgbColor(255, 0, 0);
    case M_VERDE:       return RgbColor(0, 255, 0);
    case M_BLU:         return RgbColor(0, 0, 255);
    case M_BIANCO:      return RgbColor(255, 255, 255);
    case M_SINGOLO:     return RgbColor(255, 255, 255);
    case M_RIEMPIMENTO: return coloreRiempimento();
    default:            return RgbColor(0, 0, 0);
  }
}

// Numero di LED da considerare per il limite di corrente.
// Nel riempimento si usa il caso peggiore (N accesi) cosi' la luminosita'
// resta costante mentre la striscia si riempie.
uint16_t ledAccesiPerLimite() {
  switch (modo) {
    case M_SINGOLO: return 1;
    case M_SPENTO:  return 0;
    default:        return cfg.numLed;
  }
}

// Scala un canale col livello 0-255
static inline uint8_t scala(uint8_t c, uint8_t liv) {
  return static_cast<uint8_t>((static_cast<uint16_t>(c) * liv + 127) / 255);
}

// Calcola il livello effettivo applicando luminosita' richiesta e limite di corrente
void calcolaLivello() {
  RgbColor c = coloreBase();
  uint32_t canaliLed = static_cast<uint32_t>(c.R) + c.G + c.B;      // somma canali di un LED
  uint32_t sommaCanali = canaliLed * ledAccesiPerLimite();          // a piena scala
  uint8_t livRich = static_cast<uint8_t>((static_cast<uint16_t>(lumRichiesta) * 255 + 50) / 100);
  uint8_t liv = livRich;
  ridotta = false;
  if (sommaCanali > 0) {
    // corrente(liv) = sommaCanali * liv/255 * MA_PER_CANALE/255  <= limite
    uint32_t livMax = (static_cast<uint32_t>(cfg.limiteMa) * 255UL * 255UL) / (sommaCanali * MA_PER_CANALE);
    if (livMax < liv) { liv = static_cast<uint8_t>(livMax); ridotta = true; }
    // stima della corrente sul fotogramma reale (canali gia' scalati)
    uint32_t canaliScalati = static_cast<uint32_t>(scala(c.R, liv)) + scala(c.G, liv) + scala(c.B, liv);
    correnteMa = static_cast<uint16_t>((canaliScalati * ledAccesiPerLimite() * MA_PER_CANALE) / 255);
  } else {
    correnteMa = 0;
  }
  lumEffLivello = liv;
}

// Scrive un pixel tenendo conto dell'ordine colori (GRB/RGB)
void scriviPixel(uint16_t i, uint8_t r, uint8_t g, uint8_t b) {
  if (cfg.ordineRgb) striscia.SetPixelColor(i, RgbColor(g, r, b));   // scambio R/G per strisce RGB
  else               striscia.SetPixelColor(i, RgbColor(r, g, b));
}

// Prepara e invia il fotogramma
void disegna() {
  calcolaLivello();
  RgbColor c = coloreBase();
  uint8_t r = scala(c.R, lumEffLivello), g = scala(c.G, lumEffLivello), b = scala(c.B, lumEffLivello);

  striscia.ClearTo(RgbColor(0, 0, 0));   // i LED oltre N restano spenti
  switch (modo) {
    case M_ROSSO: case M_VERDE: case M_BLU: case M_BIANCO:
      for (uint16_t i = 0; i < cfg.numLed; i++) scriviPixel(i, r, g, b);
      break;
    case M_SINGOLO:
      scriviPixel(ledSingolo, r, g, b);
      break;
    case M_RIEMPIMENTO:
      for (uint16_t i = 0; i < riempPos && i < cfg.numLed; i++) scriviPixel(i, r, g, b);
      break;
    default:
      break;
  }

  // Lampeggio verde del primo LED dopo il salvataggio (3 lampi, non bloccante)
  if (lampeggioAttivo) {
    uint32_t t = millis() - lampeggioInizio;
    if (t >= LAMPEGGIO_MS) {
      lampeggioAttivo = false;
    } else {
      bool acceso = ((t / 100) % 2) == 0;
      scriviPixel(0, 0, acceso ? 64 : 0, 0);   // verde moderato: ~5 mA
    }
  }

  striscia.Show();
  ultimoShow = millis();
  daRidisegnare = false;
}

// ------------------------------------------------------------------------
// Riempimento non bloccante
// ------------------------------------------------------------------------
void gestisciRiempimento(uint32_t ora) {
  if (modo != M_RIEMPIMENTO) return;
  if (riempPausa) {
    if (ora - riempT >= PAUSA_RIEMP_MS) riavviaRiempimento();
    return;
  }
  if (ora - riempT >= cfg.velRiemp) {
    riempT = ora;
    if (riempPos < cfg.numLed) {
      riempPos++;
      daRidisegnare = true;
    }
    if (riempPos >= cfg.numLed) { riempPausa = true; riempT = ora; }
  }
}

// ------------------------------------------------------------------------
// Pulsanti
// ------------------------------------------------------------------------
// Azione di SU (d=+1) o GIU' (d=-1). lungo = ripetizione da pressione lunga
void azioneSuGiu(int8_t d, bool lungo) {
  if (modo == M_SINGOLO) {
    spostaLedSingolo(d);
  } else {
    impostaNumLed(static_cast<int32_t>(cfg.numLed) + (lungo ? 10 * d : d));
    if (modo == M_RIEMPIMENTO) riavviaRiempimento();
  }
}

void gestisciSuGiu(Pulsante& p, int8_t d, uint32_t ora) {
  int8_t ev = aggiornaPulsante(p, ora);
  if (ev == 1) { azioneSuGiu(d, false); return; }       // pressione: passo singolo
  if (p.premuto && (ora - p.tPressione) >= LUNGO_MS) {
    uint16_t periodo = (modo == M_SINGOLO) ? RIPETI_LED_MS : RIPETI_N_MS;
    if (!p.lungoFatto || (ora - p.tRipeti) >= periodo) {
      p.lungoFatto = true;
      p.tRipeti = ora;
      azioneSuGiu(d, true);
    }
  }
}

void gestisciPulsanti(uint32_t ora) {
  // MODO: breve (al rilascio) = modalita' successiva; tenuto 3 s = salva
  int8_t ev = aggiornaPulsante(pMODO, ora);
  if (pMODO.premuto && !pMODO.lungoFatto && (ora - pMODO.tPressione) >= MODO_SALVA_MS) {
    pMODO.lungoFatto = true;
    salvaConfig();
  }
  if (ev == -1 && !pMODO.lungoFatto) impostaModo((modo + 1) % M_NUM);

  gestisciSuGiu(pSU, +1, ora);
  gestisciSuGiu(pGIU, -1, ora);
}

// ------------------------------------------------------------------------
// Potenziometro: media mobile + isteresi; ripresa del comando dopo il web
// ------------------------------------------------------------------------
void initPot() {
  uint16_t v = analogRead(PIN_POT);
  for (uint8_t i = 0; i < POT_CAMPIONI; i++) potBuf[i] = v;
  potSomma = static_cast<uint32_t>(v) * POT_CAMPIONI;
  potMedia = v;
  potUltimo = v;
  lumRichiesta = static_cast<uint8_t>(min<uint32_t>(100, (static_cast<uint32_t>(v) * 100 + 511) / 1023));
}

void gestisciPot(uint32_t ora) {
  if (ora - potT < POT_PERIODO_MS) return;
  potT = ora;
  uint16_t v = analogRead(PIN_POT);
  if (v > 1023) v = 1023;
  potSomma = potSomma - potBuf[potIdx] + v;
  potBuf[potIdx] = v;
  potIdx = (potIdx + 1) % POT_CAMPIONI;
  potMedia = static_cast<uint16_t>(potSomma / POT_CAMPIONI);

  if (!potComanda) {
    // dopo un comando web il pot riprende solo se girato oltre la soglia
    if (abs(static_cast<int>(potMedia) - static_cast<int>(potRif)) < POT_RIPRESA) return;
    potComanda = true;
    potUltimo = potMedia + POT_ISTERESI + 1;   // forza l'aggiornamento qui sotto
  }
  if (abs(static_cast<int>(potMedia) - static_cast<int>(potUltimo)) > POT_ISTERESI) {
    potUltimo = potMedia;
    // piccola zona morta agli estremi per arrivare davvero a 0% e 100%
    int32_t p;
    if (potMedia <= 10) p = 0;
    else if (potMedia >= 1013) p = 100;
    else p = (static_cast<int32_t>(potMedia - 10) * 100 + 501) / 1003;
    impostaLuminosita(p);
  }
}

// ------------------------------------------------------------------------
// Pagina web (PROGMEM)
// ------------------------------------------------------------------------
static const char PAGINA[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="it"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Tester WS2812B</title>
<style>
body{font-family:system-ui,Arial,sans-serif;margin:0;background:#15181d;color:#e8e8e8}
main{max-width:520px;margin:auto;padding:12px}
h1{font-size:1.3em;margin:6px 0 10px}
section{background:#20252c;border-radius:10px;padding:10px 12px;margin-bottom:10px}
h2{font-size:1em;margin:0 0 8px;color:#9fb3c8}
.g{display:grid;grid-template-columns:repeat(4,1fr);gap:6px}
button{font-size:1em;padding:10px 4px;border:0;border-radius:8px;background:#36404c;color:#fff}
button.on{outline:3px solid #ffd24a}
.r{background:#b3261e}.v{background:#1f8a3b}.b{background:#1f4fb3}.w{background:#d9d9d9;color:#000}
.row{display:flex;gap:6px;align-items:center;margin:6px 0}
.row input[type=number]{width:80px;font-size:1em;padding:8px;border-radius:6px;border:0}
.row select{font-size:1em;padding:8px;border-radius:6px}
input[type=range]{width:100%}
.st{display:grid;grid-template-columns:1fr 1fr;gap:4px 10px;font-size:.95em}
.st b{color:#fff}.warn{color:#ffb74a}
.big{flex:1}
small{color:#8a96a3}
</style></head><body><main>
<h1>Tester WS2812B</h1>
<section><h2>Modalit&agrave;</h2>
<div class="g">
<button id="m0" class="r" onclick="cmd('mode=0')">Rosso</button>
<button id="m1" class="v" onclick="cmd('mode=1')">Verde</button>
<button id="m2" class="b" onclick="cmd('mode=2')">Blu</button>
<button id="m3" class="w" onclick="cmd('mode=3')">Bianco</button>
<button id="m4" onclick="cmd('mode=4')">LED singolo</button>
<button id="m5" onclick="cmd('mode=5')">Riempim.</button>
<button id="m6" onclick="cmd('mode=6')">Spento</button>
</div></section>
<section><h2>Numero LED (1-300)</h2>
<div class="row"><button onclick="cmd('dn=-10')">-10</button><button onclick="cmd('dn=-1')">-1</button>
<input id="n" type="number" min="1" max="300"><button onclick="cmd('n='+v('n'))">Imposta</button>
<button onclick="cmd('dn=1')">+1</button><button onclick="cmd('dn=10')">+10</button></div></section>
<section><h2>LED singolo</h2>
<div class="row"><button class="big" onclick="cmd('mode=4&dl=-1')">&#9664; Indietro</button>
<input id="l" type="number" min="1" max="300"><button onclick="cmd('mode=4&led='+v('l'))">Vai</button>
<button class="big" onclick="cmd('mode=4&dl=1')">Avanti &#9654;</button></div></section>
<section><h2>Luminosit&agrave; <span id="bv"></span></h2>
<input id="br" type="range" min="0" max="100" oninput="bv.textContent=this.value+'%'" onchange="cmd('b='+this.value)">
<small id="bs"></small></section>
<section><h2>Riempimento</h2>
<div class="row">Velocit&agrave; (ms/LED)<input id="sp" type="number" min="10" max="2000"><button onclick="cmd('v='+v('sp'))">Imposta</button></div>
<div class="row">Colore <select id="cr" onchange="cmd('col='+this.value)">
<option value="0">Bianco ridotto</option><option value="1">Rosso</option><option value="2">Verde</option>
<option value="3">Blu</option><option value="4">Bianco pieno</option></select></div></section>
<section><h2>Impostazioni</h2>
<div class="row">Limite corrente (mA)<input id="li" type="number" min="500" max="1800" step="50"><button onclick="cmd('lim='+v('li'))">Imposta</button></div>
<div class="row">Ordine colori <select id="or" onchange="cmd('ord='+this.value)"><option value="0">GRB (WS2812B)</option><option value="1">RGB</option></select></div>
<div class="row"><button class="big" onclick="cmd('save=1')">Salva in memoria</button></div>
<small id="msg"></small></section>
<section><h2>Stato</h2><div class="st" id="st"></div></section>
</main><script>
var bv=document.getElementById('bv');
function v(id){return document.getElementById(id).value}
function set(id,val){var e=document.getElementById(id);if(document.activeElement!==e)e.value=val}
function cmd(q){fetch('/set?'+q).then(r=>r.json()).then(agg).catch(()=>{})}
function agg(s){
 for(var i=0;i<7;i++)document.getElementById('m'+i).classList.toggle('on',s.modo==i);
 set('n',s.n);set('l',s.led);set('sp',s.vel);set('li',s.lim);set('cr',s.col);set('or',s.ord);
 var br=document.getElementById('br');if(document.activeElement!==br){br.value=s.lum;bv.textContent=s.lum+'%'}
 document.getElementById('bs').textContent='Comanda: '+(s.pot?'potenziometro':'web (gira il pot per riprendere)');
 if(s.salvato)document.getElementById('msg').textContent='Salvato.';
 document.getElementById('st').innerHTML=
 'Modalit&agrave;<b>'+s.nome+'</b>Numero LED<b>'+s.n+'</b>LED singolo<b>'+s.led+'</b>'+
 'Luminosit&agrave; richiesta<b>'+s.lum+'%</b>Luminosit&agrave; effettiva<b class="'+(s.rid?'warn':'')+'">'+s.eff+'%'+(s.rid?' (limitata)':'')+'</b>'+
 'Corrente stimata<b>'+s.ma+' mA</b>Limite<b>'+s.lim+' mA</b>IP<b>'+s.ip+'</b>RSSI<b>'+s.rssi+' dBm</b>';
}
function stato(){fetch('/stato').then(r=>r.json()).then(agg).catch(()=>{})}
stato();setInterval(stato,1000);
</script></body></html>)rawliteral";

// Stato in JSON
void inviaStato(bool salvato = false) {
  calcolaLivello();
  char buf[420];
  uint16_t effX10 = static_cast<uint16_t>((static_cast<uint32_t>(lumEffLivello) * 1000UL + 127) / 255);
  snprintf_P(buf, sizeof(buf),
    PSTR("{\"modo\":%u,\"nome\":\"%s\",\"n\":%u,\"led\":%u,\"lum\":%u,\"eff\":%u.%u,\"rid\":%s,"
         "\"ma\":%u,\"lim\":%u,\"vel\":%u,\"col\":%u,\"ord\":%u,\"pot\":%s,\"ip\":\"%s\",\"rssi\":%d,\"salvato\":%s}"),
    static_cast<unsigned>(modo), NOMI_MODO[modo], cfg.numLed, ledSingolo + 1, lumRichiesta,
    effX10 / 10, effX10 % 10, ridotta ? "true" : "false",
    correnteMa, cfg.limiteMa, cfg.velRiemp, cfg.coloreRiemp, cfg.ordineRgb,
    potComanda ? "true" : "false", WiFi.localIP().toString().c_str(),
    static_cast<int>(WiFi.RSSI()), salvato ? "true" : "false");
  server.sendHeader(F("Cache-Control"), F("no-store"));
  server.send(200, F("application/json"), buf);
}

void paginaPrincipale() {
  server.send_P(200, PSTR("text/html; charset=utf-8"), PAGINA);
}

// /set?mode=&n=&dn=&led=&dl=&b=&v=&col=&lim=&ord=&save=
void comandoSet() {
  bool salvato = false;
  if (server.hasArg("mode")) impostaModo(static_cast<uint8_t>(server.arg("mode").toInt()));
  if (server.hasArg("n"))    { impostaNumLed(server.arg("n").toInt());  if (modo == M_RIEMPIMENTO) riavviaRiempimento(); }
  if (server.hasArg("dn"))   { impostaNumLed(static_cast<int32_t>(cfg.numLed) + server.arg("dn").toInt()); if (modo == M_RIEMPIMENTO) riavviaRiempimento(); }
  if (server.hasArg("led"))  impostaLedSingolo(server.arg("led").toInt() - 1);   // 1-based dal web
  if (server.hasArg("dl"))   spostaLedSingolo(server.arg("dl").toInt() < 0 ? -1 : 1);
  if (server.hasArg("b")) {
    impostaLuminosita(server.arg("b").toInt());
    potComanda = false;          // vince l'ultimo comando: ora comanda il web
    potRif = potMedia;
  }
  if (server.hasArg("v")) {
    int32_t x = server.arg("v").toInt();
    cfg.velRiemp = static_cast<uint16_t>(constrain(x, (int32_t)VEL_RIEMP_MIN, (int32_t)VEL_RIEMP_MAX));
  }
  if (server.hasArg("col")) {
    int32_t x = server.arg("col").toInt();
    if (x >= 0 && x < CR_NUM) { cfg.coloreRiemp = static_cast<uint8_t>(x); daRidisegnare = true; }
  }
  if (server.hasArg("lim")) {
    int32_t x = server.arg("lim").toInt();
    cfg.limiteMa = static_cast<uint16_t>(constrain(x, (int32_t)LIMITE_MA_MIN, (int32_t)LIMITE_MA_MAX));
    daRidisegnare = true;
  }
  if (server.hasArg("ord")) { cfg.ordineRgb = server.arg("ord").toInt() ? 1 : 0; daRidisegnare = true; }
  if (server.hasArg("save")) salvato = salvaConfig();
  inviaStato(salvato);
}

// ------------------------------------------------------------------------
// Rete: WiFiManager non bloccante, poi web server, mDNS e OTA
// ------------------------------------------------------------------------
void avviaServizi() {
  server.on("/", HTTP_GET, paginaPrincipale);
  server.on("/stato", HTTP_GET, []() { inviaStato(false); });
  server.on("/set", HTTP_GET, comandoSet);
  server.onNotFound([]() { server.send(404, F("text/plain"), F("Non trovato")); });
  server.begin();

  // OTA (avvia anche mDNS con il nome host) - nessuna password nel codice
  ArduinoOTA.setHostname(NOME_HOST);
  ArduinoOTA.onStart([]() {
    otaInCorso = true;
    striscia.ClearTo(RgbColor(0, 0, 0));
    striscia.Show();
    Serial.println(F("OTA: inizio"));
  });
  ArduinoOTA.onEnd([]() { Serial.println(F("OTA: fine")); });
  ArduinoOTA.onError([](ota_error_t e) { otaInCorso = false; Serial.printf("OTA: errore %u\n", e); });
  ArduinoOTA.begin();
  MDNS.addService("http", "tcp", 80);

  serverAvviato = true;
  Serial.print(F("Web: http://"));
  Serial.print(WiFi.localIP());
  Serial.printf("  oppure http://%s.local\n", NOME_HOST);
}

void avviaWiFi() {
  WiFi.mode(WIFI_STA);
  wm.setConfigPortalBlocking(false);            // il loop continua: pulsanti e LED sempre attivi
  wm.setConfigPortalTimeout(PORTALE_TIMEOUT_S);
  wm.setConnectTimeout(CONNESSIONE_TIMEOUT_S);
  wm.setHostname(NOME_HOST);
  if (wm.autoConnect(NOME_AP)) {
    Serial.println(F("WiFi: connesso"));
  } else {
    portaleAttivo = true;
    Serial.printf("WiFi: portale di configurazione \"%s\" attivo per %lu s\n", NOME_AP, (unsigned long)PORTALE_TIMEOUT_S);
  }
}

void gestisciRete() {
  if (portaleAttivo) {
    wm.process();
    if (!wm.getConfigPortalActive()) {
      portaleAttivo = false;
      Serial.println(F("WiFi: portale chiuso"));
      if (WiFi.status() != WL_CONNECTED) WiFi.mode(WIFI_STA);   // spegne l'AP, riprova la rete salvata
    }
    return;   // durante il portale la porta 80 e' di WiFiManager
  }
  if (!serverAvviato) {
    if (WiFi.status() == WL_CONNECTED) avviaServizi();
    return;
  }
  server.handleClient();
  ArduinoOTA.handle();   // chiama anche MDNS.update()
}

// ------------------------------------------------------------------------
// setup / loop
// ------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  Serial.println();
  Serial.println(F("Tester WS2812B - avvio"));

  pinMode(PIN_MODO, INPUT_PULLUP);
  pinMode(PIN_SU, INPUT_PULLUP);
  pinMode(PIN_GIU, INPUT_PULLUP);

  striscia.Begin();
  striscia.ClearTo(RgbColor(0, 0, 0));
  striscia.Show();

  if (!LittleFS.begin()) {
    Serial.println(F("LittleFS: formattazione..."));
    LittleFS.format();
    LittleFS.begin();
  }
  caricaConfig();
  initPot();
  disegna();   // i LED funzionano subito, anche prima del WiFi

  avviaWiFi();
}

void loop() {
  uint32_t ora = millis();

  gestisciRete();
  if (otaInCorso) { yield(); return; }   // durante l'OTA i LED restano spenti

  gestisciPulsanti(ora);
  gestisciPot(ora);
  gestisciRiempimento(ora);

  // ridisegna se serve, durante il lampeggio, oppure ogni 500 ms per sicurezza
  if (daRidisegnare || lampeggioAttivo || (millis() - ultimoShow) >= 500) {
    if (striscia.CanShow()) disegna();
  }
  yield();
}
