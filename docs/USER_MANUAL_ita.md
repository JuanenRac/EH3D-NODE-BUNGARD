# EH3D-NODE-BUNGARD: manuale utente

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · **Italiano** · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Guida al cablaggio e alla programmazione](WIRING_AND_FLASHING_ita.md)**

Firmware per un ESP32-S3 che prende il posto del PC sulla porta RS-232 dell'unità di controllo di un trapano-fresatrice Bungard CCD. Un programma si collega via TCP con un token, arma la macchina e invia i byte di un movimento; il nodo li accoda e li invia al ritmo della linea (38400 baud 8N1). Legge anche le spie, comanda un mandrino e offre un pannello web. Non pianifica movimenti e non conserva lavori propri.

Stato: le regole sono provate al computer e le immagini si compilano. **Mai scritto o eseguito su una scheda, né collegato a una macchina.**

## Cablaggio

**Tutti i pin e i collegamenti seguenti sono quelli definiti dal codice. Nessuno è stato verificato su una scheda reale: considerarli non confermati e controllarli con lo schema della scheda e un multimetro.**

Il nodo è l'estremo DTE di un cavo DB9 diritto (non null-modem). **Un pin dell'ESP32 è a 3,3 V e l'RS-232 circa ±12 V: non collegarli mai direttamente.** Usare un convertitore MAX3232 alimentato a 3,3 V. I pin 7 e 8 sono uniti nell'unità di controllo; 2 e 6 non si cablano.

| DB9 | Segnale | GPIO |
|---|---|---|
| 3 | TXD | 17 |
| 4 | DTR | 15 |
| 1 | DCD | 16 |
| 9 | RI | 21 |
| 5 | GND | GND |

| Segnale | GPIO | Significato |
|---|---|---|
| HOME X / Y / Z | 1 / 2 / 7 | Asse sul finecorsa. |
| ENABLE / TOOL | 8 / 38 | Macchina attiva; utensile (mai vista accesa). |
| Spindle PWM | 4 | PWM a 2000 Hz verso un convertitore PWM-0-10 V. |
| Run FWD / REV | 5 / 6 | Marcia avanti e indietro, mai insieme. |
| E-stop | — | Nessun pin predefinito sulle schede S3; sceglierlo nelle impostazioni. |
| RS-485 TX/RX/DE | — | Solo per `spindle.drive = modbus`; nessun pin predefinito sulle schede S3. |

- Leggere ogni spia tramite un transistor (10 k alla base di un NPN, collettore al pin): una spia accesa porta basso il pin. Non mettere il LED di un optoisolatore direttamente sulla spia.
- Mai collegare un pin direttamente all'ingresso dell'inverter: transistor, optoisolatore o relè, con una resistenza che lo tenga spento durante il reset. Massa comune con convertitore e inverter.
- Il pulsante di arresto dovrebbe avere due contatti: uno interrompe marcia mandrino e abilitazione senza microcontrollore (una scheda portante che è solo un progetto), l'altro va al nodo come anello normalmente chiuso verso massa su ingresso protetto.
- Schede: `s3-eth` (Waveshare ESP32-S3-ETH, W5500 su GPIO 9-14), `s3-wifi` (ESP32-S3-WROOM-1 N16R8). `p4-eth` è sperimentale, ha un'altra tabella di pin e le uscite macchina restano spente finché non si attiva `pinout.enabled`.

## Prima configurazione

1. Prendere l'immagine della scheda (`s3-eth` o `s3-wifi`) dalla release o compilarla con ESP-IDF 5.5.5. `-complete.bin` si scrive all'indirizzo 0 via cavo; `-app.bin` è quella accettata dal pannello. Nessuna immagine è ancora stata scritta su una scheda.
2. Nella pagina Macchina impostare il token del collegamento di controllo (da 8 a 64 caratteri stampabili). Senza di esso il nodo rifiuta di essere comandato.
3. Un nodo senza utenti apre la rete Wi-Fi `EH3D-SETUP-xxxxxx`. La sua password è il codice di configurazione, mostrato solo sulla console USB (ripetuto ogni 15 s).
4. Collegarsi, aprire `http://192.168.4.1/`, inserire il codice e creare l'amministratore.
5. Impostare il collegamento (cavo o Wi-Fi a cui unirsi) e il nome del nodo.

Tenere premuto BOOT per 8 s entro i primi 30 s dall'accensione cancella impostazioni e utenti.

## Pannello web

HTTP sulla porta 80 e HTTPS sulla 443 con un certificato generato dal nodo (modo `http`, `both` o `https`; predefinito `both`). Otto lingue. Ruoli: amministratore (tutto) e lettore (solo lettura). Le password errate vengono rallentate e le richieste da reti non consentite (`admin_sources`) rifiutate.

