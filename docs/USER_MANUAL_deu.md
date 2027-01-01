# EH3D-NODE-BUNGARD: Benutzerhandbuch

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · **Deutsch** · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Anleitung zum Verdrahten und Flashen](WIRING_AND_FLASHING_deu.md)**

Firmware für einen ESP32-S3, der am RS-232-Anschluss der Steuerung einer Bungard-CCD-Bohr- und Fräsmaschine den PC ersetzt. Ein Programm verbindet sich per TCP mit einem Token, schaltet die Maschine scharf und sendet die Bytes einer Bewegung; der Knoten reiht sie ein und sendet sie im Takt der Leitung (38400 Baud 8N1). Er liest außerdem die Maschinenlampen, steuert eine Spindel und bietet eine Web-Oberfläche. Er plant keine Bewegungen und hält keine eigenen Aufträge.

Stand: Die Regeln sind am Rechner getestet und die Abbilder bauen. **Er wurde nie auf eine Platine geschrieben, ausgeführt oder an eine Maschine angeschlossen.**

## Verdrahtung

**Alle folgenden Pins und Verbindungen sind die im Code festgelegten. Keine wurde an einer echten Platine geprüft: als unbestätigt behandeln und mit Schaltplan und Messgerät kontrollieren.**

Der Knoten ist das DTE-Ende eines geraden DB9-Kabels (kein Nullmodem). **Ein ESP32-Pin hat 3,3 V, RS-232 etwa ±12 V: nie direkt verbinden.** Einen mit 3,3 V versorgten MAX3232-Pegelwandler verwenden. Pin 7 und 8 sind in der Steuerung gebrückt; 2 und 6 bleiben frei.

| DB9 | Signal | GPIO |
|---|---|---|
| 3 | TXD | 17 |
| 4 | DTR | 15 |
| 1 | DCD | 16 |
| 9 | RI | 21 |
| 5 | GND | GND |

| Signal | GPIO | Bedeutung |
|---|---|---|
| HOME X / Y / Z | 1 / 2 / 7 | Achse auf ihrem Endschalter. |
| ENABLE / TOOL | 8 / 38 | Maschine aktiv; Werkzeug (nie leuchtend gesehen). |
| Spindle PWM | 4 | PWM mit 2000 Hz in einen PWM-zu-0-10-V-Wandler. |
| Run FWD / REV | 5 / 6 | Rechts- und Linkslauf, nie beide zugleich. |
| E-stop | — | Auf den S3-Platinen ohne Vorgabepin; in den Einstellungen wählen. |
| RS-485 TX/RX/DE | — | Nur für `spindle.drive = modbus`; auf S3-Platinen ohne Vorgabepins. |

- Jede Lampe über eine Transistorstufe lesen (10 k an die Basis eines NPN, Kollektor an den Pin): eine leuchtende Lampe zieht den Pin auf Low. Keine Optokoppler-LED direkt über eine Lampe legen.
- Nie einen Pin direkt an den Eingang des Umrichters legen: Transistor, Optokoppler oder Relais verwenden, mit einem Widerstand, der ihn beim Reset ausgeschaltet hält. Gemeinsame Masse mit Wandler und Umrichter.
- Der Stopptaster sollte zwei Kontakte haben: einer unterbricht ohne Mikrocontroller Spindelfreigabe und Enable (eine Trägerplatine, die nur als Entwurf existiert), der andere geht als Öffnerschleife nach Masse über einen geschützten Eingang an den Knoten.
- Platinen: `s3-eth` (Waveshare ESP32-S3-ETH, W5500 an GPIO 9-14), `s3-wifi` (ESP32-S3-WROOM-1 N16R8). `p4-eth` ist experimentell, hat eine andere Pintabelle, und die Maschinenausgänge bleiben aus, bis `pinout.enabled` eingeschaltet wird.

## Erste Einrichtung

