// funk_wm.h - RC_Common (seit 1.11.0): Teilnehmer am ESP-NOW-Master von
// Wilhelm Meier (wimalopaan), Protokoll v5 und (seit 1.11.1) v6.
//
// Wilhelms ELRS-Fork (github.com/wimalopaan/ExpressLRS, Zweig
// wmextensions, -DWMESPNOW) macht den ELRS-Empfaenger selbst zum
// ESP-NOW-Master. Er fragt bis zu 4 Slaves reihum alle 10 ms ab und
// schickt dabei die 16 Kanaele und die erweiterten CRSF-Frames (Lua,
// Kommandos) mit; der Slave antwortet 200 us spaeter mit seinen Frames.
// Dieses Modul nimmt als ein solcher Slave teil. Nachgebaut nach
// src/lib/EspNowLink (EspNowProtocol, EspNowSlaveLink) und wmucpp
// boards/esp32/multiswitch/main/espnow_slave.cpp, Stand 2026-12-22.
// v6 (Wilhelm ab 2026-12-25, docs/ESP-NOW-Protokoll.adoc) hat dasselbe
// Paketformat; neu sind nur Bits im Flag-Byte (Offset 16) und ein
// Steuer-Platz 3 fuer seine PC-Bridge. Der Master hat dann nur noch 3
// Empfaenger-Plaetze (0-2). Wir verstehen v5 und v6 und antworten in der
// Version des Masters.
//
// Paket (alle Zahlen little endian):
//   'E','N',5|6, Art, UID[6], Sitzung[4], Folgenummer[2], Flags[1]
//   Flags: Bit 0 Kanaele gueltig; nur v6: Bit 1 Rolle Steuerung (bei uns
//   immer 0 = Empfaenger), Bit 2 Suche: Steuer-Platz frei, Bit 3 Suche:
//   nur Steuer-Slaves (dann melden wir uns nicht an), Bits 4-7 frei = 0
//   Art 1 Abfrage  (Master -> Slave, Unicast): + Platz, Kanalmaske[2],
//                   dann RC-Frame 0x16 und weitere CRSF-Frames
//   Art 2 Antwort  (Slave -> Master, Unicast): + Master-MAC[6], Platz,
//                   dann CRSF-Frames (hoechstens 64 Byte)
//   Art 3 Anmelden (Slave -> Rundruf):         + Master-MAC[6], 0xFF
//   Art 4 Suche    (Master -> Rundruf):        nur der Kopf
// Die UID ist die ELRS-Bindungs-UID: die ersten 6 Byte von
// MD5("-DMY_BINDING_PHRASE=\"<Bindephrase>\"").
//
// Dieser Teil kommt ohne ESP32 und Arduino aus (Host-Tests). Funk, Task
// und Zeitgeber stehen in funk_link.cpp (Rolle FUNK_WM).
#ifndef RC_FUNK_WM_H
#define RC_FUNK_WM_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

static constexpr uint8_t  WM_VERSION          = 5;      // aeltester verstandener Stand
static constexpr uint8_t  WM_VERSION_V6       = 6;      // 1.11.1: Wilhelm ab 2026-12-25
static constexpr uint8_t  WM_V6_CONTROL_SLOT  = 3;      // v6: Platz der PC-Bridge
static constexpr uint8_t  WM_FLAG_VALID       = 0x01;
static constexpr uint8_t  WM_FLAG_CONTROL     = 0x02;   // v6, Antwort/Anmeldung
static constexpr uint8_t  WM_FLAG_CTRL_FREE   = 0x04;   // v6, nur Suche
static constexpr uint8_t  WM_FLAG_CTRL_ONLY   = 0x08;   // v6, nur Suche
static constexpr uint8_t  WM_MAX_SLAVES       = 4;
static constexpr uint8_t  WM_NO_SLOT          = 0xFF;
static constexpr uint8_t  WM_KIND_CYCLE       = 1;
static constexpr uint8_t  WM_KIND_REPLY       = 2;
static constexpr uint8_t  WM_KIND_JOIN        = 3;
static constexpr uint8_t  WM_KIND_DISCOVERY   = 4;
static constexpr size_t   WM_HEADER           = 17;
static constexpr size_t   WM_CYCLE_HEADER     = WM_HEADER + 3;
static constexpr size_t   WM_REPLY_HEADER     = WM_HEADER + 7;
static constexpr size_t   WM_MAX_PACKET       = 138;
static constexpr size_t   WM_MAX_PAYLOAD      = 64;     // Frames je Antwort
static constexpr uint32_t WM_REPLY_START_US   = 200;    // Antwort nach der Abfrage
static constexpr uint32_t WM_SEND_WINDOW_US   = 600;    // spaeter nicht mehr senden
static constexpr uint32_t WM_RC_TIMEOUT_US    = 100000; // ohne Abfrage = getrennt
static constexpr uint32_t WM_SEND_TIMEOUT_US  = 100000; // Quittung bleibt aus -> Neustart
static constexpr uint32_t WM_SCAN_DWELL_US    = 250000; // Kanalsuche: so lange je Kanal

