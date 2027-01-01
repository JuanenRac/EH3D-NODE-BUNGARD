# EH3D-NODE-BUNGARD: guida al cablaggio e alla programmazione

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · **Italiano** · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Manuale utente](USER_MANUAL_ita.md)

> **Nulla di quanto descritto qui è stato provato su una scheda, un modulo o una macchina.** Tutto viene dal codice sorgente, dalle sue impostazioni e dai file pubblicati. Verificare ogni pin con lo schema della scheda e con un multimetro, togliere l'utensile e tenere una mano sull'interruttore generale. Niente di questo è un sistema di sicurezza.

*Traduzione non rivista da un madrelingua; fa fede la pagina inglese.*

Questo nodo prende il posto del PC sulla porta RS-232 dell'unità di controllo di una macchina Bungard CCD. Cablaggio completo: [WIRING.md](WIRING.md).

## 1. Cosa serve

- Una scheda ESP32-S3: **s3-eth** (Waveshare ESP32-S3-ETH, W5500, cavo) o **s3-wifi** (ESP32-S3-WROOM-1 N16R8, solo Wi-Fi). 16 MB di flash e PSRAM octal. Ogni immagine vale per una sola scheda.
- Un cavo USB dati e un computer con Python.
- Un convertitore RS-232 MAX3232 alimentato a 3,3 V e un cavo DB9 diritto (non null-modem).
- Per le spie cinque transistor NPN; per il mandrino un convertitore PWM a 0-10 V e due relè o optoisolatori.

## 2. Scheda e alimentazione

Alimentare la scheda via USB-C o dal pin 5 V; la scheda Ethernet accetta anche il PoE se ha la parte PoE. Mai PoE e 5 V insieme.

Nel codice esiste un profilo `p4-eth` (ESP32-P4); è sperimentale e non se ne pubblicano immagini. La scheda portante di [BOARD.md](BOARD.md) è un progetto su carta.

## 3. Cablaggio: ingressi e uscite

Il nodo è l'estremo DTE del cavo. **Un pin dell'ESP32 è a 3,3 V e l'RS-232 circa ±12 V: non collegarli mai direttamente.** Questi sono i pin di fabbrica delle schede S3; tutti si cambiano nel pannello (pagina Macchina).

| Pin DB9 | Segnale | GPIO | Attraverso il MAX3232 |
|---|---|---|---|
| 3 | TXD | 17 | T1IN → T1OUT |
| 4 | DTR | 15 | T2IN → T2OUT |
| 1 | DCD | 16 | R1OUT ← R1IN |
| 9 | RI | 21 | R2OUT ← R2IN |
| 5 | GND | GND | GND |

| Segnale | GPIO | Verso |
|---|---|---|
| HOME X / HOME Y / HOME Z | 1 / 2 / 7 | ingresso |
| ENABLE / TOOL | 8 / 38 | ingresso |
| PWM di velocità del mandrino | 4 | uscita |
| FWD / REV | 5 / 6 | uscita |

- I pin 7 e 8 del DB9 sono uniti nell'unità di controllo; 2 e 6 non si usano.
- Spie: anodo della spia → 10 kΩ → base di un NPN, emettitore a massa, collettore al pin. Una spia accesa porta il pin a livello basso. Non mettere il LED di un optoisolatore direttamente su una spia.
- Mandrino: PWM (2000 Hz) al convertitore 0-10 V, la sua uscita a VI e ACM dell'inverter. FWD e REV chiudono FOR e REV su DCM tramite relè o optoisolatore, mai direttamente; aggiungere una resistenza da 10 kΩ che tenga ciascuno spento mentre il chip si avvia.
- Unire le masse di nodo, convertitori e macchina. Senza mandrino impostare `spindle.max_rpm` a 0.
- Prima del primo avvio confrontare i parametri dell'inverter in [WIRING.md](WIRING.md) con il suo manuale: una frequenza errata può danneggiare il mandrino.

## 4. Arresto fisico

**L'ingresso di arresto è disattivato di fabbrica** (`machine.estop.enabled` spento e nessun pin scelto sulle schede S3). Finché non si attiva, il nodo non legge alcun pulsante e l'autodiagnosi segnala `BND-E01` se i pin macchina sono attivi. Per usarlo:

1. Cablare un contatto **normalmente chiuso (NC)** tra un GPIO libero e massa, tramite optoisolatore o ingresso protetto.
2. Nel pannello, pagina Macchina, attivare l'arresto di emergenza, scegliere il pin e lasciare spento *attivo basso*.
3. Salvare e riavviare. Premuto o filo tagliato = arresto. Rilasciare il pulsante e riarmare dal programma.

- Con un contatto normalmente aperto (NO) attivare `estop.active_low`; un filo tagliato allora **non** si rileva.
- Un filo in corto verso massa non si rileva.
- Il pulsante deve inoltre interrompere **da solo** inverter e unità di controllo, con un secondo contatto e senza microcontrollore. L'ingresso del nodo non è mai l'unico arresto.