1. Das Abbild Ihrer Platine (`s3-eth` oder `s3-wifi`) aus dem Release holen oder mit ESP-IDF 5.5.5 bauen. `-complete.bin` wird per Kabel an Adresse 0 geschrieben, `-app.bin` nimmt die Oberfläche an. Noch wurde kein Abbild auf eine Platine geschrieben.
2. Auf der Seite Maschine das Zugriffstoken der Steuerverbindung setzen (8 bis 64 druckbare Zeichen). Ohne Token verweigert der Knoten die Steuerung.
3. Ein Knoten ohne Benutzer öffnet das WLAN `EH3D-SETUP-xxxxxx`. Sein Passwort ist der Einrichtungscode, der nur auf der USB-Konsole erscheint (alle 15 s wiederholt).
4. Verbinden, `http://192.168.4.1/` öffnen, Code eingeben und den Administrator anlegen.
5. Zugangsweg (Kabel oder WLAN) und Namen des Knotens einstellen.

BOOT 8 s lang in den ersten 30 s nach dem Einschalten halten löscht Einstellungen und Benutzer.

## Web-Oberfläche

HTTP auf Port 80 und HTTPS auf 443 mit einem selbst erzeugten Zertifikat (Modus `http`, `both` oder `https`; Vorgabe `both`). Acht Sprachen. Rollen: Administrator (alles) und Betrachter (nur lesen). Falsche Passwörter werden gebremst, Anfragen aus nicht erlaubten Netzen (`admin_sources`) abgelehnt.

| Seite | Bedeutung |
|---|---|
| Status | Verbindung, Warteschlange, Lampen, Eingänge, Spindel; die einzige Aktion an der Maschine ist der **Stopp-Knopf** (jeder angemeldete Benutzer). Die Seite warnt, wenn der Stopp-Eingang betätigt ist und wenn der Spindelumrichter nicht antwortet. |
| Machine | Vier Karten: Verbindung, Steuerung, Lampen, Spindel. Pins, Port und Warteschlange gelten nach Neustart. |
| Network | Ethernet oder WLAN, DHCP oder feste Adresse, Hostname, Zugangspunkt, Ersatznetze. |
| Users | Benutzer und Rollen anlegen, ändern, löschen; eigenes Passwort ändern (8 bis 64 Zeichen). |
| Firmware | Die zwei Firmware-Slots; Abbild hochladen, aus dem GitHub-Release installieren, Slot wechseln oder kopieren. |
| Log | Das Protokoll des Knotens. |
| System | Neustart, Werksreset, periodischer Neustart, Zeitzone und NTP, Einstellungen exportieren und importieren (der Export enthält Geheimnisse: privat halten). |
| Help | Ein Hilfethema je Seite. |

**Manches verlangt das Passwort erneut.** Eine offene Sitzung allein genügt nicht, um: einen Benutzer anzulegen, irgendein Passwort zu ändern (auch das eigene), jemanden zum Administrator zu machen, den Knoten auf Werkseinstellungen zurückzusetzen oder Folgendes zu ändern: den Stopp-Eingang (`estop.*`), das, was ein Halt und ein Neustart senden (`stop.*`), die Pins und ihre Verdrahtung (`pinout.enabled`, `uart.*`, `lamps.*`, `spindle.*`, `rs485.*`, `vfd.*` außer `poll_ms`), die Grenzen der Verbindung für Stille, Abarbeiten und Token-Bremse (`idle_ms`, `max_drain_s`, `max_bad_hellos`, `brake_*`) oder das Einschalten von `link.allow_open`, `link.allow_plain_token`, `link.finish_on_loss` oder `update.allow_unsigned_upload`. Der Knoten verlangt das Passwort der angemeldeten Person und prüft es selbst (`password_again` im Inhalt der Anfrage; `current` beim Ändern des eigenen Passworts). Falsche Passwörter zählen für dieselbe Grenze wie bei der Anmeldung, und das Passwort wird nie gespeichert oder protokolliert. Es wird auch verlangt, um die Einstellungen zu exportieren (die Datei enthält die Geheimnisse; `POST /api/v1/config/export`), einen Benutzer zu löschen, das Zugriffstoken (`link.token`) oder eine Netzwerkeinstellung (`uplink`, `ip.*`, `ap.*`, `sta.*`, `node.id`, `node.hostname`, `web.*`, `link.port`) zu ändern. Das Anhalten der Maschine verlangt es nie. Alle anderen Einstellungen werden wie bisher gespeichert, ebenso das Entziehen eines Rechts. Es wird auch zum Einschalten von `update.server_enabled` und zum Ändern von `update.server_key` verlangt.

## Schnittstellen

