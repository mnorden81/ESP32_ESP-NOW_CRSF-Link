# Versionsgeschichte ESP32_ESP-NOW_CRSF-Link

Bis v0.1.9 „Funk-Brücke“, Prüfstand im Repo RC-CRSF-Router-ESP32-S3 (`pruefstand/Funk_Bruecke/`). Neueste Version oben.

## v0.6.1
- **Neustart einheitlich mit allen Modulen (rc_restart.h, Kopie aus RC_Common 1.15.0).** Neue Taste „Link neu starten“ in der WebUI und neues Lua-Feld „Neustart“ (Nein/Jetzt, ID 24). Speichern startet wie bisher neu, jetzt 0,5 s nach der Antwort über denselben Ablauf; Firmware-Update und Werkseinstellung ebenso.
- **WLAN bleibt nach einem Neustart an.** War das WLAN vor dem Neustart an (auch nur per BOOT-Taste oder Lua „WLAN jetzt“), ist es danach sofort wieder an. Vorher war es nach dem Speichern oder einem Update aus, wenn „WLAN beim Start“ auf aus stand. Nach Strom aus gilt wie bisher „WLAN beim Start“.
- Die Seite wartet nach Speichern, Neustart oder Update, bis der Link wieder antwortet, und lädt dann neu (vorher Meldung „Gespeichert, Neustart ...“ ohne Neuladen).
- Noch nicht auf Hardware getestet.

## v0.6.0
- **Optional Bindephrase statt Fahrzeug-Kennung (RC_Common 1.12.0):** In der WebUI kann eine Bindephrase eingetragen werden, zum Beispiel dieselbe wie bei ELRS. Der Link rechnet daraus die 6-Byte-UID (MD5 wie ELRS) und sendet Paketkopf Version 2; er spricht dann nur mit Teilen mit derselben Phrase. „Bindephrase löschen“ schaltet zurück auf die Kennung. Ohne Phrase bleibt alles wie bisher.
- Module brauchen dafür RC-Multiswitch v5.20, MS-Sound v1.35, Sound Mini v0.31, Sound-Basis v7.49 oder Router S3 v0.5.3. Alle Teile eines Fahrzeugs gleich einstellen (Phrase mit Phrase, Kennung mit Kennung).
- Lua zeigt bei „Kennung“ dann „Bindephrase (WebUI)“. Noch nicht auf Hardware getestet.

## v0.5.1
- **WLAN bleibt am Windows-Laptop verbunden (RC_Common 1.10.2):** Das Modul meldet sich beim Verbinden nicht mehr als Router (DHCP ohne Gateway und DNS). Vorher trug Windows 10/11 das Modul als Weg ins Internet ein und trennte nach einigen Minuten, erst Neuverbinden half.
- **Kein langer Hänger mehr, wenn ein Gerät aus dem WLAN fällt:** Die Hauptseite wird mit 3 s Zeitlimit gesendet (vorher bis zu 17 s Stillstand, `errno 11` im Log).
- Gleicher Fix wie Sound-Basis v7.46, dort auf Hardware getestet. In diesem Modul noch nicht auf Hardware getestet.

## v0.5.0
Ideen aus Wilhelm Meiers ESP-NOW-Protokoll v5 (ELRS-Fork `wmextensions`), passend zu RC_Common 1.10.0 in den Modulen.
- **Bündel:** Mehrere CRSF-Frames in einem Funkpaket (neuer Pakettyp 4). Ein Kanal-Frame schickt das Bündel sofort, sonst spätestens nach 3 ms. Nur an Gegenstellen, die es im Ping melden (Link ab v0.5.0, Module ab RC_Common 1.10.0); ältere bekommen weiter ein Paket je Frame.
- **Kanalrate ab Werk 10 ms** (100 Hz) statt jedes Frame. Gilt für neue Links und nach Werkseinstellung; ein vorhandener Link behält seinen Wert (Lua „Kanäle alle“ oder WebUI).
- **ELRS-Link-Status:** Am Empfänger wertet der Link die Link-Statistik (0x14, Uplink-LQ) aus und schickt in jedem Bündel mit, ob der ELRS-Link steht. Meldet die Empfängerseite „weg“, schreibt der Link am Modul keine Kanäle mehr aufs Kabel, das Modul geht in seinen Failsafe. Ohne Link-Statistik (kein ELRS) bleibt alles wie bisher.
- **Selbstheilung:** 200 ms ohne Sende-Quittung oder 50 Sendefehler hintereinander = ESP-NOW-Neustart.
- WebUI: ELRS-Link, Bündel raus/rein, Kanäle nicht ausgegeben, Neustarts Funk. `funk_bundle.h` ist eine unveränderte Kopie aus RC_Common 1.10.0.
- Noch nicht auf Hardware getestet.

## v0.4.0
- **Neu: Werkseinstellung mit Rückhol-Kopie** (gleich wie in den Modulen, `factory_reset.*` als Auszug aus RC_Common 1.7.0 im Sketch-Ordner). Löscht den NVS-Bereich `funkbr` und startet neu. Vorher legt der Link eine Rückhol-Kopie an, „Letzten Reset rückgängig“ / Lua „Reset rueckgaengig“ spielt sie zurück.
- Auslöser: WebUI-Karte „Werkseinstellung“; Lua-Ordner „Werkseinstellung“ (Felder 20–23, „Sicher?“ und innerhalb von 10 s „JA, jetzt“); BOOT-Taste 10–15 s halten und loslassen (LED blinkt rot, ab 10 s Dauer-Rot, über 15 s = Abbruch).
- BOOT-Taste: WLAN jetzt mit 2–5 s halten und **loslassen** (vorher nach 2 s ohne Loslassen).
- Noch nicht auf Hardware getestet.