// CRSF-CRC (Polynom 0xD5) ueber n Byte
inline uint8_t wmCrc8(const uint8_t* p, size_t n) {
    uint8_t c = 0;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; i++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0xD5) : (uint8_t)(c << 1);
    }
    return c;
}

// Ein CRSF-Frame so pruefen wie Wilhelms validFrame()
inline bool wmValidFrame(const uint8_t* f, size_t n) {
    if (n < 4 || n > 64 || (size_t)f[1] + 2 != n) return false;
    if (f[2] >= 0x28 && n < 6) return false;               // erweiterter Kopf
    if (f[2] == 0x0B && n != 6) return false;              // Heartbeat
    if (f[2] == 0x16 && n != 26 && n != 27) return false;  // Kanaele (+ Status-Byte)
    return wmCrc8(f + 2, n - 3) == f[n - 1];
}

inline bool wmValidFrames(const uint8_t* p, size_t n) {
    while (n) {
        if (n < 4) return false;
        size_t fn = (size_t)p[1] + 2;
        if (fn > n || !wmValidFrame(p, fn)) return false;
        p += fn; n -= fn;
    }
    return true;
}

inline uint16_t wmRead16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
inline uint32_t wmRead32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

// Abfrage oder Suche vom Master
struct WmPoll {
    uint8_t        kind = 0;
    uint8_t        version = WM_VERSION;   // 5 oder 6, so wird geantwortet
    uint32_t       session = 0;
    uint16_t       seq = 0;
    bool           valid = false;     // Master hat gueltige Kanaele (ELRS-Link steht)
    uint16_t       mask = 0;          // welche Kanaele gesetzt sind
    uint8_t        slot = WM_NO_SLOT;
    const uint8_t* frames = nullptr;  // zeigt in das Empfangspaket
    size_t         framesLen = 0;
};

// Prueft ein Paket wie Wilhelms decodePacket(), nimmt aber nur Abfrage und
// Suche an (Antworten anderer Slaves interessieren hier nicht). Bei v6
// werden ausserdem Suchen "nur Steuer-Slaves" und Abfragen an den
// Steuer-Platz 3 verworfen, wie in seinem EspNowSlaveLink::receive().
inline bool wmDecodePoll(const uint8_t* src, const uint8_t* d, size_t n,
                         const uint8_t uid[6], const uint8_t ownMac[6], WmPoll& out) {
    static const uint8_t zero[6] = {0, 0, 0, 0, 0, 0};
    if (!d || n < WM_HEADER || n > WM_MAX_PACKET) return false;
    if (d[0] != 'E' || d[1] != 'N' || (d[2] != WM_VERSION && d[2] != WM_VERSION_V6)) return false;
    if (memcmp(d + 4, uid, 6) != 0) return false;
    if (!memcmp(src, zero, 6) || (src[0] & 1) || !memcmp(src, ownMac, 6)) return false;
    WmPoll p;
    p.kind    = d[3];
    p.version = d[2];
    p.session = wmRead32(d + 10);
    p.seq     = wmRead16(d + 14);
    p.valid   = (d[16] & 1) != 0;
    if (p.version == WM_VERSION_V6) {
        uint8_t f = d[16];
        if (f & 0xF0) return false;                                   // reserviert
        if (f & WM_FLAG_CONTROL) return false;                        // nie vom Master
        if (p.kind != WM_KIND_DISCOVERY && (f & (WM_FLAG_CTRL_FREE | WM_FLAG_CTRL_ONLY))) return false;
        if (p.kind == WM_KIND_DISCOVERY && (f & WM_FLAG_CTRL_ONLY)) return false;   // nicht fuer Empfaenger
    }
    size_t off = WM_HEADER;
    if (p.kind == WM_KIND_DISCOVERY) {
        if (n != WM_HEADER) return false;
    } else if (p.kind == WM_KIND_CYCLE) {
        if (n < WM_CYCLE_HEADER + 26 || d[WM_HEADER] >= WM_MAX_SLAVES) return false;
        if (p.version == WM_VERSION_V6 && d[WM_HEADER] == WM_V6_CONTROL_SLOT) return false;
        p.slot = d[WM_HEADER];
        p.mask = wmRead16(d + WM_HEADER + 1);
        if (p.valid != (p.mask != 0)) return false;
        off = WM_CYCLE_HEADER;
    } else {
        return false;
    }
    p.frames    = d + off;
    p.framesLen = n - off;
    if (!wmValidFrames(p.frames, p.framesLen)) return false;
    if (p.kind == WM_KIND_CYCLE && p.frames[2] != 0x16) return false;
    out = p;
    return true;
}