Steuerverbindung: eine TCP-Verbindung, Port 5800, Rahmen `0xB5 | Typ | Länge | Nutzdaten | CRC-16`. Unverschlüsselt; das Token wird per HMAC nachgewiesen und nie gesendet, jeder Rahmen ist mit einem Zähler versiegelt. Nur ein Programm zugleich.

| Rahmen | Bedeutung |
|---|---|
| `0x0A HelloMac` | Anmeldung: HMAC-SHA256 der Nonce aus Challenge. |
| `0x0B Sealed` | Jeder weitere Rahmen, mit Zähler und Prüfmarke. |
| `0x02 Arm / 0x03 Disarm` | Bewegungen erlauben oder sperren; Disarm leert die Warteschlange. |
| `0x05 Write` | Bytes für die Steuerung, nur wenn scharf. |
| `0x06 Abort` | Warteschlange leeren, Treiber und Spindel aus, entschärfen. |
| `0x07 Ping` | Hält eine scharfe Sitzung am Leben. |
| `0x08 Spindle` | Drehzahl und Richtung, wahlweise am Ende der Warteschlange. |
| `0x09 StopOnHome` | Warteschlange verwerfen, wenn die HOME-Lampe der gewählten Achsen leuchtet. |
| `0x81-0x86` | Info, Status (alle 200 ms), Rx, Error, HomeSeen, Challenge. Einzelheiten in PROTOCOL.md. |

API der Oberfläche (angemeldeter Benutzer). Sie bewegt die Maschine nie; `machine/stop` hält sie nur an.

```text
GET  /api/v1/session status wifi/scan config machine machine/status machine/pins users log ota/progress ota/copy ota/check
POST /api/v1/setup login logout users config/export reboot factory-reset time machine/stop ota ota/signature ota/switch ota/copy ota/install ota/check
PUT  /api/v1/config machine account users/{name}
DELETE /api/v1/users/{name}
```

**Von EH3D-SERVER gesendetes Update** (ab Werk aus): `GET /api/v1/server-update` und `POST /api/v1/server-update/image`, ohne Anmeldung. Jede Anfrage trägt einen Nachweis mit dem Schlüssel dieses Knotens und einer einmal gültigen Nonce. Das Abbild wird nur mit der Signatur der Releases, für diese Platine und wenn neuer installiert, und bei scharfer Maschine abgelehnt. Im Modus `https` antworten diese zwei Routen nur über HTTPS: Den Knoten in EH3D-SERVER mit dem Schema `https` eintragen und den Fingerabdruck seines Zertifikats bestätigen. Nur auf einem Rechner getestet.

## Einstellungen

In der Oberfläche bearbeitet, im Flash gespeichert. Die Schlüssel liegen unter `machine.`.

| Schlüssel | Vorgabe | Bedeutung |
|---|---|---|
| `stop.drop_tx_fifo` | `off` | Ein Halt leert den Sende-FIFO vor `0xC0` (nicht auf Platine erprobt; verlangt das Passwort; gilt ab Neustart). |
| `stop.safe_state_on_restart` | `off` | `0xC0` beim Start des Knotens und vor einem Neustart (nicht auf Platine erprobt; verlangt das Passwort; gilt ab Neustart). |
| `link.port` | `5800` | TCP-Port der Steuerverbindung. |
| `link.token` | — | Zugriffstoken, nur schreibbar. |
| `link.allow_open` | `off` | Steuerung ohne Token zulassen (nur Werkbank). |
| `link.allow_plain_token` | `off` | Token auch im Klartext annehmen. |
| `link.idle_ms` | `3000` | So lange stumme scharfe Sitzung wird gestoppt. |
| `link.hello_timeout_ms` | `5000` | Verbindung ohne gültiges Hello wird geschlossen. |
| `link.max_bad_hellos` | `5` | Falsche Hellos bis zum Schließen (0: keine Grenze). |
| `link.queue_bytes` | `262144` | Bytes, die der Knoten halten kann. |
| `link.finish_on_loss` | `off` | Verschwindet das Programm, den eingereihten Auftrag beenden statt stoppen. |
| `link.max_drain_s` | `600` | Längste Zeit allein, s. |
| `uart.rs232_inverted` | `on` | Der Wandler invertiert die Steuerleitungen. |
| `lamps.active_low` | `on` | Leuchtende Lampe zieht den Pin auf Low. |
| `spindle.max_rpm` | `24000` | Drehzahl bei Vollsignal; 0: keine Spindel. |
| `spindle.reverse_delay_ms` | `3000` | Stillstandszeit vor Richtungswechsel. |
| `spindle.dir_single` | `off` | Eine Lauf- und eine Richtungsleitung. |
| `spindle.drive` | `analog` | `analog` oder `modbus` (Rahmen unbestätigt). |
| `estop.enabled` | `off` | Physischen Stoppeingang lesen. |
| `pinout.enabled` | `on (s3) / off (p4)` | Hauptschalter der Maschinenpins. |
| `selfcheck.enabled` | `on` | Selbstprüfung des Knotens. |
| `update.allow_unsigned_upload` | `off` | Unsigniertes hochgeladenes Abbild annehmen (nur Werkbank). |
| `update.server_enabled` | `off` | Ein von EH3D-SERVER gesendetes Update annehmen (Einschalten verlangt das Passwort). |
| `update.server_key` | - | Schlüssel, den EH3D-SERVER für diesen Knoten erzeugt hat, 64 Hex-Zeichen; nur schreibbar. |

