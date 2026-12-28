# EH3D-NODE-BUNGARD: Fertigungs-Pilot

[English](FABRICATION_PILOT.md) · [Español](FABRICATION_PILOT_spa.md) · **Deutsch** · [Français](FABRICATION_PILOT_fra.md) · [Italiano](FABRICATION_PILOT_ita.md) · [日本語](FABRICATION_PILOT_jpn.md) · [中文](FABRICATION_PILOT_zho.md) · [Português](FABRICATION_PILOT_por.md)

> **Nichts davon wurde auf einer Platine oder Maschine erprobt. Das zurückkommende Los ist simuliert.**

Ein einziges `.eh3d`-Projekt führt diesen Knoten von den Quellen bis zu den Ergebnissen eines Loses: die Zweige `code` (Quellen der Version), `firmware` (die gebauten Images, ihre Adressen und die esptool-Befehle), `assembly`, `test` (Selbsttest und Hardware-Checkliste) und `product`.

## 1. Das Paket erstellen

Benötigt werden Python 3.12 oder neuer, git, dieses Repository mit seinen Versions-Tags, der Ordner einer gebauten Version (`dist/release-0.2.0`) und das Programm `eh3d-project` aus [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON). Der Pilot enthält nur die Platine `s3-eth`. Im Wurzelverzeichnis des Repositorys:

```powershell
py -3 -I tools\fabrication_pilot.py --project-tool C:\path\eh3d-project.exe --dist dist\release-0.2.0 --out ..\bungard-pilot
```

Das Skript baut, flasht und sendet nichts. Der Ausgabeordner muss leer sein und außerhalb des Repositorys liegen. Es bricht ab, wenn ein Image des Pakets nach SHA-256 nicht die Datei aus `dist/` ist.

| Datei | Was es ist |
|---|---|
| `pilot.eh3d` | Das Projekt des Eigentümers mit den importierten Ergebnissen des simulierten Loses |
| `factory.eh3d` | Signiertes Paket des Profils `ems`: `firmware`, `assembly`, `test`, `product`; ohne Quellen |
| `return.eh3d` | Was die Fertigung zurückschickt (simuliert) |
| `PILOT_REPORT.txt` | SHA-256 der Images und was hinausging und zurückkam |
| `keys/` | Test-Signaturschlüssel ohne Passwort |

Die Schlüssel sind Wegwerf-Testschlüssel. Niemals die Schlüssel der Versionen verwenden und den Ordner danach löschen. Eine Rückgabe ohne den Schlüssel der Fertigung wird abgelehnt; das Skript prüft das.

## 2. Physischer Test (F-1), offen

Das ist der Test auf einer echten Platine. Er wurde **nicht** durchgeführt. Nur verwenden, was das Paket enthält, auf einem Rechner ohne dieses Repository:

1. Paket prüfen: `eh3d-project verify factory.eh3d --require-project-signature --pubkey owner.key.pub`.
2. Firmware und Testplan entnehmen: `eh3d-project extract-branch factory.eh3d firmware fw` und `eh3d-project extract-branch factory.eh3d test test`.
3. Eine neue ESP32-S3-ETH-Platine ohne Verdrahtung nehmen. `fw/esptool_steps.txt` befolgen: Port suchen, schreiben, prüfen, RESET drücken.
4. Die serielle USB-Konsole (115200) öffnen, den Administrator mit dem Einrichtungscode anlegen und das Zugriffstoken setzen. Die angezeigte Version muss die des Pakets sein.
5. Den nur lesenden Selbsttest ausführen: `python test/selftest.py --host NODE --token TOKEN`.
6. Nur mit der Verdrahtung der Montageschritte, ohne Werkzeug und mit Not-Halt in Reichweite: mit `--active` ausführen und `test/HARDWARE_CHECKLIST.md` befolgen.
7. Das Los schreiben: `lots/<lot>/lot.json`, `units.jsonl` und `issues.jsonl` mit dem, was wirklich geschah (Kürzel für Bediener und Station, nie Namen), mit `fabrication create ... production` in eine Kopie des Pakets legen, mit `--profile return` und eigenem Schlüssel exportieren und mit `import-results` importieren.

## 3. Grenzen

**Bekannte Sperre:** Mit den Images der Version 0.2.0 bricht das Skript beim Zweig `firmware` ab. `eh3d-project` meldet `the file holds a private key`, weil die TLS-Bibliothek in den Images die PEM-Kopfzeilentexte enthält (ein Schlüssel ist nicht darin). Solange EH3D-COMMON das nicht unterscheidet, lässt sich kein Paket mit den echten Images erstellen. Der übrige Ablauf wurde mit erfundenen Images ausgeführt.

Die Images sind die der angegebenen Version; spätere Änderungen auf `main` sind nicht im Paket. Der Schritt `verify` belegt nur, dass der Flash die Datei enthält. Die Signaturen der Images liegen bei, aber das Flashen per Kabel prüft sie nicht. Die Verdrahtung steht in [WIRING_AND_FLASHING_deu.md](WIRING_AND_FLASHING_deu.md).
