// factory_reset.cpp - RC_Common, siehe factory_reset.h
#include "factory_reset.h"
#include "rc_restart.h"

// ── BOOT-Taste ─────────────────────────────────────────────────────────
uint8_t FactoryButton::update(bool down, unsigned long nowMs) {
    if (!armed_) { if (!down) armed_ = true; return FBTN_EV_NONE; }
    if (down) {
        if (!down_) { down_ = true; since_ = nowMs; }
        return FBTN_EV_NONE;
    }
    if (!down_) return FBTN_EV_NONE;
    down_ = false;
    unsigned long t = nowMs - since_;
    if (t >= FBTN_WIFI_MS && t < FBTN_WIFI_END)    return FBTN_EV_WIFI;
    if (t >= FBTN_RESET_MS && t < FBTN_RESET_END)  return FBTN_EV_RESET;
    return FBTN_EV_NONE;
}

uint8_t FactoryButton::phase(unsigned long nowMs) const {
    if (!down_) return FBTN_IDLE;
    unsigned long t = nowMs - since_;
    if (t < FBTN_WIFI_MS)   return FBTN_SHORT;
    if (t < FBTN_WIFI_END)  return FBTN_WIFI;
    if (t < FBTN_RESET_MS)  return FBTN_WAIT;
    if (t < FBTN_RESET_END) return FBTN_ARMED;
    return FBTN_TOO_LONG;
}

bool factoryButtonLook(uint8_t phase, unsigned long nowMs, bool wifi,
                       uint8_t& r, uint8_t& g, uint8_t& b) {
    r = g = b = 0;
    switch (phase) {
        case FBTN_WIFI:     if (!wifi) return false; b = 40; return true;   // blau
        case FBTN_WAIT:     if ((nowMs / 120) % 2 == 0) r = 40; return true; // rot schnell
        case FBTN_ARMED:    r = 40; return true;                             // rot
        case FBTN_TOO_LONG: return true;                                     // aus
        default:            return false;
    }
}

// ── Lua ────────────────────────────────────────────────────────────────
uint8_t FactoryLuaConfirm::value(unsigned long nowMs) const {
    if (fired_) return 2;
    if (armed_ && nowMs - armedAt_ < FACTORY_LUA_CONFIRM_MS) return 1;
    return 0;
}

bool FactoryLuaConfirm::set(uint8_t v, unsigned long nowMs) {
    if (fired_) return false;
    if (v == 1) { armed_ = true; armedAt_ = nowMs; return false; }
    if (v == 2 && armed_ && nowMs - armedAt_ < FACTORY_LUA_CONFIRM_MS) {
        armed_ = false; fired_ = true;
        return true;
    }
    armed_ = false;   // "Nein" oder "JA" ohne vorheriges "Sicher?"
    return false;
}

// Lua-Ordner (Namen beginnen mit "luaFactory", damit der Pruefstand sie findet)
#include "lua_menu.h"
static FactoryLuaConfirm      luaConfirm;
static const FactoryLuaHooks* luaHooks  = nullptr;
static bool                   luaSounds = false;

void factoryLuaHooks(const FactoryLuaHooks* hooks) { luaHooks = hooks; }

static bool luaHasUndo() { return luaHooks && luaHooks->hasUndo && luaHooks->hasUndo(); }
static uint8_t luaFactoryGetSounds(uint8_t)            { return luaSounds ? 1 : 0; }
static void    luaFactorySetSounds(uint8_t, uint8_t v) { luaSounds = v != 0; }
static void    luaFactoryViewSounds(uint8_t, LuaView& v, char*) { if (!luaHooks || !luaHooks->sounds) v.hidden = true; }
static uint8_t luaFactoryGetReset(uint8_t)             { return luaConfirm.value(millis()); }
static void    luaFactorySetReset(uint8_t, uint8_t v) {
    if (luaConfirm.set(v, millis()) && luaHooks && luaHooks->reset)
        luaHooks->reset(luaHooks->sounds && luaSounds);
}
static uint8_t luaFactoryGetUndo(uint8_t)              { return 0; }
static void    luaFactorySetUndo(uint8_t, uint8_t v)   { if (v && luaHasUndo() && luaHooks->undo) luaHooks->undo(); }
static void    luaFactoryViewUndo(uint8_t, LuaView& v, char*) { if (!luaHasUndo()) v.hidden = true; }

