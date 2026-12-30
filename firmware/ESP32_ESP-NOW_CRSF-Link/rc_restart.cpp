// rc_restart.cpp - Kopie aus RC_Common 1.15.0, siehe rc_restart.h
#include "rc_restart.h"

#if defined(ESP32) && !defined(RC_COMMON_HOST_TEST)
#include <Arduino.h>
#include <esp_system.h>
#include <esp_attr.h>

// Uebersteht ESP.restart(), nach Strom aus zufaellig (dann passt er nicht)
static RTC_NOINIT_ATTR uint32_t rcRestartMark;

static RcRestartConfig rcfg = {nullptr, nullptr, nullptr};
static RcRestartTimer  rtimer;
static int8_t          keepAp = -1;

void rcRestartBegin(const RcRestartConfig& cfg) {
    rcfg = cfg;
    rcRestartKeepAp();   // Merker sofort lesen und loeschen
}

void rcRestartRequest() {
    if (!rtimer.pending()) Serial.println("[Neustart] angefordert");
    rtimer.request(millis());
}

bool rcRestartPending() { return rtimer.pending(); }

void rcRestartLoop() {
    if (rtimer.due(millis())) rcRestartNow();
}

void rcRestartNow(bool save) {
    Serial.println("[Neustart] speichern, leise, neu starten");
    if (save && rcfg.save) rcfg.save();
    if (rcfg.quiet) rcfg.quiet();
    rcRestartMark = (rcfg.apActive && rcfg.apActive()) ? RC_RESTART_AP_MARK : 0;
    Serial.flush();
    delay(100);
    ESP.restart();
    while (true) delay(10);
}

bool rcRestartKeepAp() {
    if (keepAp < 0) {
        keepAp = rcRestartKeepApFrom(esp_reset_reason() == ESP_RST_SW, rcRestartMark) ? 1 : 0;
        rcRestartMark = 0;
        if (keepAp) Serial.println("[Neustart] WLAN war an, bleibt an");
    }
    return keepAp == 1;
}
#endif