## 5. Programmazione del firmware

I comandi seguenti usano il file `s3-eth`. Per la scheda Wi-Fi sostituire `s3-eth` con `s3-wifi`.

Scaricare `eh3d-node-bungard-0.2.2-s3-eth-complete.bin` e `eh3d-node-bungard-0.2.2-s3-eth-complete.bin.sha256` nella stessa cartella dall'[ultima release](https://github.com/JuanenRac/EH3D-NODE-BUNGARD/releases/latest) (0.2.2 al momento della stesura; usare i nomi più recenti).

Verificare il download in PowerShell. I due valori devono essere uguali; altrimenti non usare il file.

```powershell
(Get-FileHash .\eh3d-node-bungard-0.2.2-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-bungard-0.2.2-s3-eth-complete.bin.sha256
```

Installare esptool, collegare la scheda con un cavo USB dati e trovare la porta in Gestione dispositivi (`COM5` è un esempio). Se la porta non compare, tenere BOOT, premere RESET e rilasciare BOOT. `flash_id` deve rispondere prima di scrivere.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 flash_id
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 eh3d-node-bungard-0.2.2-s3-eth-complete.bin
```

Il file `-complete.bin` va scritto all'indirizzo `0x0` e **sovrascrive impostazioni e utenti salvati**. `-app.bin` serve solo alla pagina Firmware del pannello, con il nodo già in funzione.

I file `.sig` sono le firme che il firmware controlla nei propri aggiornamenti; la programmazione via cavo non le controlla, quindi verificare lo SHA-256.

### Immagini senza marca della scheda e recupero via cavo

Dalla versione successiva alla 0.2.0, il nodo rifiuta ogni immagine firmware che non indica la scheda (`wrong_firmware`): un file inviato dal pannello, una versione da GitHub, un'immagine inviata da EH3D-SERVER e l'avvio dell'altro slot. **Le immagini già pubblicate (fino alla 0.2.0) non hanno la marca e vengono rifiutate**, quindi un nodo con il nuovo firmware non può tornare a quelle dal pannello. Un nodo con un firmware precedente si aggiorna al nuovo come sempre.

Per rimettere un'immagine vecchia, o recuperare un nodo che non si può aggiornare via rete, usa il cavo: scrivi il `-complete.bin` della tua scheda con i comandi qui sopra (`write_flash 0x0`). Il cavo non controlla la marca. Sovrascrive impostazioni e utenti salvati, quindi esporta prima le impostazioni se il nodo risponde ancora. Non provato su una scheda.

## 6. Primo avvio

Il log e il codice di configurazione escono dalla **porta USB nativa** del chip (GPIO 19/20), a 115200 baud, in qualsiasi monitor seriale. Su una scheda con due prese USB usare quella nativa, non quella del ponte USB-seriale.

1. Aprire il monitor seriale e riavviare la scheda. Finché non c'è un utente, il codice viene stampato ogni 15 secondi.
2. Collegarsi alla rete Wi-Fi `EH3D-SETUP-xxxxxx`; la password è quel codice.
3. Aprire `http://192.168.4.1/`, inserire il codice e creare l'amministratore.
4. Scegliere l'accesso (cavo o la Wi-Fi a cui unirsi) e il nome del nodo.
5. Nella pagina Macchina impostare il token di accesso del collegamento di controllo (8-64 caratteri stampabili). Senza, il nodo rifiuta di essere comandato.

Tenere BOOT per 8 secondi entro i primi 30 secondi dall'accensione cancella impostazioni e utenti.

## 7. Come verificare

- Il log seriale mostra `EH3D-NODE-BUNGARD` e la versione; la pagina Firmware mostra la stessa.
- Prima di collegare la macchina: al DB9, TXD a riposo deve essere negativo.
- Pagina Stato: le spie HOME cambiano quando gli assi sono sui finecorsa.
- Con l'arresto attivo: premere il pulsante, poi staccare un suo filo; entrambi devono dare arresto e l'armamento deve essere rifiutato.
- Autotest in sola lettura da un computer, in una copia del repository:

```powershell
python tools/selftest.py --host NODE --token TOKEN --user admin --password PASS
```

Con `--active` il mandrino gira e gli arresti vengono cronometrati: solo senza utensile. Seguire [HARDWARE_CHECKLIST.md](HARDWARE_CHECKLIST.md); se un passo di arresto fallisce, non eseguire lavori.

## 8. Cosa non si sa

- Il pinout completo dell'unità di controllo in formato eurocard e della sua scheda di interfaccia, oltre ai segnali DB9 e agli anodi delle spie citati.
- Le trame RS-485 dell'inverter Huanyang HY02D223B: scritte da descrizioni pubbliche e non confermate. Lasciare `spindle.drive = analog`.
- Se quei pin sono liberi sul connettore della scheda e quanto può dare l'alimentazione 5 V della cassetta.
