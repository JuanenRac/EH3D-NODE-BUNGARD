# EH3D-NODE-BUNGARD: Anleitung zum Verdrahten und Flashen

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · **Deutsch** · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Benutzerhandbuch](USER_MANUAL_deu.md)

> **Nichts, was hier beschrieben ist, wurde an einer Platine, einem Modul oder einer Maschine erprobt.** Alles stammt aus dem Quellcode, seinen Einstellungen und den veröffentlichten Dateien. Jeden Pin mit dem Schaltplan der Platine und einem Messgerät prüfen, das Werkzeug entfernen und eine Hand am Netzschalter halten. Nichts davon ist ein Sicherheitssystem.

*Ohne Prüfung durch Muttersprachler übersetzt; maßgeblich ist die englische Seite.*

Dieser Knoten ersetzt den PC am RS-232-Anschluss der Steuereinheit einer Bungard-CCD-Maschine. Alle Verdrahtungsdetails: [WIRING.md](WIRING.md).

## 1. Was benötigt wird

- Eine ESP32-S3-Platine: **s3-eth** (Waveshare ESP32-S3-ETH, W5500, Kabel) oder **s3-wifi** (ESP32-S3-WROOM-1 N16R8, nur WLAN). 16 MB Flash und Octal-PSRAM. Ein Image gilt nur für eine Platine.
- Ein USB-Datenkabel und ein Rechner mit Python.
- Ein mit 3,3 V versorgter RS-232-Wandler MAX3232 und ein 1:1-DB9-Kabel (kein Nullmodem).
- Für die Lampen fünf NPN-Transistoren; für die Spindel ein Wandler PWM zu 0-10 V und zwei Relais oder Optokoppler.

## 2. Platine und Versorgung

Die Platine über USB-C oder ihren 5-V-Pin versorgen; die Ethernet-Platine auch per PoE, wenn sie den PoE-Teil hat. Nie PoE und 5 V gleichzeitig.

Im Code gibt es ein Profil `p4-eth` (ESP32-P4); es ist experimentell und ohne veröffentlichtes Image. Die Trägerplatine in [BOARD.md](BOARD.md) ist ein Entwurf auf Papier.

## 3. Verdrahtung: Ein- und Ausgänge

Der Knoten ist das DTE-Ende des Kabels. **Ein ESP32-Pin führt 3,3 V, RS-232 etwa ±12 V: nie direkt verbinden.** Dies sind die Werkspins der S3-Platinen; alle sind in der Oberfläche änderbar (Seite Maschine).

| DB9-Pin | Signal | GPIO | Über den MAX3232 |
|---|---|---|---|
| 3 | TXD | 17 | T1IN → T1OUT |
| 4 | DTR | 15 | T2IN → T2OUT |
| 1 | DCD | 16 | R1OUT ← R1IN |
| 9 | RI | 21 | R2OUT ← R2IN |
| 5 | GND | GND | GND |

| Signal | GPIO | Richtung |
|---|---|---|
| HOME X / HOME Y / HOME Z | 1 / 2 / 7 | Eingang |
| ENABLE / TOOL | 8 / 38 | Eingang |
| PWM für Spindeldrehzahl | 4 | Ausgang |
| FWD / REV | 5 / 6 | Ausgang |

- Die DB9-Pins 7 und 8 sind in der Steuereinheit verbunden; 2 und 6 werden nicht benutzt.
- Lampen: Lampenanode → 10 kΩ → NPN-Basis, Emitter an Masse, Kollektor an den Pin. Eine leuchtende Lampe zieht den Pin auf Low. Keine Optokoppler-LED direkt über eine Lampe schalten.
- Spindel: PWM (2000 Hz) in den 0-10-V-Wandler, dessen Ausgang an VI und ACM des Umrichters. FWD und REV schalten FOR und REV über Relais oder Optokoppler gegen DCM, nie direkt; je ein 10-kΩ-Widerstand hält sie beim Chipstart aus.
- Massen von Knoten, Wandlern und Maschine verbinden. Ohne Spindel `spindle.max_rpm` auf 0 setzen.
- Vor dem ersten Start die Umrichterparameter aus [WIRING.md](WIRING.md) mit dessen Handbuch vergleichen: eine falsche Frequenz kann die Spindel beschädigen.

## 4. Physischer Stopp

**Der Stoppeingang ist ab Werk deaktiviert** (`machine.estop.enabled` aus, auf den S3-Platinen kein Pin gewählt). Bis zur Aktivierung liest der Knoten keinen Taster, und der Selbsttest meldet `BND-E01`, solange die Maschinenpins aktiv sind. Zur Nutzung:

1. Einen **Öffner (NC)** zwischen einen freien GPIO und Masse legen, über Optokoppler oder geschützten Eingang.
2. In der Oberfläche, Seite Maschine, den Not-Halt aktivieren, den Pin wählen und *Low-aktiv* ausgeschaltet lassen.
3. Speichern und neu starten. Gedrückt oder Drahtbruch = Stopp. Taster lösen und im Programm neu scharfschalten.

- Bei einem Schließer (NO) `estop.active_low` einschalten; ein Drahtbruch wird dann **nicht** erkannt.
- Ein Kurzschluss gegen Masse wird nicht erkannt.
- Der Taster muss zusätzlich Umrichter und Steuereinheit **selbst** abschalten, mit zweitem Kontakt und ohne Mikrocontroller. Der Eingang des Knotens ist nie der einzige Stopp.

