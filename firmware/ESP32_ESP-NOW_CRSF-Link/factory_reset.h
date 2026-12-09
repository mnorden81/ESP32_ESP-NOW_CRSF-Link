// factory_reset.h - RC_Common: Werkseinstellung fuer alle Module (seit 1.7.0)
//
// Ein Reset loescht die Einstellungen des Moduls komplett (NVS-Namensraeume
// des Projekts) und startet neu. Vorher legt das Modul eine Rueckhol-Kopie
// an (je Namensraum "rb_<name>"), die "Reset rueckgaengig" zurueckspielt.
// Erhalten bleiben die Hardware-Schluessel des Projekts (Platine, LED-Pin,
// Hardware-Variante), die Flash-Backups und die Sound-Dateien. Die Sounds
// loescht der Reset nur auf ausdruecklichen Wunsch (Haken bzw. Lua-Feld),
// die Rueckhol-Kopie holt sie nicht zurueck.
//
// Ausloesen:
//   Weboberflaeche  /api/factory (GET Zustand), /api/factory/reset
//                   (POST, ?sounds=1), /api/factory/undo (POST);
//                   JavaScript rcFactoryCard() in /rc_common.js
//   Lua             Auswahl FACTORY_LUA_OPTIONS mit zwei Stufen
//                   (FactoryLuaConfirm): erst "Sicher?", dann innerhalb
//                   von 10 s "JA, jetzt"
//   BOOT-Taste      im Betrieb (FactoryButton): Loslassen nach 2-5 s =
//                   WLAN an/aus, nach 10-15 s = Reset, ueber 15 s = Abbruch
//
// FactoryButton und FactoryLuaConfirm sind reine Logik (Host-Tests, auch
// RP2350), der Rest nur ESP32.
#ifndef RC_FACTORY_RESET_H
#define RC_FACTORY_RESET_H

#include <stdint.h>

// ── BOOT-Taste ─────────────────────────────────────────────────────────
static constexpr unsigned long FBTN_WIFI_MS    = 2000;    // ab hier: WLAN
static constexpr unsigned long FBTN_WIFI_END   = 5000;    // bis hier: WLAN
static constexpr unsigned long FBTN_RESET_MS   = 10000;   // ab hier: Reset
static constexpr unsigned long FBTN_RESET_END  = 15000;   // ab hier: Abbruch

// Phasen waehrend die Taste gedrueckt ist
static constexpr uint8_t FBTN_IDLE     = 0;   // nicht gedrueckt
static constexpr uint8_t FBTN_SHORT    = 1;   // unter 2 s
static constexpr uint8_t FBTN_WIFI     = 2;   // 2-5 s: Loslassen = WLAN
static constexpr uint8_t FBTN_WAIT     = 3;   // 5-10 s: weiter halten
static constexpr uint8_t FBTN_ARMED    = 4;   // 10-15 s: Loslassen = Reset
static constexpr uint8_t FBTN_TOO_LONG = 5;   // ueber 15 s: Abbruch

// Ereignisse beim Loslassen
static constexpr uint8_t FBTN_EV_NONE  = 0;
static constexpr uint8_t FBTN_EV_WIFI  = 1;
static constexpr uint8_t FBTN_EV_RESET = 2;

class FactoryButton {
public:
    // down = Taste gedrueckt. Gibt beim Loslassen das Ereignis zurueck.
    // Erst wenn die Taste einmal losgelassen gesehen wurde, zaehlt sie
    // (eine beim Start gehaltene Taste gehoert zum BOOT-Fenster).
    uint8_t update(bool down, unsigned long nowMs);
    uint8_t phase(unsigned long nowMs) const;
    bool    pressed() const { return down_; }
private:
    bool          armed_ = false;
    bool          down_  = false;
    unsigned long since_ = 0;
};

// Farbe der Status-LED waehrend die Taste gehalten wird. false = keine
// Vorgabe (normale Anzeige). wifi = Modul hat WLAN (sonst keine blaue Phase).
// Werte fuer Helligkeit 40 wie StatusLed::writeRgb().
bool factoryButtonLook(uint8_t phase, unsigned long nowMs, bool wifi,
                       uint8_t& r, uint8_t& g, uint8_t& b);

// ── Lua ────────────────────────────────────────────────────────────────
// ELRS-Lua kennt keine Befehlsknoepfe, deshalb eine Auswahl mit zwei Stufen.
#define FACTORY_LUA_OPTIONS "Nein;Sicher?;JA, jetzt"
#define FACTORY_LUA_NOYES   "Nein;Ja"
static constexpr unsigned long FACTORY_LUA_CONFIRM_MS = 10000;

class FactoryLuaConfirm {
public:
    // Anzeigewert: 1 solange "Sicher?" juenger als 10 s ist, 2 nach dem
    // Ausloesen, sonst 0.
    uint8_t value(unsigned long nowMs) const;
    // Neuer Wert vom Sender. true = Reset jetzt ausloesen.
    bool    set(uint8_t v, unsigned long nowMs);
private:
    unsigned long armedAt_ = 0;
    bool          armed_   = false;
    bool          fired_   = false;
};

// Lua-Ordner "Werkseinstellung" mit 4 Feld-IDs (id .. id+3), Eltern 0:
//   id   Ordner "Werkseinstellung"
//   id+1 "Sounds mitloeschen" Nein/Ja (nur mit Sounds sichtbar)
//   id+2 "Zuruecksetzen" Nein/Sicher?/JA, jetzt
//   id+3 "Reset rueckgaengig" Nein/Ja (nur mit Rueckhol-Kopie sichtbar)
// Die Hooks setzt rcFactoryBegin() (ESP32) bzw. das Projekt (RP2350).
struct FactoryLuaHooks {
    void (*reset)(bool sounds);
    void (*undo)();
    bool (*hasUndo)();
    bool sounds;
};
class LuaMenu;
void factoryLuaHooks(const FactoryLuaHooks* hooks);
void factoryLuaAdd(LuaMenu& m, uint8_t id);

// ── Ausfuehren (ESP32) ─────────────────────────────────────────────────
static constexpr uint8_t RC_FACTORY_RESET = 1;
static constexpr uint8_t RC_FACTORY_UNDO  = 2;

struct RcFactoryConfig {
    const char* const* ns;         // NVS-Namensraeume des Projekts (max. 12 Zeichen)
    uint8_t            nsCount;
    const char* const* keep;       // Schluessel, die der Reset stehen laesst
    uint8_t            keepCount;
    const char*        apName;     // WLAN-Name nach dem Reset (Anzeige), nullptr = kein WLAN
    bool               hasSounds;  // Haken "Auch alle Sound-Dateien loeschen"
    void (*wipeSounds)();          // loescht die Sound-Dateien (nur bei hasSounds)
};

#if defined(ARDUINO) && defined(ESP32)
#include <WebServer.h>
// Einmal in setup() nach dem Laden der Einstellungen. cfg muss bleiben.
void rcFactoryBegin(const RcFactoryConfig& cfg);
// Registriert /api/factory, /api/factory/reset, /api/factory/undo
void rcFactoryRegister(WebServer& server);
bool rcFactoryHasUndo();
// Merkt den Auftrag vor; rcFactoryLoop() fuehrt ihn kurz danach aus
// (die Web-Antwort bzw. Lua-Antwort geht vorher noch hinaus) und startet neu.
void rcFactoryRequest(uint8_t what, bool sounds = false);
bool rcFactoryPending();
void rcFactoryLoop();
#endif

#endif