| Pagina | Significato |
|---|---|
| Status | Collegamento, coda, spie, linee di ingresso, mandrino; l'unica azione sulla macchina è il **pulsante di arresto** (chiunque abbia effettuato l'accesso). La pagina avvisa quando l'ingresso di arresto è premuto e quando l'inverter del mandrino non risponde. |
| Machine | Quattro schede: Collegamento, Unità di controllo, Spie, Mandrino. Pin, porta e coda valgono dopo il riavvio. |
| Network | Ethernet o Wi-Fi, DHCP o indirizzo fisso, nome host, punto di accesso, reti di riserva. |
| Users | Creare, modificare ed eliminare utenti e ruoli; cambiare la propria password (da 8 a 64 caratteri). |
| Firmware | I due slot del firmware; caricare un'immagine, installare dalla release di GitHub, cambiare o copiare slot. |
| Log | Il registro del nodo. |
| System | Riavvio, ripristino di fabbrica, riavvio periodico, fuso orario e NTP, esportazione e importazione delle impostazioni (l'esportazione contiene segreti: tenerla privata). |
| Help | Un argomento di aiuto per ogni pagina. |

**Alcune azioni richiedono di nuovo la password.** La sola sessione aperta non basta per: creare un utente, cambiare qualsiasi password (anche la propria), rendere qualcuno amministratore, ripristinare il nodo alle impostazioni di fabbrica o modificare l'ingresso di arresto (`estop.*`), ciò che inviano un arresto e un riavvio (`stop.*`), i pin e il loro cablaggio (`pinout.enabled`, `uart.*`, `lamps.*`, `spindle.*`, `rs485.*`, `vfd.*` tranne `poll_ms`), i limiti del collegamento per silenzio, svuotamento e freno dei token (`idle_ms`, `max_drain_s`, `max_bad_hellos`, `brake_*`), o l'attivazione di `link.allow_open`, `link.allow_plain_token`, `link.finish_on_loss` o `update.allow_unsigned_upload`. Il nodo chiede la password della persona che ha effettuato l'accesso e la verifica da sé (`password_again` nel corpo della richiesta; `current` quando si cambia la propria password). Le password errate contano nello stesso limite dell'accesso, e la password non viene mai salvata né registrata. Viene richiesta anche per esportare le impostazioni (il file contiene i segreti; `POST /api/v1/config/export`), eliminare un utente, cambiare il token di accesso (`link.token`) e cambiare un'impostazione di rete (`uplink`, `ip.*`, `ap.*`, `sta.*`, `node.id`, `node.hostname`, `web.*`, `link.port`). L'arresto della macchina non la richiede mai. Le altre impostazioni si salvano come prima, così come togliere un diritto. È richiesta anche per attivare `update.server_enabled` e per cambiare `update.server_key`.

## Interfacce

Collegamento di controllo: una connessione TCP, porta 5800, trame `0xB5 | tipo | lunghezza | dati | CRC-16`. Non cifrato; il token si dimostra con HMAC e non viene mai inviato, ogni trama è sigillata con un contatore. Un programma alla volta.

| Trama | Significato |
|---|---|
| `0x0A HelloMac` | Accesso: HMAC-SHA256 del nonce del Challenge. |
| `0x0B Sealed` | Ogni trama successiva, con contatore ed etichetta. |
| `0x02 Arm / 0x03 Disarm` | Consentire o no i movimenti; Disarm svuota la coda. |
| `0x05 Write` | Byte per l'unità di controllo, solo armato. |
| `0x06 Abort` | Svuota la coda, spegne driver e mandrino, disarma. |
| `0x07 Ping` | Mantiene viva una sessione armata. |
| `0x08 Spindle` | Velocità e verso, anche in fondo alla coda. |
| `0x09 StopOnHome` | Scartare la coda quando si accende la spia HOME degli assi scelti. |
| `0x81-0x86` | Info, Status (ogni 200 ms), Rx, Error, HomeSeen, Challenge. Dettagli in PROTOCOL.md. |

API del pannello (utente autenticato). Non muove mai la macchina; `machine/stop` la ferma soltanto.

```text
GET  /api/v1/session status wifi/scan config machine machine/status machine/pins users log ota/progress ota/copy ota/check
POST /api/v1/setup login logout users config/export reboot factory-reset time machine/stop ota ota/signature ota/switch ota/copy ota/install ota/check
PUT  /api/v1/config machine account users/{name}
DELETE /api/v1/users/{name}
```

**Aggiornamento inviato da EH3D-SERVER** (disattivato di fabbrica): `GET /api/v1/server-update` e `POST /api/v1/server-update/image`, senza accesso. Ogni richiesta porta una prova fatta con la chiave di questo nodo e un nonce monouso. L'immagine viene installata solo con la firma delle release, per questa scheda e più nuova, e viene rifiutata con la macchina armata. Nel modo `https` queste due rotte rispondono solo in HTTPS: registra il nodo in EH3D-SERVER con lo schema `https` e conferma l'impronta del suo certificato. Provato solo su un computer.

## Impostazioni

Si modificano nel pannello e restano in flash. Le chiavi sono sotto `machine.`.

| Chiave | Predefinito | Significato |
|---|---|---|
| `stop.drop_tx_fifo` | `off` | Un arresto svuota la FIFO di trasmissione prima di `0xC0` (non provato su scheda; richiede la password; applicato al riavvio). |
| `stop.safe_state_on_restart` | `off` | `0xC0` all'avvio del nodo e prima del riavvio (non provato su scheda; richiede la password; applicato al riavvio). |
| `link.port` | `5800` | Porta TCP del collegamento. |
| `link.token` | — | Token di accesso, sola scrittura. |
| `link.allow_open` | `off` | Accettare il controllo senza token (solo banco). |
| `link.allow_plain_token` | `off` | Accettare anche il token in chiaro. |
| `link.idle_ms` | `3000` | Una sessione armata muta così a lungo viene fermata. |
| `link.hello_timeout_ms` | `5000` | Si chiude una connessione senza Hello valido. |
| `link.max_bad_hellos` | `5` | Hello errati prima di chiudere (0: senza limite). |
| `link.queue_bytes` | `262144` | Byte che il nodo può trattenere. |
| `link.finish_on_loss` | `off` | Se il programma sparisce, finire il lavoro in coda invece di fermarsi. |
| `link.max_drain_s` | `600` | Tempo massimo da solo, s. |
| `uart.rs232_inverted` | `on` | Il convertitore inverte le linee di controllo. |
| `lamps.active_low` | `on` | Una spia accesa porta basso il pin. |
| `spindle.max_rpm` | `24000` | Velocità a segnale pieno; 0: nessun mandrino. |
| `spindle.reverse_delay_ms` | `3000` | Tempo fermo prima di invertire. |
| `spindle.dir_single` | `off` | Una linea di marcia e una di verso. |
| `spindle.drive` | `analog` | `analog` o `modbus` (trame non confermate). |
| `estop.enabled` | `off` | Leggere l'ingresso di arresto fisico. |
| `pinout.enabled` | `on (s3) / off (p4)` | Interruttore generale dei pin macchina. |
| `selfcheck.enabled` | `on` | Autodiagnosi del nodo. |
| `update.allow_unsigned_upload` | `off` | Accettare un'immagine caricata senza firma (solo banco). |
| `update.server_enabled` | `off` | Accettare un aggiornamento inviato da EH3D-SERVER (chiede la password per attivarlo). |
| `update.server_key` | - | Chiave che EH3D-SERVER ha creato per questo nodo, 64 caratteri esadecimali; sola scrittura. |

## Sicurezza e comportamento all'arresto

- Nulla è accettato prima di un accesso valido, e byte solo da armato.
- Una sessione armata muta o caduta (3 s) svuota la coda, invia `0xC0` (driver spenti) e porta il mandrino a 0, salvo `finish_on_loss`.
- Fino a 128 byte già nella FIFO di trasmissione (circa 33 ms) escono ancora dopo un arresto. Con `stop.drop_tx_fifo` (o l'opzione di compilazione `EH3D_STOP_DROPS_TX_FIFO`) attivo, vengono scartati.
- Con `estop.enabled`, una pressione o un filo rotto ferma mandrino, coda e driver e impedisce di armare fino al rilascio. Disattivato di fabbrica.
- Il mandrino parte solo da armato, è limitato a `max_rpm` e non inverte mai in rotazione. Nessun freno.
- Il latch del mandrino proprio dell'unità di controllo viene rilasciato a ogni arresto dopo l'uso; un nodo riavviato non ne conosce lo stato (non confermato su una macchina).
- Il nodo vede i finecorsa solo come spie; l'azzeramento conta sull'unità di controllo che ferma l'asse.
- **Non è un sistema di sicurezza.** L'arresto che protegge le persone deve togliere potenza da sé, senza firmware.

## Codici di errore

Trama di errore (0x84) del collegamento:

| Codice | Significato |
|---|---|
| 1 | Accesso non eseguito. |
| 2 | Token errato. |
| 3 | Non armato. |
| 4 | Coda piena: attendere. |
| 5 | Trama errata. |
| 6 | Controllo aperto rifiutato. |
| 7 | Tempo di inattività scaduto. |
| 8 | Nessuna uscita mandrino. |
| 9 | Fermare il mandrino prima di invertire. |
| 10 | Mandrino fermo da troppo poco per invertire. |
| 11 | Il nodo sta finendo il lavoro. |
| 12 | Token inviato in chiaro; inviare la prova. |
| 13 | Trama sigillata con etichetta o contatore errati; connessione chiusa. |
| 14 | Trama in chiaro in sessione sigillata. |
| 15 | Arresto di emergenza premuto. |
| 16 | Bloccato dal freno sui token errati. |
| 17 | Si sta installando un'immagine. |
| 18 | Qualcuno ha premuto il pulsante di arresto del pannello: la macchina è stata fermata e disarmata. |

Codici di autodiagnosi (in `selfcheck_codes`; il verdetto è `ok`, `warn` o `fail`):

| Codice | Gravità | Significato |
|---|---|---|
| `BND-N01` | warn | Rete non attiva. |
| `BND-S01` | warn | Nessun token e controllo aperto spento: controllo rifiutato. |
| `BND-S02` | warn | Controllo aperto: chiunque in rete può muovere. |
| `BND-S03` | info | Finisce il lavoro se il programma se ne va. |
| `BND-S04` | warn | Inattività oltre il limite. |
| `BND-Q01` | warn | Coda quasi piena. |
| `BND-P01` | fail | Mandrino oltre la velocità massima. |
| `BND-P02` | info | Nessuna uscita mandrino. |
| `BND-D01` | info | Sta finendo il lavoro che ha. |
| `BND-C01` | info | Pin macchina spenti. |
| `BND-C02` | warn | Trame dell'inverter RS-485 non confermate. |
| `BND-C03` | fail | L'inverter non risponde: non è certo che sia fermo. |
| `BND-E01` | warn | Pin attivi ma ingresso di arresto fisico spento. |
| `BND-U01` | warn | Caricamenti senza firma accettati (impostazione da banco). |

Rifiuti del pannello web:

| Codice | Significato |
|---|---|
| `403 outside_network` | La richiesta viene da una rete non consentita. |
| `403 forbidden` | Il ruolo non lo permette. |
| `429 too_many_attempts` | Troppe password errate; attendere `wait_s` secondi. |
| `403 password_again` | Questa azione richiede di nuovo la password. |
| `403 wrong_password` | La password reinserita è errata. |
| `invalid` | Un'impostazione è errata; `problems` indica ogni campo. |
| `422 would_lock_out` | Il nuovo elenco di reti consentite vi escluderebbe. |
| `409 not_newer` | L'immagine non è più recente di quella in esecuzione. |
| `wrong_firmware` | L'immagine è per un'altra scheda, o non indica la scheda (immagine vecchia). |
| `409 machine_armed` | Un programma tiene armata la macchina: le impostazioni non si salvano e il riavvio attende. |

## Risoluzione dei problemi

| Sintomo | Cosa controllare o fare |
|---|---|
| Codice di configurazione sconosciuto. | Leggere la console USB; compare ogni 15 s. |
| Nodo irraggiungibile. | Dopo 90 s senza indirizzo riapre la rete di configurazione. Controllare cavo o Wi-Fi. |
| Il programma è rifiutato. | Token impostato? Altro programma collegato? Vedere il codice. |
| Le impostazioni non si salvano. | Disarmare prima il programma (409 `machine_armed`). |
| L'unità di controllo ignora il nodo. | Controllare convertitore, DTR e DCD, `rs232_inverted` e cavo diritto. TXD a riposo deve essere negativo sul DB9. |
| Il mandrino non parte. | Armato? `max_rpm` > 0? Alimentazione del convertitore, massa comune, inverter in comando esterno. |
| Una nuova immagine torna indietro da sola. | Si conferma solo con pannello e rete raggiungibili; altrimenti il bootloader torna indietro. |

## Limiti

- Una macchina, un mandrino, un programma alla volta.
- Collegamento e pannello HTTP per una rete di officina fidata, non per Internet.
- Finecorsa visibili solo come spie.
- Le trame RS-485 del Huanyang HY02D223B vengono da descrizioni pubbliche e non sono confermate.
- Il caricamento controlla firma e versione; una frequenza errata impostata a mano può danneggiare un mandrino a 400 Hz.
- Sull'ESP32-P4 non c'è Wi-Fi.

## Non provato su hardware

Tutto ciò che richiede hardware:

- Scrittura, prima configurazione e pannello su una scheda.
- Il collegamento con una vera unità di controllo e ogni movimento di asse.
- Spie, mandrino (analogico o RS-485), ingresso di arresto e fine lavoro alla perdita.
- Aggiornamento da GitHub, ritorno alla versione precedente e immagine `p4-eth`.

Prima del primo movimento seguire HARDWARE_CHECKLIST.md, senza utensile e con una mano vicino all'interruttore.