## 5. Flashen

Die folgenden Befehle verwenden die `s3-eth`-Datei. Für die WLAN-Platine `s3-eth` durch `s3-wifi` ersetzen.

`eh3d-node-bungard-0.2.2-s3-eth-complete.bin` und `eh3d-node-bungard-0.2.2-s3-eth-complete.bin.sha256` aus dem [neuesten Release](https://github.com/JuanenRac/EH3D-NODE-BUNGARD/releases/latest) in einen Ordner laden (0.2.2 beim Schreiben; die neuesten Namen verwenden).

Den Download in PowerShell prüfen. Beide Werte müssen gleich sein, sonst die Datei nicht verwenden.

```powershell
(Get-FileHash .\eh3d-node-bungard-0.2.2-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-bungard-0.2.2-s3-eth-complete.bin.sha256
```

esptool installieren, die Platine mit einem USB-Datenkabel anschließen und den Port im Geräte-Manager suchen (`COM5` ist ein Beispiel). Erscheint der Port nicht: BOOT halten, RESET drücken, BOOT loslassen. `flash_id` muss antworten, bevor geschrieben wird.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 flash_id
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 eh3d-node-bungard-0.2.2-s3-eth-complete.bin
```

Die Datei `-complete.bin` kommt an die Adresse `0x0` und **überschreibt gespeicherte Einstellungen und Benutzer**. `-app.bin` ist nur für die Seite Firmware der Oberfläche, wenn der Knoten läuft.

Die `.sig`-Dateien sind die Signaturen, die die Firmware bei ihren eigenen Updates prüft; beim Flashen per Kabel werden sie nicht geprüft, also SHA-256 kontrollieren.

### Abbilder ohne Platinenmarke und Wiederherstellung per Kabel

Ab der Version nach 0.2.0 weist der Knoten jedes Firmware-Abbild zurück, das seine Platine nicht nennt (`wrong_firmware`): eine aus dem Panel gesendete Datei, eine Version von GitHub, ein von EH3D-SERVER gesendetes Abbild und den Start des anderen Slots. **Die bereits veröffentlichten Abbilder (bis 0.2.0) tragen keine Marke und werden abgelehnt**, ein Knoten mit der neuen Firmware kann also aus dem Panel nicht zu ihnen zurück. Ein Knoten mit älterer Firmware wird wie gewohnt auf die neue aktualisiert.

Um ein altes Abbild zurückzuspielen oder einen Knoten wiederherzustellen, der sich nicht über das Netz aktualisieren lässt, nimm das Kabel: Schreibe die `-complete.bin` deiner Platine mit den Befehlen oben (`write_flash 0x0`). Das Kabel prüft die Marke nicht. Gespeicherte Einstellungen und Benutzer werden überschrieben, exportiere die Einstellungen also vorher, falls der Knoten noch antwortet. Nicht an einer Platine erprobt.

## 6. Erster Start

Log und Einrichtungscode erscheinen am **nativen USB-Port** des Chips (GPIO 19/20), 115200 Baud, in jedem seriellen Monitor. Bei zwei USB-Buchsen die native verwenden, nicht die der USB-Seriell-Brücke.

1. Seriellen Monitor öffnen und die Platine zurücksetzen. Solange es keinen Benutzer gibt, wird der Code alle 15 Sekunden ausgegeben.
2. Mit dem WLAN `EH3D-SETUP-xxxxxx` verbinden; sein Passwort ist der Code.
3. `http://192.168.4.1/` öffnen, den Code eingeben und den Administrator anlegen.
4. Zugang (Kabel oder das zu nutzende WLAN) und Namen des Knotens wählen.
5. Auf der Seite Maschine das Zugriffstoken der Steuerverbindung setzen (8 bis 64 druckbare Zeichen). Ohne Token lässt sich der Knoten nicht steuern.

BOOT innerhalb der ersten 30 Sekunden nach dem Einschalten 8 Sekunden halten löscht Einstellungen und Benutzer.

## 7. Prüfen

- Das serielle Log zeigt `EH3D-NODE-BUNGARD` und die Version; die Seite Firmware zeigt dieselbe.
- Vor dem Anschluss der Maschine: am DB9 muss TXD in Ruhe negativ sein.
- Seite Status: die HOME-Lampen wechseln, wenn die Achsen auf den Endschaltern stehen.
- Mit aktivem Stopp: Taster drücken, dann einen Draht lösen; beides muss Stopp zeigen und das Scharfschalten verweigern.
- Nur lesender Selbsttest vom Rechner aus, in einer Kopie des Repositorys:

```powershell
python tools/selftest.py --host NODE --token TOKEN --user admin --password PASS
```

Mit `--active` dreht die Spindel und die Stopps werden gemessen: nur ohne Werkzeug. [HARDWARE_CHECKLIST.md](HARDWARE_CHECKLIST.md) befolgen; scheitert ein Stoppschritt, keine Aufträge ausführen.

## 8. Was nicht bekannt ist

- Die vollständige Belegung der Eurokarten-Steuereinheit und ihrer Schnittstellenkarte über die genannten DB9-Signale und Lampenanoden hinaus.
- Die RS-485-Telegramme des Umrichters Huanyang HY02D223B: nach öffentlichen Beschreibungen geschrieben und unbestätigt. `spindle.drive = analog` beibehalten.
- Ob diese Pins an der Stiftleiste der Platine frei sind und wie viel das 5-V-Netzteil des Gehäuses liefert.
