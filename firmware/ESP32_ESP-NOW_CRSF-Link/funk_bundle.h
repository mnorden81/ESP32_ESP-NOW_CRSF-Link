// funk_bundle.h - RC_Common (seit 1.10.0): Buendel und ELRS-Link-Status
// fuer die Funk-Verbindung (ESP-NOW). Ohne ESP32 und Arduino, damit es
// Host-Tests gibt und der ESP32_ESP-NOW_CRSF-Link eine unveraenderte Kopie
// tragen kann. Benutzt von funk_link.*.
#ifndef RC_FUNK_BUNDLE_H
#define RC_FUNK_BUNDLE_H

#include <stdint.h>

// ── Buendel und ELRS-Link-Status (seit 1.10.0, ohne ESP32 testbar) ──────
static constexpr uint8_t  FUNK_CAP_BUNDLE      = 0x01;  // Ping: kann PKT_BUNDLE
static constexpr uint8_t  FUNK_FL_ELRS_KNOWN   = 0x01;  // Buendel-Flags: Status bekannt
static constexpr uint8_t  FUNK_FL_ELRS_OK      = 0x02;  //   ELRS-Link steht
static constexpr uint8_t  FUNK_BUNDLE_MAX      = 200;   // Flags + Frames je Funkpaket
static constexpr uint32_t FUNK_BUNDLE_WAIT_MS  = 3;     // ohne Kanal-Frame spaetestens
static constexpr uint32_t FUNK_ELRS_TIMEOUT_MS = 1000;  // ohne 0x14 = Link weg
static constexpr uint32_t FUNK_ELRS_HOLD_MS    = 500;   // so lange gilt eine Meldung

struct FunkBundle {
    uint8_t  buf[FUNK_BUNDLE_MAX];
    uint8_t  len = 0;          // 0 = leer, sonst Flags-Byte + Frames
    uint32_t firstMs = 0;      // Zeit des ersten Frames
    bool     hasRc = false;    // enthaelt ein Kanal-Frame (0x16)
    void clear() { len = 0; hasRc = false; }
    bool empty() const { return len <= 1; }
    bool fits(uint8_t n) const { return (uint16_t)(len ? len : 1) + n <= FUNK_BUNDLE_MAX; }
    // Frame anhaengen (n = ganze CRSF-Laenge). false, wenn es nicht passt.
    bool add(const uint8_t* f, uint8_t n, uint32_t now) {
        if (n < 4 || n > 64 || !fits(n)) return false;
        if (!len) { buf[0] = 0; len = 1; firstMs = now; }
        for (uint8_t i = 0; i < n; i++) buf[len + i] = f[i];
        len += n;
        if (f[2] == 0x16) hasRc = true;
        return true;
    }
    // Faellig: Kanal-Frame drin oder lange genug gewartet
    bool due(uint32_t now) const { return !empty() && (hasRc || now - firstMs >= FUNK_BUNDLE_WAIT_MS); }
};

// Zerlegt den Inhalt eines PKT_BUNDLE (body = Flags + Frames). Ruft
// cb(frame, laenge) je Frame mit passender Laengenangabe auf (CRC prueft der
// Aufrufer). Ergebnis: Anzahl Frames, -1 bei kaputtem Aufbau (dann wurde
// kein Frame ausgegeben).
template <typename F>
int funkBundleEach(const uint8_t* body, int blen, F cb) {
    if (blen < 1 || blen > FUNK_BUNDLE_MAX) return -1;
    int pos = 1, count = 0;
    while (pos < blen) {                       // erst Aufbau pruefen
        if (blen - pos < 4) return -1;
        int n = body[pos + 1] + 2;
        if (n < 4 || n > 64 || pos + n > blen) return -1;
        pos += n; count++;
    }
    for (pos = 1; pos < blen; pos += body[pos + 1] + 2) cb(body + pos, (uint8_t)(body[pos + 1] + 2));
    return count;
}

// ELRS-Link-Status aus der Link-Statistik (0x14) am Kabel. Uplink-LQ steht
// im dritten Nutzbyte (Frame-Byte 5). Ohne je eine 0x14 = "unbekannt"
// (anderer Empfaenger), dann bleibt alles wie bisher.
struct FunkElrsState {
    bool     seen = false;
    uint32_t lastMs = 0;
    uint8_t  lq = 0;
    void onFrame(const uint8_t* f, uint8_t n, uint32_t now) {
        if (n >= 14 && f[2] == 0x14) { seen = true; lastMs = now; lq = f[5]; }
    }
    uint8_t flags(uint32_t now) const {
        if (!seen) return 0;
        bool ok = now - lastMs <= FUNK_ELRS_TIMEOUT_MS && lq > 0;
        return FUNK_FL_ELRS_KNOWN | (ok ? FUNK_FL_ELRS_OK : 0);
    }
};
// ── Paketkopf (seit 1.12.0 auch mit Bindephrase) ───────────────────────
// Version 1:  'P','F',1, Kennung, Art, Folgenummer[2]            (7 Byte)
// Version 2:  'P','F',2, Kennung, Art, Folgenummer[2], UID[6]    (13 Byte)
// Version 2 gilt, sobald eine Bindephrase eingetragen ist: Dann zaehlt nur
// die 6-Byte-UID (MD5 der Phrase wie bei ELRS, wmUidFromPhrase()), die
// Kennung steht nur noch zur Anzeige drin. Ohne Phrase bleibt alles wie
// bisher (Version 1, Kennung). Beide Seiten muessen also gleich
// eingestellt sein: Phrase mit Phrase, Kennung mit Kennung.
static constexpr uint8_t FUNK_HDR_V1 = 7;
static constexpr uint8_t FUNK_HDR_V2 = 13;
static constexpr uint8_t FUNK_HDR_MAX = FUNK_HDR_V2;

// Kopf schreiben; uid = nullptr fuer Version 1. Ergebnis = Kopflaenge.
inline uint8_t funkWriteHdr(uint8_t* p, const uint8_t* uid, uint8_t group, uint8_t type, uint16_t seq) {
    p[0] = 'P'; p[1] = 'F'; p[2] = uid ? 2 : 1;
    p[3] = group; p[4] = type;
    p[5] = (uint8_t)seq; p[6] = (uint8_t)(seq >> 8);
    if (!uid) return FUNK_HDR_V1;
    for (int i = 0; i < 6; i++) p[7 + i] = uid[i];
    return FUNK_HDR_V2;
}

// Kopf pruefen: gehoert das Paket zu unserem Netz? uid = nullptr heisst
// "keine Phrase, Kennung gilt". Ergebnis = Kopflaenge, 0 = fremd/kaputt.
inline uint8_t funkCheckHdr(const uint8_t* d, int len, uint8_t group, const uint8_t* uid) {
    if (len < FUNK_HDR_V1 || d[0] != 'P' || d[1] != 'F') return 0;
    if (!uid) return (d[2] == 1 && d[3] == group) ? FUNK_HDR_V1 : 0;
    if (d[2] != 2 || len < FUNK_HDR_V2) return 0;
    for (int i = 0; i < 6; i++) if (d[7 + i] != uid[i]) return 0;
    return FUNK_HDR_V2;
}

// Text fuer Web/Lua: 0 = unbekannt, 1 = ok, 2 = weg
inline uint8_t funkElrsCode(uint8_t flags) {
    if (!(flags & FUNK_FL_ELRS_KNOWN)) return 0;
    return (flags & FUNK_FL_ELRS_OK) ? 1 : 2;
}

#endif