// Kopf einer Antwort (slot gesetzt) bzw. Anmeldung (WM_NO_SLOT) schreiben.
// out braucht WM_REPLY_HEADER Byte, Ergebnis = Kopflaenge.
// version = Version des Masters (5 oder 6); Rolle ist immer Empfaenger.
inline size_t wmWriteReplyHeader(uint8_t* out, const uint8_t uid[6], uint32_t session, uint16_t seq,
                                 bool valid, const uint8_t master[6], uint8_t slot,
                                 uint8_t version = WM_VERSION) {
    out[0] = 'E'; out[1] = 'N'; out[2] = version;
    out[3] = slot == WM_NO_SLOT ? WM_KIND_JOIN : WM_KIND_REPLY;
    memcpy(out + 4, uid, 6);
    for (int i = 0; i < 4; i++) out[10 + i] = (uint8_t)(session >> (8 * i));
    out[14] = (uint8_t)seq;
    out[15] = (uint8_t)(seq >> 8);
    out[16] = valid ? 1 : 0;
    memcpy(out + WM_HEADER, master, 6);
    out[WM_HEADER + 6] = slot;
    return WM_REPLY_HEADER;
}

// Kanal-Frame des Masters (26 oder 27 Byte, mit Status-Byte) in ein
// normales 26-Byte-Frame umbauen, das jede CRSF-Bibliothek kennt.
inline uint8_t wmPlainRcFrame(const uint8_t* f, uint8_t n, uint8_t out[26]) {
    if (n != 26 && n != 27) return 0;
    memcpy(out, f, 25);
    out[0] = 0xC8;
    out[1] = 24;
    out[25] = wmCrc8(out + 2, 23);
    return 26;
}

// Gehoert ein erweitertes Frame vom Master zu diesem Modul? Frames an den
// ELRS-Empfaenger (0xEC) und an die Platz-Aliase 0xD0-0xD3 sind fuer
// Wilhelms eigene Slaves gedacht und werden hier verworfen, wie in seiner
// Multiswitch-Firmware.
inline bool wmForUs(const uint8_t* f, uint8_t n) {
    if (n < 4 || f[2] < 0x28) return false;   // Telemetrie vom Master: nicht fuer Slaves
    uint8_t dst = f[3];
    return dst != 0xEC && (dst < 0xD0 || dst > 0xD3);
}

// Darf ein Frame des Moduls zum Master? Kanaele und Link-Statistik nicht
// (der Master zaehlt Kanal-Frames als Fehler).
inline bool wmUplinkAllowed(const uint8_t* f, uint8_t n) {
    return n >= 4 && f[2] != 0x16 && f[2] != 0x14;
}

