# ESP32_ESP-NOW_CRSF-Link

CRSF per Funk statt Kabel: zwei kleine ESP32 ersetzen die CRSF-Leitung zwischen ELRS-Empfänger und einem Modul (Multiswitch, Soundmodul, CRSF-Router …). Übertragen wird mit **ESP-NOW** direkt zwischen den ESP32, ohne WLAN-Router.

Autor: PiperPilot · Version 0.4.0 · bis v0.1.9 hieß das Projekt „Funk-Brücke“ (Prüfstand im Repo RC-CRSF-Router-ESP32-S3). v0.1.9 ist am 19.11.2026 auf Hardware getestet: 0,2 % Verlust, Lua-Menü und Failsafe OK. v0.3.1 am 01.12.2026 mit vier Modulen voll getestet (siehe Testaufbau). Fertige Firmware: [PiperPilot Web-Flasher](https://mnorden81.github.io/PiperPilot-Web-Flasher/), Modul „CRSF-Link (ESP-NOW)“.

```
ELRS-Empfänger --Kabel--> Link 1  ~~ ESP-NOW ~~>  Link 2 --Kabel--> Modul
```

## Firmware-Video

[![Firmware-Video Teil 5: ESP-NOW CRSF-Link (zum Abspielen anklicken)](https://github.com/mnorden81/RC-CRSF-Router-ESP32-S3/raw/main/docs/video/firmware/vorschau-teil5.jpg)](https://github.com/mnorden81/RC-CRSF-Router-ESP32-S3/blob/main/docs/video/firmware/PiperPilot_Firmware_Teil5_CRSF-Link.mp4)

Teil 5 zeigt den ESP-NOW CRSF-Link mit Sprecher (ca. 2 Minuten): Status, Gegenstellen, Einstellungen und das eigene Lua-Menü. Alle sechs Teile der Reihe „PiperPilot Firmware im Überblick“ liegen im Repo [RC-CRSF-Router-ESP32-S3](https://github.com/mnorden81/RC-CRSF-Router-ESP32-S3/tree/main/docs/video/firmware).

## Testaufbau

![Testaufbau: ELRS-Empfänger mit CRSF-Link, dazu vier Module drahtlos per ESP-NOW, alle im ELRS-Lua des Senders sichtbar](docs/testaufbau-funk.jpg)

Am ELRS-Empfänger hängt ein CRSF-Link per Kabel. Zwei Multiswitch, ein Sound Mini und ein Multiswitch-Sound S3 empfangen per ESP-NOW-Funk, ohne eigenes Kabel zum Empfänger. Im ELRS-Lua des Senders erscheinen alle fünf Geräte: CRSF-Link-5604, MS-Sound S3@1, MultiSwitch 2@3, MultiSwitch@5 und Sound-Mini@0. Getestet am 01.12.2026 mit Link v0.3.1.

## Projektvideo

[![Projektvideo: CRSF-Ökosystem für RC-Modelle (zum Abspielen anklicken)](https://github.com/mnorden81/RC-CRSF-Router-ESP32-S3/raw/main/docs/video/projektvideo-vorschau.jpg)](https://github.com/mnorden81/RC-CRSF-Router-ESP32-S3/blob/main/docs/video/CRSF-Oekosystem_Projektvorstellung.mp4)

Rund zwei Minuten Überblick über das ganze CRSF-Ökosystem: CRSF-Router, Multiswitch, Soundmodule, der ESP-NOW-CRSF-Link mit Funk in den Modulen und die Prüfstände für WebUI und Lua-Menü. Bild anklicken, dann startet das Video auf GitHub. Das Video liegt im Repo [RC-CRSF-Router-ESP32-S3](https://github.com/mnorden81/RC-CRSF-Router-ESP32-S3/tree/main/docs/video), weil es alle Module gemeinsam zeigt.

## Funktionen

- **Durchsichtig:** jedes gültige CRSF-Frame vom Kabel (CRC geprüft) wird gefunkt, jedes gefunkte Frame aufs Kabel geschrieben. Kanäle, Telemetrie und das Lua-Menü des Senders laufen ohne Änderung an den Modulen.
- **Gleiche Firmware für beide Seiten**, keine Rolle einzustellen. Die WebUI zeigt automatisch „am Empfänger“ oder „am Modul“.
- **Direkte Zustellung (Unicast)** an jede bekannte Gegenstelle: der Funkchip wartet auf die Quittung und wiederholt verlorene Pakete selbst. Ein Rundruf-Ping alle 200 ms findet neue Gegenstellen.
- **Bündel (seit v0.5.0):** Mehrere CRSF-Frames (Kanäle, Telemetrie, Lua) fahren in einem Funkpaket. Das spart Funkzeit und stört den ELRS-Empfänger daneben weniger. Ältere Gegenstellen bekommen weiter ein Paket je Frame.
- **ELRS-Link-Status (seit v0.5.0):** Der Link am Empfänger liest die Link-Statistik des Empfängers und schickt mit, ob der ELRS-Link steht. Ist er weg, gibt der Link (oder das Modul mit eingebautem Funk) am Modul keine Kanäle mehr aus, das Modul geht sofort in seinen Failsafe. Ohne Link-Statistik (anderer Empfänger) bleibt alles wie bisher.
- **Selbstheilung (seit v0.5.0):** Kommt vom Funkchip keine Sende-Quittung mehr oder schlägt das Senden dauernd fehl, startet der Link ESP-NOW neu. Die WebUI zählt die Neustarts.
- **Netz:** alle Links und Module mit derselben Fahrzeug-Kennung und demselben Funkkanal gehören zusammen (bis 8 Gegenstellen). Ab v0.6.0 optional statt der Kennung eine **Bindephrase** (zum Beispiel dieselbe wie bei ELRS, 6-Byte-UID wie ELRS): dann auf allen Teilen dieselbe Phrase eintragen.
- **Failsafe:** kommt nichts mehr aus dem Funk, schreibt der Link nichts aufs Kabel. Das Modul geht in seinen eigenen Failsafe wie bei abgezogenem Kabel.
- **Messwerte** je Gegenstelle: Pakete/s, Verlust, Aussetzer > 200 ms, längste Lücke, Laufzeit, RSSI. In der WebUI und im seriellen Monitor (115200).
- Läuft auf ESP32-S3-Zero, ESP32-C3 und klassischem ESP32, auch gemischt.

## Zusammenspiel mit den Modulen

Seit **RC_Common 1.5.0** steckt dieselbe Funk-Technik direkt in den Modulen (`funk_link.*`, gleiches Paketformat):

| Modul | ab Version | Einstellung |
|---|---|---|
| RC-Multiswitch C3/S3, Multiswitch Basis/TXRX | v5.01 | RC-System „CRSF + Funk senden (Zentrale)“ oder „CRSF aus Funk (Teilnehmer)“ |
| RC-CRSF-Router-ESP32-S3 | v0.4.0 | Eingang „Kabel + Funk (Zentrale)“ oder „Funk (Teilnehmer)“ |
| ESP32-Sound-Mini-S3 (S3 und C3) | v0.14 | Betrieb „Kabel + Funk (Zentrale)“ oder „Funk (Teilnehmer)“ |
| ESP32-Sound-Basis_Ziege-One | v7.25 | RC-System „CRSF + Funk senden (Zentrale)“ oder „CRSF aus Funk (Teilnehmer)“ |
| RC-Multiswitch-Sound-ESP32-S3 (auch RC-Sound-SD) | v1.10 | RC-System „CRSF + Funk senden (Zentrale)“ oder „CRSF aus Funk (Teilnehmer)“ |

Ein Link passt an jede Seite. Beispiele:
- Link am Empfänger, Multiswitch als Teilnehmer: kein Kabel zum Multiswitch.
- Ein Modul als Zentrale am Empfänger, Link an einem Gerät ohne Funk-Firmware (z. B. ein Modul mit älterer Firmware, der G030-Multiswitch oder ein fremdes CRSF-Gerät).
- Zwei Links: jedes Modul ohne Funk-Firmware.

Im Ping meldet sich der Link ab v0.2.0 als „Brücke“, die Module zeigen ihn so in ihrer Gegenstellen-Liste.

## Ohne Link: ESP-NOW-Master im Empfänger (Wilhelm Meier)

Wilhelm Meier (wimalopaan) hat einen **ESP-NOW-Master direkt in den ELRS-Empfänger** eingebaut ([github.com/wimalopaan/ExpressLRS](https://github.com/wimalopaan/ExpressLRS), Zweig `wmextensions`, Build-Schalter `-DWMESPNOW`, Protokoll v5, seit 25.12.2026 v6). Der ESP32 im Empfänger funkt dann selbst und fragt bis zu 4 Module (v6: 3, der vierte Platz ist für seine PC-Bridge) alle 10 ms ab. Für diesen Fall braucht man **keinen CRSF-Link am Empfänger** mehr: Die Module melden sich direkt beim Master an.

```
Sender (ELRS 4) ~~ ELRS ~~> Empfänger mit WM-Master ~~ ESP-NOW ~~> Modul (Platz 1-4)
```

| Modul | ab Version | Einstellung |
|---|---|---|
| RC-Multiswitch C3/S3, Multiswitch Basis/TXRX | v5.19 (v6 ab v5.20) | RC-System „CRSF aus WM-Master (ESP-NOW v5/v6)“ |
| RC-CRSF-Router-ESP32-S3 | v0.5.2 (v6 ab v0.5.3) | Eingang „Funk (WM-Master)“ |
| ESP32-Sound-Mini-S3 (S3 und C3) | v0.30 (v6 ab v0.31) | Betrieb „Funk (WM-Master)“ |
| ESP32-Sound-Basis_Ziege-One | v7.48 (v6 ab v7.49) | RC-System „CRSF aus WM-Master (ESP-NOW v5/v6)“ |
| RC-Multiswitch-Sound-ESP32-S3 (auch RC-Sound-SD) | v1.34 (v6 ab v1.35) | RC-System „CRSF aus WM-Master (ESP-NOW v5/v6)“ |

In jedem Modul die **ELRS-Bindephrase** eintragen (dieselbe wie bei Sender und Empfänger), den WLAN-Kanal des Masters sucht das Modul selbst. Kanäle, Lua-Menü und TBS Agent laufen dann ohne Kabel. Gerade die Platinen vom RC-Modellbauer (Multiswitch Basis/TXRX, Sound-Basis) bekommen so neben dem WebUI auch die Bedienung am Sender.

**Wann trotzdem der Link?**
- Der Empfänger läuft mit normaler ELRS-Firmware, oder der Sender noch mit ELRS 3 (Wilhelms Fork ist ELRS 4).
- Mehr als 4 Module (bei v6 mehr als 3), oder Module mit älterer Firmware, der G030-Multiswitch oder fremde CRSF-Geräte am Kabel.
- Größerer Abstand: Kleine Empfänger haben oft eine schwache WLAN-Antenne (Test 24.12.2026 mit HelloRadio HR8E: −49 dBm bei 20 cm, nur −81 dBm bei 1,5 m). Der Link hat dagegen eine eigene Antenne und sendet mit bis zu 20 dBm.

Beide Wege lassen sich nicht im selben Modul mischen: Ein Modul ist entweder Teilnehmer an unserem Funk (Kennung + Kanal) oder am WM-Master (Bindephrase).

## Anschluss

| Board | CRSF RX | CRSF TX | LED | BOOT |
|---|---|---|---|---|
| ESP32-S3-Zero | GPIO44 (Pin „RX“) | GPIO43 (Pin „TX“) | GPIO21 (RGB) | GPIO0 |
| ESP32-C3 | GPIO20 | GPIO21 | GPIO8 (unbestätigt) | GPIO9 |
| ESP32 (klassisch) | GPIO16 | GPIO17 | GPIO2 | GPIO0 |

- **Link am Empfänger:** RX an TX des Empfängers, TX an RX des Empfängers, GND, 5 V.
- **Link am Modul:** RX an TX des Moduls (CRSF-Eingang), TX an RX des Moduls, GND, 5 V.
- S3 ab v0.3.1 an den Standard-UART-Pins RX 44 / TX 43 wie Port A des Sound Mini S3 (bis v0.3.0 GPIO5/GPIO6: bei älterem Aufbau umstecken).
- RX und TX immer **über Kreuz**. Aufbau auf dem Breadboard: [docs/STECKPLAN.md](docs/STECKPLAN.md).

## Flashen

Am einfachsten mit dem [PiperPilot Web-Flasher](https://mnorden81.github.io/PiperPilot-Web-Flasher/) (Chrome oder Edge): bei **CRSF-Link (ESP-NOW)** das Board wählen, **Installieren**, COM-Port wählen. Die Frage nach dem Löschen („Erase device“) mit **nicht löschen** beantworten, dann bleiben die Einstellungen erhalten. Angeboten wird immer das [neueste freigegebene Release](https://github.com/mnorden81/ESP32_ESP-NOW_CRSF-Link/releases/latest); dort liegt auch `<chip>-app.bin` für ein Update per WLAN.

Ungetestete Stände aus `main` baut GitHub bei jedem Push: Reiter **Actions** → „Firmware bauen“ → neuester Lauf → unten bei **Artifacts** `esp-now-crsf-link-s3`, `-c3` oder `-esp32`.

- `ESP32_ESP-NOW_CRSF-Link_xx_komplett.bin` per USB ab Adresse **0x0** flashen (z. B. mit dem Espressif Web-Flasher). Das löscht alle Einstellungen.
- `ESP32_ESP-NOW_CRSF-Link_xx_ota.bin` ist für ein späteres Update per WLAN: WebUI → „Firmware-Update“ (ab v0.3.0). Die Einstellungen bleiben erhalten.
- Arduino IDE: `firmware/ESP32_ESP-NOW_CRSF-Link/ESP32_ESP-NOW_CRSF-Link.ino` öffnen. Board „ESP32S3 Dev Module“, „ESP32C3 Dev Module“ (beide USB CDC On Boot **an**) oder „ESP32 Dev Module“. esp32-Core 3.x, keine weiteren Bibliotheken.

Ein Update von der Funk-Brücke v0.1.x behält alle Einstellungen.

## Bedienung

- WLAN „CRSF-Link-XXXX“ (mit Namen „Link-<Name>“), Passwort `123456789`, Seite **http://192.168.1.1**. Das WLAN läuft auf dem Funkkanal.
- **BOOT 2–5 s halten und loslassen** = WLAN an/aus.
- **BOOT 10–15 s halten und loslassen** = Werkseinstellung (ab v0.4.0, LED blinkt rot, ab 10 s Dauer-Rot; länger als 15 s = abgebrochen).

| LED | Bedeutung |
|---|---|
| grün blinkt langsam | Funk-Verbindung da, Kanäle kommen |
| grün blinkt schnell | Funk-Verbindung da, aber keine Kanäle |
| rot blinkt | keine Funk-Verbindung |
| kurz blau alle 2 s | WLAN ist an |
| BOOT gehalten: blau / rot blinkend / rot | jetzt loslassen = WLAN / weiter halten / jetzt loslassen = Werkseinstellung |

Sind Rot und Grün vertauscht, in der WebUI „LED-Reihenfolge“ umstellen (Standard GRB).

**Werkseinstellung (ab v0.4.0):** WebUI-Karte „Werkseinstellung“, Lua-Ordner „Werkseinstellung“ oder BOOT 10–15 s. Setzt Name, Kennung, Kanal, Leistung, Baudrate, Kanal-Intervall, LED, WLAN und Lua-Nr zurück und startet neu. Danach heißt das WLAN wieder „CRSF-Link-XXXX“ und die Gegenstelle braucht wieder dieselbe Kennung und denselben Kanal (Standard 1/1). Vorher legt der Link eine Rückhol-Kopie an, „Letzten Reset rückgängig“ bzw. Lua „Reset rueckgaengig“ holt die alten Einstellungen zurück.

**Einstellungen sichern:** WebUI → „Exportieren“ speichert eine Datei, „Importieren“ trägt die Werte ins Formular ein (Name prüfen, dann Speichern). Praktisch, um einen zweiten Link gleich einzustellen.

### Lua-Menü am Sender (ab v0.3.0)

Jeder Link erscheint im ELRS-Lua als eigenes Gerät:

| Ordner | Inhalt |
|---|---|
| Funk | Rolle, Kennung und Kanal (nur Anzeige), Leistung, Kanäle alle (nur am Empfänger), Verbindung |
| Gegenstellen | bis 4 Zeilen: Name, Verlust, RSSI |
| WLAN | WLAN jetzt an/aus, dauerhaft an |
| Global | LED Farbfolge, Lua-Nr |
| Werkseinstellung (ab v0.4.0) | Zuruecksetzen (erst „Sicher?“, dann innerhalb von 10 s „JA, jetzt“), Reset rueckgaengig |

Kennung und Funkkanal lassen sich nur in der WebUI ändern: ein Link hinter der Funkstrecke wäre nach einer Änderung sofort nicht mehr erreichbar. Die CRSF-Adresse ist 0xB0 + Lua-Nr − 1. „Automatisch“ gibt am Empfänger Nr 1 und am Modul Nr 2. Hängen mehrere Links an Modulen, in der WebUI feste Nummern vergeben.

**Einstellungen** (auf allen Teilen gleich): Fahrzeug-Kennung 1–255 (Standard 1), Funkkanal 1–13 (Standard 1), Sendeleistung 2–20 dBm (Standard 8, im Modell besser 20), CRSF-Baudrate (Standard 420000), „Kanäle höchstens alle … ms“ (Standard 10 ms seit v0.5.0, 0 = jedes Frame), Name, LED-Reihenfolge, WLAN beim Start, Nr im Lua-Menü (Standard automatisch).

## Testablauf

1. **Grundtest:** beide Links an, Empfänger gebunden. Link 2 zeigt „Funk-Verbindung da“, Kanal-Frames aus Funk etwa so viele wie die ELRS-Paketrate.
2. **Modul** an Link 2: Kanäle reagieren ohne spürbare Verzögerung.
3. **Lua-Menü:** am Sender öffnen, das Modul erscheint und lässt sich einstellen.
4. **Failsafe:** Link 1 vom Strom trennen. Link 2 blinkt rot, das Modul geht in Failsafe. Wieder einschalten, es läuft sofort weiter.
5. **Messwerte** auf der Seite von Link 2: Verlust, Aussetzer, längste Lücke, Laufzeit.
6. **ELRS-Störung:** mit 2, 8 und 20 dBm testen, Link einmal direkt neben der Empfängerantenne, einmal 20 cm entfernt.

**Gutes Ergebnis:** Verlust unter 1 %, keine Aussetzer > 200 ms, Laufzeit unter 3 ms, ELRS-LQ bleibt gleich.

## Grenzen

- Die Laufzeit misst nur den Funkweg, nicht das Kabel davor und danach.
- Bei 500 Hz belegt der Funk viel Sendezeit. „Kanäle höchstens alle 4 ms“ begrenzt das.
- Keine Verschlüsselung, nur die Fahrzeug-Kennung bzw. die UID aus der Bindephrase (ab v0.6.0) trennt Fahrzeuge.
- ESP-NOW und ELRS nutzen beide 2,4 GHz. Den Link nicht direkt an die Empfängerantenne legen.

## Ordner

| Ordner | Inhalt |
|---|---|
| `firmware/ESP32_ESP-NOW_CRSF-Link/` | Arduino-Sketch |
| `docs/` | Steckplan Breadboard |
| `CHANGELOG.md` | alle Versionen |

## Verwandte Projekte

RC-CRSF-Router-ESP32-S3, RC-Multiswitch-ESP32-C3/-S3, ESP32-Multiswitch-Basis_Ziege-One, ESP32-Sound-Mini-S3, ESP32-Sound-Basis_Ziege-One, RC-Multiswitch-Sound-ESP32-S3 und RC-Sound-SD-ESP32-S3 (alle mit RC_Common `funk_link`, heute 1.7.0).

## Prüfstand (WebUI und Lua im Browser)

In [`pruefstand/`](pruefstand/) liegt eine Seite, die die echte Weboberfläche und das Lua-Menü dieser Firmware im Browser zeigt (alle Varianten, Modul simuliert): [Prüfstand öffnen](https://raw.githack.com/mnorden81/ESP32_ESP-NOW_CRSF-Link/main/pruefstand/pruefstand.html). Sie wird bei jeder Firmware-Änderung neu gebaut, die GitHub-Prüfung „Prüfstand" achtet darauf.