void factoryLuaAdd(LuaMenu& m, uint8_t id) {
    m.folder(id, 0, "Werkseinstellung");
    m.select(id + 1, id, "Sounds mitloeschen", FACTORY_LUA_NOYES, luaFactoryGetSounds, luaFactorySetSounds)->view = luaFactoryViewSounds;
    m.select(id + 2, id, "Zuruecksetzen", FACTORY_LUA_OPTIONS, luaFactoryGetReset, luaFactorySetReset);
    m.select(id + 3, id, "Reset rueckgaengig", FACTORY_LUA_NOYES, luaFactoryGetUndo, luaFactorySetUndo)->view = luaFactoryViewUndo;
}

// ── Ausfuehren (ESP32) ─────────────────────────────────────────────────
#if defined(ARDUINO) && defined(ESP32)
#include <Arduino.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <string.h>
#include <stdlib.h>

static const RcFactoryConfig* fcfg = nullptr;
static bool          fUndo    = false;
static uint8_t       fWhat    = 0;
static bool          fSounds  = false;
static unsigned long fAt      = 0;
static WebServer*    fServer  = nullptr;

static constexpr const char* RB_MARK = "_rb";      // Kennung im ersten rb_-Namensraum
static constexpr const char* KEEP_NS = "rc_keep";  // Zwischenablage fuer keep-Schluessel

static void rbName(const char* ns, char* out) {    // "rb_" + Name, max. 15 Zeichen
    strcpy(out, "rb_");
    strncat(out, ns, 12);
}

static bool keyInList(const char* key, const char* const* list, uint8_t n) {
    for (uint8_t i = 0; i < n; i++) if (strcmp(key, list[i]) == 0) return true;
    return false;
}

static bool copyEntry(nvs_handle_t s, nvs_handle_t d, const nvs_entry_info_t& e) {
    const char* k = e.key;
    switch (e.type) {
        case NVS_TYPE_U8:  { uint8_t  v; return nvs_get_u8 (s, k, &v) == ESP_OK && nvs_set_u8 (d, k, v) == ESP_OK; }
        case NVS_TYPE_I8:  { int8_t   v; return nvs_get_i8 (s, k, &v) == ESP_OK && nvs_set_i8 (d, k, v) == ESP_OK; }
        case NVS_TYPE_U16: { uint16_t v; return nvs_get_u16(s, k, &v) == ESP_OK && nvs_set_u16(d, k, v) == ESP_OK; }
        case NVS_TYPE_I16: { int16_t  v; return nvs_get_i16(s, k, &v) == ESP_OK && nvs_set_i16(d, k, v) == ESP_OK; }
        case NVS_TYPE_U32: { uint32_t v; return nvs_get_u32(s, k, &v) == ESP_OK && nvs_set_u32(d, k, v) == ESP_OK; }
        case NVS_TYPE_I32: { int32_t  v; return nvs_get_i32(s, k, &v) == ESP_OK && nvs_set_i32(d, k, v) == ESP_OK; }
        case NVS_TYPE_U64: { uint64_t v; return nvs_get_u64(s, k, &v) == ESP_OK && nvs_set_u64(d, k, v) == ESP_OK; }
        case NVS_TYPE_I64: { int64_t  v; return nvs_get_i64(s, k, &v) == ESP_OK && nvs_set_i64(d, k, v) == ESP_OK; }
        case NVS_TYPE_STR: {
            size_t n = 0;
            if (nvs_get_str(s, k, nullptr, &n) != ESP_OK) return false;
            char* buf = (char*)malloc(n ? n : 1);
            if (!buf) return false;
            bool ok = nvs_get_str(s, k, buf, &n) == ESP_OK && nvs_set_str(d, k, buf) == ESP_OK;
            free(buf);
            return ok;
        }
        case NVS_TYPE_BLOB: {
            size_t n = 0;
            if (nvs_get_blob(s, k, nullptr, &n) != ESP_OK) return false;
            void* buf = malloc(n ? n : 1);
            if (!buf) return false;
            bool ok = nvs_get_blob(s, k, buf, &n) == ESP_OK && nvs_set_blob(d, k, buf, n) == ESP_OK;
            free(buf);
            return ok;
        }
        default: return true;
    }
}