// ── Zustand des Slaves (Zeiten in us, Ueberlauf egal) ───────────────────
// Ablauf: Suche des Masters -> mit Wahrscheinlichkeit 1/4 nach
// 200..400 us anmelden. Der Master vergibt einen Platz und fragt ab da
// alle 10 ms per Abfrage; jede Abfrage wird nach 200 us beantwortet.
struct WmSlave {
    uint8_t  uid[6] = {0};
    uint8_t  own[6] = {0};
    uint8_t  master[6] = {0};
    bool     masterSeen = false;
    uint32_t session = 0;
    uint16_t seq = 0;
    uint8_t  version = WM_VERSION;   // 1.11.1: Protokoll des Masters (5/6)
    uint8_t  slot = WM_NO_SLOT;
    bool     valid = false;          // letzte Abfrage hatte gueltige Kanaele
    uint32_t lastMaster = 0, lastCycle = 0;
    bool     haveCycle = false;
    bool     replyDue = false;       // Antwort/Anmeldung steht an
    uint32_t dueAt = 0;
    uint32_t rnd = 1;
    // Zaehler
    uint32_t cycles = 0, discoveries = 0, joins = 0, slotChanges = 0;
    // Verlust aus den Folgenummern: Der Master zaehlt jedes Paket (eine
    // Abfrage je Platz + eine Suche je Zyklus). Zwischen zwei Abfragen an
    // uns liegt ohne Verlust immer derselbe Schritt k; k ist der kleinste
    // Schritt der letzten beiden Fenster zu je 64 Abfragen (folgt so einem
    // weiteren Slave). Ein Schritt von n*k heisst n-1 Abfragen verpasst.
    uint16_t pollSeq = 0;
    bool     havePollSeq = false;
    uint16_t stepCur = 0xFFFF, stepPrev = 0xFFFF;
    uint8_t  stepCount = 0;
    uint32_t polls = 0, pollsMissed = 0;

    uint16_t pollStep() const { return stepCur < stepPrev ? stepCur : stepPrev; }
    void notePoll(uint16_t s) {
        if (havePollSeq) {
            uint16_t step = (uint16_t)(s - pollSeq);
            if (step > 0 && step < 1000) {
                if (step < stepCur) stepCur = step;
                uint16_t k = pollStep();
                if (step > k) pollsMissed += (uint32_t)((step + k / 2) / k) - 1;
                if (++stepCount >= 64) { stepPrev = stepCur; stepCur = 0xFFFF; stepCount = 0; }
            }
        }
        pollSeq = s; havePollSeq = true; polls++;
    }

    void reset(const uint8_t u[6], const uint8_t mac[6], uint32_t seed) {
        uint8_t u2[6], m2[6];
        memcpy(u2, u, 6); memcpy(m2, mac, 6);
        *this = WmSlave();
        memcpy(uid, u2, 6); memcpy(own, m2, 6);
        rnd = seed;
        for (int i = 0; i < 6; i++) rnd = rnd * 33 + own[i];
        if (!rnd) rnd = 1;
    }
    uint32_t nextRandom() {          // Xorshift32 wie bei Wilhelm
        rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5;
        return rnd;
    }
    bool hasMaster(uint32_t now) const { return masterSeen && now - lastMaster < WM_RC_TIMEOUT_US; }
    bool connected(uint32_t now) const {
        return hasMaster(now) && slot != WM_NO_SLOT && haveCycle && now - lastCycle < WM_RC_TIMEOUT_US;
    }
    // Ohne Master bzw. ohne Abfrage zu lange: Platz aufgeben. true = Platz
    // ging verloren (die Warteschlangen sind dann zu leeren).
    bool expire(uint32_t now) {
        bool lost = false;
        if (masterSeen && !hasMaster(now)) { masterSeen = false; replyDue = false; lost = slot != WM_NO_SLOT; slot = WM_NO_SLOT; }
        if (slot != WM_NO_SLOT && haveCycle && now - lastCycle >= WM_RC_TIMEOUT_US) {
            slot = WM_NO_SLOT; replyDue = false; lost = true;
        }
        return lost;
    }

    // Paket vom Master annehmen. Ergebnis: 0 = verworfen, 1 = angenommen,
    // 2 = angenommen und Platz/Master neu (Warteschlangen leeren).
    // Bei einer Abfrage stehen die Frames danach in p.
    int accept(const uint8_t* src, const uint8_t* d, size_t n, uint32_t now, WmPoll& p) {
        if (!wmDecodePoll(src, d, n, uid, own, p)) return 0;
        expire(now);
        if (hasMaster(now) && memcmp(src, master, 6) != 0) return 0;        // fremder Master
        bool same = masterSeen && !memcmp(src, master, 6) && session == p.session && version == p.version;
        if (same && (int16_t)(p.seq - seq) <= 0) return 0;                  // alt/doppelt
        uint8_t newSlot = (same && p.kind == WM_KIND_DISCOVERY) ? slot : p.slot;
        int res = (!same || newSlot != slot) ? 2 : 1;
        if (newSlot != slot && newSlot != WM_NO_SLOT) slotChanges++;
        if (res == 2) { havePollSeq = false; stepCur = stepPrev = 0xFFFF; stepCount = 0; }   // neuer Master/Platz
        memcpy(master, src, 6);
        masterSeen = true;
        session = p.session;
        seq = p.seq;
        version = p.version;
        lastMaster = now;
        slot = newSlot;
        replyDue = false;
        uint32_t r = nextRandom();
        if (p.kind == WM_KIND_DISCOVERY) {
            discoveries++;
            if (slot == WM_NO_SLOT && ((r >> 16) & 3) == 0) {   // etwa jede 4. Suche
                replyDue = true;
                dueAt = now + WM_REPLY_START_US + r % 201;
            }
        } else {
            cycles++;
            notePoll(p.seq);
            lastCycle = now;
            haveCycle = true;
            valid = p.valid;
            replyDue = true;
            dueAt = now + WM_REPLY_START_US;
        }
        return res;
    }