## v0.3.1
- ESP32-S3: CRSF-Kabel jetzt an den Standard-UART-Pins **RX 44 / TX 43** (auf dem S3-Zero mit „RX“/„TX“ beschriftet), wie Port A des Sound Mini S3. Vorher GPIO5/GPIO6: bestehenden Aufbau umstecken.
- C3 und klassischer ESP32 unverändert.
- **Hardware vollständig getestet 01.12.2026** (S3 am ELRS-Empfänger, Gegenstelle MS-Sound S3 mit eingebautem Funk): Link und MS-Sound im Lua sichtbar, Sound und Schalten per Widget laufen flott. Das MS-Sound-Lua lädt über Funk langsamer als per Kabel, aber vollständig.

## v0.3.0
- Eigenes Lua-Menü am Sender: der Link erscheint als eigenes Gerät („CRSF-Link-XXXX“ bzw. „Link-<Name>“) mit den Ordnern Funk (Rolle, Kennung, Kanal, Leistung, Kanäle alle, Verbindung), Gegenstellen (bis 4, Name, Verlust, RSSI), WLAN (jetzt an, dauerhaft an) und Global (LED Farbfolge, Lua-Nr).
- Kennung und Funkkanal sind im Lua nur Anzeige (ändern nur in der WebUI), damit sich ein Link hinter der Funkstrecke nicht selbst aussperrt. Leistung und „Kanäle alle“ wirken sofort.
- Eigene CRSF-Adresse 0xB0 + Lua-Nr − 1. Lua-Nr automatisch (am Empfänger 1, am Modul 2) oder fest 1–8 in der WebUI. Doppelte Nr wird erkannt und angezeigt.
- Anfragen an die eigene Adresse beantwortet der Link auf dem Weg, auf dem sie kamen, und gibt sie nicht weiter. Pings an alle gehen weiter, die eigene Antwort kommt zeitversetzt nach den Modulen.
- Firmware-Update per WLAN (OTA) in der WebUI.
- Einstellungen als Datei exportieren und importieren (Import trägt die Werte ins Formular ein, Speichern übernimmt sie).
- Lua-Technik: `lua_menu.*` aus RC_Common 1.5.2 (Kopie), dazu `link_crsf.*` als schlanker Ersatz für CRSF_ESP32. Prüfstand zeigt jetzt auch das Lua-Menü.

## v0.2.1
- Hardware-Test 19.11.2026 bestanden: am Empfänger mit Multiswitch S3 v5.04 als Teilnehmer. Kanäle, Lua-Menü und WM-Befehle laufen über Funk.
- Fehlersuche Rückweg: Status zeigt Gesamtzähler „Datenpakete aus Funk“, „Länge falsch / CRC falsch“, „Antworten Funk → Kabel (ohne Kanäle)“ mit Typ und Länge des letzten Frames, „Anfragen Kabel → Funk (ohne Kanäle)“.

## v0.2.0
- Eigenes Projekt und Repo „ESP32_ESP-NOW_CRSF-Link“. Sketch `firmware/ESP32_ESP-NOW_CRSF-Link/`.
- WLAN-Name „CRSF-Link-XXXX“ bzw. „Link-<Name>“ (vorher „Funk-Bruecke-XXXX“ / „Funk-<Name>“).
- Ping meldet zusätzlich die Rolle „Brücke“ (RC_Common 1.5.0). Multiswitch ab v5.01 und CRSF-Router ab v0.4.0 zeigen den Link so an. Gegenstellen mit v0.1.x werden weiter erkannt.
- Einstellungen aus v0.1.x bleiben erhalten (NVS `funkbr`).

## v0.1.9 (auf Hardware getestet 19.11.2026)
- Direkte Zustellung (Unicast) an bekannte Gegenstellen mit Quittung und Wiederholung durch den Funkchip, Rundruf nur ohne bekannte Gegenstelle.
- Name je Brücke (WebUI, WLAN-Name, Gegenstellen-Tabelle), Anzeige „am Empfänger“ / „am Modul“.
- Sendeleistung nach WLAN-Start erneut setzen. Neustart-Erkennung der Gegenstelle robuster.

## v0.1.8
- Verzögerung beseitigt: USB-Ausgabe blockiert nicht mehr ohne seriellen Monitor, veraltete Kanal-Frames werden bei Rückstau verworfen, UART-Sendepuffer, Zähler in der WebUI.

## v0.1.7
- Eigene MAC richtig lesen (war 00:00:…): WLAN-Name je Brücke verschieden, Laufzeitmessung funktioniert.

## v0.1.6
- Pull-up am CRSF-RX, damit ein offener Pin keine Störungen als Daten liefert.

## v0.1.5
- UART pro loop()-Durchlauf begrenzt (die Brücke am Empfänger hing sonst im Lesen fest).

## v0.1.4
- LED-Reihenfolge Standard GRB auch beim S3-Zero.

## v0.1.3
- WLAN-Blitz blau länger und heller.

## v0.1.2
- Neustart der Gegenstelle erkennen: Paketnummer neu synchronisieren.

## v0.1.1
- C3: BOOT-Taste ist GPIO9.

## v0.1.0
- Erster Prüfstand: durchsichtige Brücke, Messwerte, WebUI.