## Sicherheit und Stoppverhalten

- Vor gültiger Anmeldung wird nichts angenommen, Bytes nur im scharfen Zustand.
- Eine stumme oder abgebrochene scharfe Sitzung (3 s) leert die Warteschlange, sendet `0xC0` (Treiber aus) und setzt die Spindel auf 0, außer `finish_on_loss` ist an.
- Bis zu 128 Bytes im Sende-FIFO (etwa 33 ms) gehen nach einem Stopp noch hinaus. Ist `stop.drop_tx_fifo` (oder die Build-Option `EH3D_STOP_DROPS_TX_FIFO`) an, werden sie verworfen.
- Mit `estop.enabled` stoppt ein Druck oder Drahtbruch Spindel, Warteschlange und Treiber und verhindert das Scharfschalten bis zum Loslassen. Vorgabe: aus.
- Die Spindel startet nur scharf, ist auf `max_rpm` begrenzt und wechselt nie im Lauf die Richtung. Keine Bremse.
- Das Spindel-Latch der Steuerung wird bei jedem Stopp nach dessen Nutzung gelöst; ein neu gestarteter Knoten kennt seinen Zustand nicht (an keiner Maschine bestätigt).
- Endschalter sieht der Knoten nur als Lampen; die Referenzfahrt beruht darauf, dass die Steuerung die Achse anhält.
- **Dies ist kein Sicherheitssystem.** Der Not-Halt zum Personenschutz muss die Maschine selbst abschalten, ohne Firmware.

## Fehlercodes

Fehlerrahmen (0x84) der Steuerverbindung:

| Code | Bedeutung |
|---|---|
| 1 | Nicht angemeldet. |
| 2 | Falsches Token. |
| 3 | Nicht scharf. |
| 4 | Warteschlange voll: auf Platz warten. |
| 5 | Fehlerhafter Rahmen. |
| 6 | Offene Steuerung abgelehnt. |
| 7 | Leerlaufzeit abgelaufen. |
| 8 | Kein Spindelausgang. |
| 9 | Spindel vor dem Umkehren anhalten. |
| 10 | Spindel zu kurz gestoppt zum Umkehren. |
| 11 | Der Knoten beendet seinen Auftrag. |
| 12 | Token im Klartext; den Nachweis senden. |
| 13 | Versiegelter Rahmen mit falscher Marke oder Zähler; Verbindung geschlossen. |
| 14 | Klartextrahmen in versiegelter Sitzung. |
| 15 | Not-Halt gedrückt. |
| 16 | Durch die Bremse für falsche Tokens gesperrt. |
| 17 | Ein Abbild wird installiert. |
| 18 | Jemand hat den Stopp-Knopf des Panels gedrückt: Die Maschine wurde gestoppt und entschärft. |

Codes der Selbstprüfung (in `selfcheck_codes`; das Urteil ist `ok`, `warn` oder `fail`):

