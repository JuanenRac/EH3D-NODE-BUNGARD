# EH3D-NODE-BUNGARD: pilota di fabbricazione

[English](FABRICATION_PILOT.md) · [Español](FABRICATION_PILOT_spa.md) · [Deutsch](FABRICATION_PILOT_deu.md) · [Français](FABRICATION_PILOT_fra.md) · **Italiano** · [日本語](FABRICATION_PILOT_jpn.md) · [中文](FABRICATION_PILOT_zho.md) · [Português](FABRICATION_PILOT_por.md)

> **Nulla di tutto questo è stato provato su una scheda o su una macchina. Il lotto che torna è simulato.**

Un solo progetto `.eh3d` porta questo nodo dai sorgenti ai risultati di un lotto: i rami `code` (sorgenti della versione), `firmware` (le immagini compilate, i loro indirizzi e i comandi esptool), `assembly`, `test` (l'autotest e la lista di controllo hardware) e `product`.

## 1. Creare il pacchetto

Servono Python 3.12 o successivo, git, questo repository con le etichette di versione, la cartella di una versione compilata (`dist/release-0.2.0`) e il programma `eh3d-project` di [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON). Il pilota comprende solo la scheda `s3-eth`. Dalla radice del repository:

```powershell
py -3 -I tools\fabrication_pilot.py --project-tool C:\path\eh3d-project.exe --dist dist\release-0.2.0 --out ..\bungard-pilot
```

Lo script non compila, non programma e non invia nulla. La cartella di uscita deve essere vuota e fuori dal repository. Si ferma se un'immagine del pacchetto non è il file di `dist/` secondo il suo SHA-256.

| File | Che cos'è |
|---|---|
| `pilot.eh3d` | Il progetto del proprietario, con i risultati del lotto simulato importati |
| `factory.eh3d` | Pacchetto firmato del profilo `ems`: `firmware`, `assembly`, `test`, `product`; senza sorgenti |
| `return.eh3d` | Ciò che la fabbrica restituisce (simulato) |
| `PILOT_REPORT.txt` | SHA-256 delle immagini e ciò che è uscito e tornato |
| `keys/` | Chiavi di firma di prova, senza password |

Sono chiavi di prova usa e getta. Non usare mai le chiavi delle versioni e cancellare la cartella alla fine. Un ritorno senza la chiave della fabbrica viene rifiutato; lo script lo controlla.

## 2. Prova fisica (F-1), in sospeso

È la prova su una scheda vera. **Non** è stata fatta. Usare solo ciò che contiene il pacchetto, su un computer senza questo repository:

1. Controllare il pacchetto: `eh3d-project verify factory.eh3d --require-project-signature --pubkey owner.key.pub`.
2. Estrarre il firmware e il piano di prova: `eh3d-project extract-branch factory.eh3d firmware fw` e `eh3d-project extract-branch factory.eh3d test test`.
3. Prendere una scheda ESP32-S3-ETH nuova senza nulla di collegato. Seguire `fw/esptool_steps.txt`: trovare la porta, scrivere, verificare, premere RESET.
4. Aprire la console seriale USB (115200), creare l'amministratore con il codice di configurazione e impostare il token di accesso. La versione mostrata deve essere quella del pacchetto.
5. Eseguire l'autotest in sola lettura: `python test/selftest.py --host NODE --token TOKEN`.
6. Solo con il cablaggio dei passi di montaggio, senza utensile e con l'arresto di emergenza a portata di mano: eseguirlo con `--active` e seguire `test/HARDWARE_CHECKLIST.md`.
7. Scrivere il lotto: `lots/<lot>/lot.json`, `units.jsonl` e `issues.jsonl` con ciò che è successo davvero (codici di operatore e postazione, mai nomi), inserirlo in una copia del pacchetto con `fabrication create ... production`, esportarlo con `--profile return` e la propria chiave e importarlo con `import-results`.

## 3. Limiti

**Blocco noto:** con le immagini della versione 0.2.0 lo script si ferma al ramo `firmware`. `eh3d-project` risponde `the file holds a private key`, perché la libreria TLS dentro le immagini contiene i testi di intestazione PEM (non c'è alcuna chiave). Finché EH3D-COMMON non li distingue, non si può creare un pacchetto con le immagini vere. Il resto del percorso è stato eseguito con immagini inventate.

Le immagini sono quelle della versione indicata: le modifiche successive di `main` non sono nel pacchetto. Il passo `verify` dimostra solo che la flash contiene il file. Le firme delle immagini sono incluse, ma la programmazione via cavo non le controlla. Il cablaggio è descritto in [WIRING_AND_FLASHING_ita.md](WIRING_AND_FLASHING_ita.md).