    // Faellige Antwort: 0 = nichts, 1 = jetzt senden, -1 = Fenster verpasst
    int replyState(uint32_t now) {
        if (!replyDue) return 0;
        int32_t d = (int32_t)(now - dueAt);
        if (d < 0) return 0;
        replyDue = false;
        if ((uint32_t)d > WM_SEND_WINDOW_US) return -1;
        return 1;
    }
    // Wartezeit bis zur faelligen Antwort in us (0 = jetzt oder nichts)
    uint32_t waitUs(uint32_t now) const {
        if (!replyDue) return 0;
        int32_t d = (int32_t)(dueAt - now);
        return d > 0 ? (uint32_t)d : 0;
    }
    bool joining() const { return slot == WM_NO_SLOT; }
    size_t header(uint8_t* out) {
        if (slot == WM_NO_SLOT) joins++;
        return wmWriteReplyHeader(out, uid, session, seq, valid, master, slot, version);
    }
};

// ── Bindephrase -> UID (MD5, RFC 1321) ─────────────────────────────────
// Kleine eigene MD5, damit der Host-Test und alle Kerne dasselbe rechnen.
inline void wmMd5(const uint8_t* msg, size_t len, uint8_t out[16]) {
    static const uint32_t K[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
        0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
        0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
    static const uint8_t R[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                                  5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
                                  4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                                  6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
    uint32_t h[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    size_t total = ((len + 8) / 64 + 1) * 64;
    uint64_t bits = (uint64_t)len * 8;
    for (size_t off = 0; off < total; off += 64) {
        uint8_t blk[64];
        for (size_t i = 0; i < 64; i++) {
            size_t pos = off + i;
            if (pos < len) blk[i] = msg[pos];
            else if (pos == len) blk[i] = 0x80;
            else if (pos >= total - 8) blk[i] = (uint8_t)(bits >> (8 * (pos - (total - 8))));
            else blk[i] = 0;
        }
        uint32_t w[16];
        for (int i = 0; i < 16; i++) w[i] = wmRead32(blk + 4 * i);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        for (int i = 0; i < 64; i++) {
            uint32_t f; int g;
            if (i < 16)      { f = (b & c) | (~b & d); g = i; }
            else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) & 15; }
            else if (i < 48) { f = b ^ c ^ d;          g = (3 * i + 5) & 15; }
            else             { f = c ^ (b | ~d);       g = (7 * i) & 15; }
            uint32_t t = d; d = c; c = b;
            uint32_t x = a + f + K[i] + w[g];
            b = b + ((x << R[i]) | (x >> (32 - R[i])));
            a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    }
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) out[4 * i + j] = (uint8_t)(h[i] >> (8 * j));
}

// ELRS-UID aus der Bindephrase (wie ELRS-Configurator und Wilhelms Build)
inline void wmUidFromPhrase(const char* phrase, uint8_t uid[6]) {
    static const char pre[] = "-DMY_BINDING_PHRASE=\"";
    char buf[160];
    size_t n = 0;
    for (const char* s = pre; *s && n < sizeof(buf) - 2; s++) buf[n++] = *s;
    for (const char* s = phrase ? phrase : ""; *s && n < sizeof(buf) - 2; s++) buf[n++] = *s;
    buf[n++] = '"';
    uint8_t md[16];
    wmMd5((const uint8_t*)buf, n, md);
    memcpy(uid, md, 6);
}

#endif