| Code | Schwere | Bedeutung |
|---|---|---|
| `BND-N01` | warn | Netz nicht verfügbar. |
| `BND-S01` | warn | Kein Token, offene Steuerung aus: Steuerung verweigert. |
| `BND-S02` | warn | Offene Steuerung an: jeder im Netz kann fahren. |
| `BND-S03` | info | Beendet den Auftrag, wenn das Programm geht. |
| `BND-S04` | warn | Leerlaufzeit über der Grenze. |
| `BND-Q01` | warn | Warteschlange fast voll. |
| `BND-P01` | fail | Spindel über Höchstdrehzahl. |
| `BND-P02` | info | Kein Spindelausgang. |
| `BND-D01` | info | Beendet seinen Auftrag. |
| `BND-C01` | info | Maschinenpins aus. |
| `BND-C02` | warn | Rahmen des RS-485-Umrichters unbestätigt. |
| `BND-C03` | fail | Umrichter antwortet nicht: Stillstand unbekannt. |
| `BND-E01` | warn | Pins an, aber physischer Stoppeingang aus. |
| `BND-U01` | warn | Unsignierte Uploads werden angenommen (Werkbank-Einstellung). |

Ablehnungen der Web-Oberfläche:

| Code | Bedeutung |
|---|---|
| `403 outside_network` | Die Anfrage kommt aus einem nicht erlaubten Netz. |
| `403 forbidden` | Ihre Rolle darf das nicht. |
| `429 too_many_attempts` | Zu viele falsche Passwörter; `wait_s` Sekunden warten. |
| `403 password_again` | Diese Aktion verlangt das Passwort erneut. |
| `403 wrong_password` | Das erneut eingegebene Passwort ist falsch. |
| `invalid` | Eine Einstellung ist falsch; `problems` nennt jedes Feld. |
| `422 would_lock_out` | Die neue Liste erlaubter Netze würde Sie aussperren. |
| `409 not_newer` | Das Abbild ist nicht neuer als das laufende. |
| `wrong_firmware` | Das Abbild gehört zu einer anderen Platine oder nennt keine Platine (altes Abbild). |
| `409 machine_armed` | Ein Programm hält die Maschine scharf: Einstellungen werden nicht gespeichert, ein Neustart wartet. |

## Fehlersuche

| Symptom | Was prüfen oder tun |
|---|---|
| Einrichtungscode unbekannt. | USB-Konsole lesen; er erscheint alle 15 s. |
| Knoten nicht erreichbar. | Nach 90 s ohne Adresse öffnet er das Einrichtungsnetz erneut. Kabel oder WLAN prüfen. |
| Programm wird abgelehnt. | Token gesetzt? Anderes Programm verbunden? Siehe Fehlercode. |
| Einstellungen werden nicht gespeichert. | Zuerst das Programm entschärfen (409 `machine_armed`). |
| Die Steuerung ignoriert den Knoten. | Wandler, DTR und DCD, `rs232_inverted` und gerades Kabel prüfen. TXD in Ruhe muss am DB9 negativ sein. |
| Spindel startet nicht. | Scharf? `max_rpm` über 0? Versorgung des Wandlers, gemeinsame Masse, Umrichter auf externe Steuerung. |
| Neues Abbild kehrt von selbst zurück. | Bestätigt wird erst, wenn Oberfläche und Netz erreichbar sind; sonst geht der Bootloader zurück. |

## Grenzen

- Eine Maschine, eine Spindel, ein Programm zugleich.
- Verbindung und HTTP-Oberfläche sind für ein vertrauenswürdiges Werkstattnetz, nicht für das Internet.
- Endschalter nur als Lampen sichtbar.
- Die RS-485-Rahmen für den Huanyang HY02D223B stammen aus öffentlichen Beschreibungen und sind unbestätigt.
- Der Upload prüft Signatur und Version; eine von Hand falsch gesetzte Umrichterfrequenz kann eine 400-Hz-Spindel beschädigen.
- Auf dem ESP32-P4 gibt es kein WLAN.

## Nicht an Hardware erprobt

Alles, was Hardware braucht:

- Flashen, erste Einrichtung und Oberfläche auf einer Platine.
- Die Verbindung mit einer echten Steuerung und jede Achsbewegung.
- Lampen, Spindel (analog oder RS-485), Not-Halt-Eingang und Auftragsende bei Verbindungsverlust.
- Update von GitHub, Rückfall und das `p4-eth`-Abbild.

Vor der ersten Bewegung HARDWARE_CHECKLIST.md befolgen, ohne Werkzeug und mit der Hand am Netzschalter.
