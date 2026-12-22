// wifi_ap.h - RC_Common 1.10.2: WLAN-Zugangspunkt (AP) stabil fuer Windows
// und Webseiten mit Zeitlimit senden. Nur ESP32, nur Header.
//
// rcApDhcpOhneRouter(): nach WiFi.softAP()/softAPConfig() aufrufen. Der
//   DHCP-Server nennt dem Geraet dann keinen Router (Gateway) und keinen
//   DNS-Server. Sonst traegt Windows 10/11 das Modul als Weg ins Internet
//   ein und trennt nach einigen Minuten, erst Neuverbinden hilft. Die Seite
//   unter der Modul-IP bleibt direkt erreichbar (gleiches Netz).
//   Zuerst in der Sound-Basis v7.46 (auf Hardware getestet 22.12.2026).
//
// rcSendWithBudget() / rcSendPage(): Daten ohne Warten auf den Socket
//   schreiben, hoechstens budgetMs lang. Der Webserver des Arduino-Cores
//   wartet bei einem Geraet, das gerade aus dem WLAN gefallen ist, bis zu
//   10 s je Schreibvorgang (Log "errno 11"), in der Zeit steht loop().
#ifndef RC_COMMON_WIFI_AP_H
#define RC_COMMON_WIFI_AP_H
#ifdef ARDUINO
#include <Arduino.h>
#include <WebServer.h>
#include <esp_netif.h>
#include <dhcpserver/dhcpserver.h>
#include <lwip/sockets.h>

inline bool rcApDhcpOhneRouter() {
    esp_netif_t* nif = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    if (!nif) { Serial.println("WLAN: DHCP-Einstellung nicht moeglich (kein AP)"); return false; }
    esp_netif_dhcps_stop(nif);
    dhcps_offer_t aus = 0;
    esp_err_t e1 = esp_netif_dhcps_option(nif, ESP_NETIF_OP_SET, ESP_NETIF_ROUTER_SOLICITATION_ADDRESS, &aus, sizeof(aus));
    esp_err_t e2 = esp_netif_dhcps_option(nif, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER, &aus, sizeof(aus));
    esp_err_t e3 = esp_netif_dhcps_start(nif);
    bool ok = e1 == ESP_OK && e2 == ESP_OK && (e3 == ESP_OK || e3 == ESP_ERR_ESP_NETIF_DHCP_ALREADY_STARTED);
    if (ok) Serial.println("WLAN: DHCP ohne Router/DNS (Geraet bleibt verbunden)");
    else    Serial.printf("WLAN: DHCP-Einstellung Fehler %d/%d/%d\n", (int)e1, (int)e2, (int)e3);
    return ok;
}

// Rohdaten an den aktuellen Client des Servers, Kopfzeilen schon gesendet.
// false = abgebrochen (Verbindung geschlossen, das Geraet laedt neu).
inline bool rcSendWithBudget(WebServer& server, const uint8_t* data, size_t len, uint32_t budgetMs) {
    NetworkClient client = server.client();
    int fd = client.fd();
    if (fd < 0) return false;
    uint32_t start = millis();
    size_t off = 0;
    while (off < len) {
        size_t n = len - off;
        if (n > 1436) n = 1436;
        int r = send(fd, data + off, n, MSG_DONTWAIT);
        if (r > 0) { off += (size_t)r; continue; }
        if (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK) break;
        if (millis() - start >= budgetMs) break;
        delay(2);
    }
    if (off < len) {
        Serial.printf("Web: Seite abgebrochen nach %lu ms (%u von %u Bytes), Geraet nicht erreichbar\n",
                      (unsigned long)(millis() - start), (unsigned)off, (unsigned)len);
        client.stop();
        return false;
    }
    return true;
}

// Ganze Seite (Kopf + Inhalt) mit Zeitlimit, gzip = Inhalt ist gzip-gepackt.
inline bool rcSendPage(WebServer& server, const char* type, const uint8_t* data, size_t len,
                       bool gzip = false, uint32_t budgetMs = 3000) {
    server.setContentLength(len);
    if (gzip) server.sendHeader("Content-Encoding", "gzip");
    server.send(200, type, "");
    return rcSendWithBudget(server, data, len, budgetMs);
}

#endif // ARDUINO
#endif // RC_COMMON_WIFI_AP_H