// Kopiert alle Eintraege von src nach dst. only != nullptr: nur diese
// Schluessel. skipMark: die Kennung _rb nicht mitnehmen.
static bool copyNs(const char* src, const char* dst, const char* const* only, uint8_t onlyN,
                   bool skipMark) {
    nvs_handle_t hs, hd;
    if (nvs_open(src, NVS_READONLY, &hs) != ESP_OK) return true;   // leer = nichts zu tun
    if (nvs_open(dst, NVS_READWRITE, &hd) != ESP_OK) { nvs_close(hs); return false; }
    bool ok = true;
    nvs_iterator_t it = nullptr;
    esp_err_t e = nvs_entry_find(NVS_DEFAULT_PART_NAME, src, NVS_TYPE_ANY, &it);
    while (e == ESP_OK) {
        nvs_entry_info_t info;
        nvs_entry_info(it, &info);
        bool take = !(skipMark && strcmp(info.key, RB_MARK) == 0) &&
                    (!only || keyInList(info.key, only, onlyN));
        if (take && !copyEntry(hs, hd, info)) ok = false;
        e = nvs_entry_next(&it);
    }
    nvs_release_iterator(it);
    if (nvs_commit(hd) != ESP_OK) ok = false;
    nvs_close(hd);
    nvs_close(hs);
    return ok;
}

