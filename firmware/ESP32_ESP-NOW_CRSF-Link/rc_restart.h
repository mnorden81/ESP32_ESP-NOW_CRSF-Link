// rc_restart.h - Kopie aus RC_Common 1.15.0 (unveraendert bis auf diese Zeile): einheitlicher Neustart
//
// Jeder gewollte Neustart (Web-Taste, Lua "Neustart", Firmware-Update,
// Werkseinstellung) laeuft gleich ab:
//   1. offene Einstellungen speichern (save-Haken des Projekts)
//   2. leise machen (quiet-Haken, z. B. Sounds weich ausblenden)
//   3. merken, ob der WLAN-AP gerade an war (RTC-Speicher, uebersteht den
//      Software-Neustart, nicht aber Strom aus)
//   4. ESP.restart()
// War der AP an, schaltet ihn das Modul nach dem Neustart sofort wieder ein
// (rcRestartKeepAp()), auch wenn er nur per BOOT-Taste, Lua oder Auto-WLAN
// an war. Sonst verlor die Weboberflaeche nach "Jetzt neu starten" oder
// einem Update die Verbindung, solange ein RC-Signal anlag.
//
// Web und Lua rufen rcRestartRequest(): die Antwort geht noch hinaus, der
// Neustart folgt 500 ms spaeter aus rcRestartLoop() (in loop() aufrufen).
// JavaScript rcRestart(msgEl) in /rc_common.js: POST /api/restart, dann
// warten, bis das Modul wieder antwortet, und Seite neu laden.
//
// RcRestartTimer ist reine Logik (Host-Tests), der Rest nur ESP32.
#ifndef RC_RESTART_H
#define RC_RESTART_H

#include <stdint.h>

static constexpr uint32_t RC_RESTART_DELAY_MS = 500;   // Web/Lua: Zeit fuer die Antwort
static constexpr uint32_t RC_RESTART_AP_MARK  = 0x52434150UL;   // "RCAP"

// Lua-Auswahl (wie CRSF-Router seit v0.3): 1 = jetzt neu starten
#define RC_RESTART_LUA_OPTIONS "Nein;Jetzt"

class RcRestartTimer {
public:
    // Neustart in delayMs anfordern. Eine laufende Anforderung bleibt.
    void request(uint32_t nowMs, uint32_t delayMs = RC_RESTART_DELAY_MS) {
        if (pending_) return;
        pending_ = true; atMs_ = nowMs + delayMs;
    }
    bool pending() const { return pending_; }
    // true = jetzt neu starten
    bool due(uint32_t nowMs) const { return pending_ && (int32_t)(nowMs - atMs_) >= 0; }
private:
    bool     pending_ = false;
    uint32_t atMs_    = 0;
};

// Merker beim Booten auswerten: AP wieder an, wenn der letzte Neustart ein
// gewollter Software-Neustart mit eingeschaltetem AP war.
inline bool rcRestartKeepApFrom(bool softwareReset, uint32_t mark) {
    return softwareReset && mark == RC_RESTART_AP_MARK;
}

#if defined(ESP32) && !defined(RC_COMMON_HOST_TEST)
struct RcRestartConfig {
    void (*save)();       // offene Einstellungen speichern (optional)
    void (*quiet)();      // leise machen, z. B. Sounds ausblenden (optional)
    bool (*apActive)();   // WLAN-AP gerade an? (optional)
};

// Haken setzen, frueh in setup()
void rcRestartBegin(const RcRestartConfig& cfg);
// Web/Lua: Neustart in 500 ms (Antwort geht vorher hinaus)
void rcRestartRequest();
bool rcRestartPending();
// in loop() aufrufen
void rcRestartLoop();
// Sofort neu starten. save = false bei Werkseinstellung (sonst schriebe der
// Haken die alten Werte aus dem RAM zurueck).
[[noreturn]] void rcRestartNow(bool save = true);
// Beim Booten: true = AP sofort wieder einschalten (gewollter Neustart mit
// AP an). Liest und loescht den Merker beim ersten Aufruf.
bool rcRestartKeepAp();
#endif

#endif