static void eraseNs(const char* ns) {
    nvs_handle_t h;
    if (nvs_open(ns, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_erase_all(h);
    nvs_commit(h);
    nvs_close(h);
}

static size_t usedEntries(const char* ns) {
    nvs_handle_t h;
    size_t n = 0;
    if (nvs_open(ns, NVS_READONLY, &h) != ESP_OK) return 0;
    nvs_get_used_entry_count(h, &n);
    nvs_close(h);
    return n;
}

static bool readUndoMark() {
    if (!fcfg || fcfg->nsCount == 0) return false;
    char rb[16]; rbName(fcfg->ns[0], rb);
    nvs_handle_t h;
    if (nvs_open(rb, NVS_READONLY, &h) != ESP_OK) return false;
    uint8_t v = 0;
    bool ok = nvs_get_u8(h, RB_MARK, &v) == ESP_OK && v == 1;
    nvs_close(h);
    return ok;
}

// Rueckhol-Kopie anlegen. false = kein Platz bzw. Fehler (dann keine Kopie).
static bool snapshot() {
    char rb[16];
    for (uint8_t i = 0; i < fcfg->nsCount; i++) { rbName(fcfg->ns[i], rb); eraseNs(rb); }
    size_t need = 0;
    for (uint8_t i = 0; i < fcfg->nsCount; i++) need += usedEntries(fcfg->ns[i]);
    nvs_stats_t st = {};
    // Eine Seite (126 Eintraege) braucht das NVS selbst zum Aufraeumen
    if (nvs_get_stats(NVS_DEFAULT_PART_NAME, &st) != ESP_OK || st.free_entries < need + 126 + 8) {
        Serial.printf("[Werkseinstellung] Kein Platz fuer Rueckhol-Kopie (%u frei, %u noetig)\n",
                      (unsigned)st.free_entries, (unsigned)need);
        return false;
    }
    bool ok = true;
    for (uint8_t i = 0; i < fcfg->nsCount && ok; i++) {
        rbName(fcfg->ns[i], rb);
        ok = copyNs(fcfg->ns[i], rb, nullptr, 0, false);
    }
    if (ok) {
        rbName(fcfg->ns[0], rb);
        nvs_handle_t h;
        ok = nvs_open(rb, NVS_READWRITE, &h) == ESP_OK;
        if (ok) { ok = nvs_set_u8(h, RB_MARK, 1) == ESP_OK && nvs_commit(h) == ESP_OK; nvs_close(h); }
    }
    if (!ok) for (uint8_t i = 0; i < fcfg->nsCount; i++) { rbName(fcfg->ns[i], rb); eraseNs(rb); }
    return ok;
}

static void doReset(bool sounds) {
    bool snap = snapshot();
    Serial.printf("[Werkseinstellung] Rueckhol-Kopie: %s\n", snap ? "angelegt" : "keine");
    for (uint8_t i = 0; i < fcfg->nsCount; i++) {
        const char* ns = fcfg->ns[i];
        eraseNs(KEEP_NS);
        if (fcfg->keepCount) copyNs(ns, KEEP_NS, fcfg->keep, fcfg->keepCount, false);
        eraseNs(ns);
        if (fcfg->keepCount) copyNs(KEEP_NS, ns, nullptr, 0, false);
        eraseNs(KEEP_NS);
    }
    if (sounds && fcfg->hasSounds && fcfg->wipeSounds) {
        Serial.println("[Werkseinstellung] Sound-Dateien werden geloescht");
        fcfg->wipeSounds();
    }
    Serial.println("[Werkseinstellung] Fertig, Neustart");
}

static void doUndo() {
    char rb[16];
    for (uint8_t i = 0; i < fcfg->nsCount; i++) {
        rbName(fcfg->ns[i], rb);
        eraseNs(fcfg->ns[i]);
        copyNs(rb, fcfg->ns[i], nullptr, 0, true);
    }
    for (uint8_t i = 0; i < fcfg->nsCount; i++) { rbName(fcfg->ns[i], rb); eraseNs(rb); }
    Serial.println("[Werkseinstellung] Rueckhol-Kopie zurueckgespielt, Neustart");
}

static void hookReset(bool sounds) { rcFactoryRequest(RC_FACTORY_RESET, sounds); }
static void hookUndo()             { rcFactoryRequest(RC_FACTORY_UNDO); }
static FactoryLuaHooks espHooks = { hookReset, hookUndo, rcFactoryHasUndo, false };

void rcFactoryBegin(const RcFactoryConfig& cfg) {
    fcfg = &cfg;
    fUndo = readUndoMark();
    espHooks.sounds = cfg.hasSounds;
    factoryLuaHooks(&espHooks);
}

bool rcFactoryHasUndo() { return fUndo; }
bool rcFactoryPending() { return fWhat != 0; }

void rcFactoryRequest(uint8_t what, bool sounds) {
    if (!fcfg || fWhat) return;
    if (what == RC_FACTORY_UNDO && !fUndo) return;
    fWhat = what; fSounds = sounds; fAt = millis();
}

void rcFactoryLoop() {
    if (!fWhat || millis() - fAt < 600) return;
    if (fWhat == RC_FACTORY_RESET) doReset(fSounds);
    else doUndo();
    fWhat = 0;
    delay(100);
    rcRestartNow(false);   // v0.6.1 (RC_Common 1.15.0): WLAN bleibt an, NICHT speichern
}

// ── Web ────────────────────────────────────────────────────────────────
static void sendJson(const String& j) {
    fServer->sendHeader("Cache-Control", "no-cache");
    fServer->send(200, "application/json", j);
}

static void apiState() {
    String ap = (fcfg && fcfg->apName) ? String(fcfg->apName) : String("");
    ap.replace("\\", "\\\\"); ap.replace("\"", "\\\"");
    sendJson(String("{\"ok\":true,\"undo\":") + (fUndo ? "true" : "false") +
             ",\"sounds\":" + ((fcfg && fcfg->hasSounds) ? "true" : "false") +
             ",\"pending\":" + (fWhat ? "true" : "false") +
             ",\"ap\":\"" + ap + "\"}");
}

static void apiReset() {
    bool sounds = fServer->hasArg("sounds") && fServer->arg("sounds") == "1";
    rcFactoryRequest(RC_FACTORY_RESET, sounds);
    sendJson(fWhat ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"busy\"}");
}

static void apiUndo() {
    if (!fUndo) { sendJson("{\"ok\":false,\"error\":\"no_undo\"}"); return; }
    rcFactoryRequest(RC_FACTORY_UNDO);
    sendJson("{\"ok\":true}");
}

void rcFactoryRegister(WebServer& server) {
    fServer = &server;
    server.on("/api/factory", HTTP_GET, apiState);
    server.on("/api/factory/reset", HTTP_POST, apiReset);
    server.on("/api/factory/undo", HTTP_POST, apiUndo);
}
#endif
