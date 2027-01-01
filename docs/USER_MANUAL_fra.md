# EH3D-NODE-BUNGARD: manuel d'utilisation

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · **Français** · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Guide de câblage et de flashage](WIRING_AND_FLASHING_fra.md)**

Firmware pour un ESP32-S3 qui remplace le PC sur le port RS-232 de l'unité de commande d'une perceuse-fraiseuse Bungard CCD. Un programme se connecte en TCP avec un jeton, arme la machine et envoie les octets d'un mouvement ; le nœud les met en file et les envoie au rythme de la ligne (38400 bauds 8N1). Il lit aussi les voyants, pilote une broche et sert un panneau web. Il ne planifie pas les mouvements et ne garde aucun travail propre.

État : les règles sont testées sur ordinateur et les images se construisent. **Jamais écrit ni exécuté sur une carte, ni relié à une machine.**

## Câblage

**Toutes les broches et liaisons ci-dessous sont celles que définit le code. Aucune n'a été vérifiée sur une carte réelle : les considérer comme non confirmées et les contrôler avec le schéma de la carte et un multimètre.**

Le nœud est l'extrémité DTE d'un câble DB9 droit (pas null-modem). **Une broche d'ESP32 est en 3,3 V et le RS-232 à environ ±12 V : ne jamais les relier directement.** Utiliser un convertisseur MAX3232 alimenté en 3,3 V. Les broches 7 et 8 sont reliées dans l'unité de commande ; 2 et 6 ne sont pas câblées.

| DB9 | Signal | GPIO |
|---|---|---|
| 3 | TXD | 17 |
| 4 | DTR | 15 |
| 1 | DCD | 16 |
| 9 | RI | 21 |
| 5 | GND | GND |

| Signal | GPIO | Signification |
|---|---|---|
| HOME X / Y / Z | 1 / 2 / 7 | Axe sur son fin de course. |
| ENABLE / TOOL | 8 / 38 | Machine active ; outil (jamais vu allumé). |
| Spindle PWM | 4 | PWM à 2000 Hz vers un convertisseur PWM vers 0-10 V. |
| Run FWD / REV | 5 / 6 | Marche avant et arrière, jamais les deux. |
| E-stop | — | Pas de broche par défaut sur les cartes S3 ; la choisir dans les réglages. |
| RS-485 TX/RX/DE | — | Seulement pour `spindle.drive = modbus` ; pas de broches par défaut sur les cartes S3. |

- Lire chaque voyant à travers un transistor (10 k vers la base d'un NPN, collecteur à la broche) : un voyant allumé met la broche à l'état bas. Ne pas mettre la LED d'un optocoupleur directement sur un voyant.
- Ne jamais relier une broche directement à l'entrée d'un variateur : transistor, optocoupleur ou relais, avec une résistance qui le maintient coupé pendant le reset. Masse commune avec le convertisseur et le variateur.
- Le bouton d'arrêt devrait avoir deux contacts : l'un coupe la marche de la broche et l'activation sans aucun microcontrôleur (une carte porteuse qui n'est qu'un dessin), l'autre arrive au nœud en boucle normalement fermée vers la masse sur une entrée protégée.
- Cartes : `s3-eth` (Waveshare ESP32-S3-ETH, W5500 sur GPIO 9-14), `s3-wifi` (ESP32-S3-WROOM-1 N16R8). `p4-eth` est expérimentale, a une autre table de broches et ses sorties machine restent coupées tant que `pinout.enabled` n'est pas activé.

## Première mise en service

1. Prendre l'image de la carte (`s3-eth` ou `s3-wifi`) dans la release ou la construire avec ESP-IDF 5.5.5. `-complete.bin` s'écrit à l'adresse 0 par câble ; `-app.bin` est celle qu'accepte le panneau. Aucune image n'a encore été écrite sur une carte.
2. Page Machine : définir le jeton d'accès de la liaison de commande (8 à 64 caractères imprimables). Sans lui le nœud refuse d'être commandé.
3. Un nœud sans utilisateur ouvre le réseau Wi-Fi `EH3D-SETUP-xxxxxx`. Son mot de passe est le code de configuration, affiché seulement sur la console USB (répété toutes les 15 s).
4. S'y connecter, ouvrir `http://192.168.4.1/`, saisir le code et créer l'administrateur.
5. Régler la liaison (câble ou Wi-Fi à rejoindre) et le nom du nœud.

Tenir BOOT 8 s dans les 30 premières secondes après la mise sous tension efface réglages et utilisateurs.

## Panneau web

HTTP sur le port 80 et HTTPS sur le 443 avec un certificat que le nœud fabrique lui-même (mode `http`, `both` ou `https` ; `both` par défaut). Huit langues. Rôles : administrateur (tout) et lecteur (lecture). Les mauvais mots de passe sont freinés et les requêtes de réseaux non autorisés (`admin_sources`) refusées.

| Page | Signification |
|---|---|
| Status | Liaison, file, voyants, lignes d'entrée, broche ; la seule action sur la machine est le **bouton d'arrêt** (toute personne connectée). La page avertit quand l'entrée d'arrêt est enfoncée et quand le variateur de la broche ne répond pas. |
| Machine | Quatre cartes : Liaison, Unité de commande, Voyants, Broche. Broches, port et file s'appliquent après redémarrage. |
| Network | Ethernet ou Wi-Fi, DHCP ou adresse fixe, nom d'hôte, point d'accès, réseaux de secours. |
| Users | Créer, modifier, supprimer utilisateurs et rôles ; changer son mot de passe (8 à 64 caractères). |
| Firmware | Les deux emplacements de firmware ; envoyer une image, installer depuis la release GitHub, changer ou copier un emplacement. |
| Log | Le journal du nœud. |
| System | Redémarrage, remise d'usine, redémarrage périodique, fuseau et NTP, export et import des réglages (l'export contient des secrets : à garder privé). |
| Help | Une rubrique d'aide par page. |

**Certaines actions redemandent le mot de passe.** Une session ouverte ne suffit pas pour : créer un utilisateur, changer un mot de passe (le sien aussi), nommer un administrateur, réinitialiser le nœud aux réglages d'usine ou modifier l'entrée d'arrêt (`estop.*`), ce qu'envoient un arrêt et un redémarrage (`stop.*`), les broches et leur câblage (`pinout.enabled`, `uart.*`, `lamps.*`, `spindle.*`, `rs485.*`, `vfd.*` sauf `poll_ms`), les limites de silence, de vidage et de frein des jetons de la liaison (`idle_ms`, `max_drain_s`, `max_bad_hellos`, `brake_*`), ou l'activation de `link.allow_open`, `link.allow_plain_token`, `link.finish_on_loss` ou `update.allow_unsigned_upload`. Le nœud demande le mot de passe de la personne connectée et le vérifie lui-même (`password_again` dans le corps de la requête ; `current` pour changer son propre mot de passe). Les mots de passe erronés comptent dans la même limite que la connexion, et le mot de passe n'est jamais enregistré ni journalisé. Il est aussi demandé pour exporter les réglages (le fichier contient les secrets ; `POST /api/v1/config/export`), supprimer un utilisateur, changer le jeton d'accès (`link.token`) et changer un réglage réseau (`uplink`, `ip.*`, `ap.*`, `sta.*`, `node.id`, `node.hostname`, `web.*`, `link.port`). L'arrêt de la machine ne le demande jamais. Les autres réglages sont enregistrés comme avant, de même que le retrait d'un droit. Il est aussi demandé pour activer `update.server_enabled` et pour changer `update.server_key`.

## Interfaces

Liaison de commande : une connexion TCP, port 5800, trames `0xB5 | type | longueur | données | CRC-16`. Non chiffrée ; le jeton est prouvé par HMAC et jamais envoyé, chaque trame est scellée avec un compteur. Un programme à la fois.

| Trame | Signification |
|---|---|
| `0x0A HelloMac` | Connexion : HMAC-SHA256 du nonce du Challenge. |
| `0x0B Sealed` | Toute trame suivante, avec compteur et étiquette. |
| `0x02 Arm / 0x03 Disarm` | Autoriser ou non les mouvements ; Disarm vide la file. |
| `0x05 Write` | Octets pour l'unité de commande, seulement armé. |
| `0x06 Abort` | Vide la file, coupe drivers et broche, désarme. |
| `0x07 Ping` | Maintient une session armée. |
| `0x08 Spindle` | Vitesse et sens, éventuellement en fin de file. |
| `0x09 StopOnHome` | Vider la file quand le voyant HOME des axes choisis s'allume. |
| `0x81-0x86` | Info, Status (toutes les 200 ms), Rx, Error, HomeSeen, Challenge. Détails dans PROTOCOL.md. |

API du panneau (utilisateur connecté). Elle ne déplace jamais la machine ; `machine/stop` ne fait que l'arrêter.

```text
GET  /api/v1/session status wifi/scan config machine machine/status machine/pins users log ota/progress ota/copy ota/check
POST /api/v1/setup login logout users config/export reboot factory-reset time machine/stop ota ota/signature ota/switch ota/copy ota/install ota/check
PUT  /api/v1/config machine account users/{name}
DELETE /api/v1/users/{name}
```

**Mise à jour envoyée par EH3D-SERVER** (désactivée d'usine) : `GET /api/v1/server-update` et `POST /api/v1/server-update/image`, sans connexion. Chaque requête porte une preuve faite avec la clé de ce nœud et un nonce à usage unique. L'image n'est installée qu'avec la signature des versions publiées, pour cette carte et plus récente, et elle est refusée tant que la machine est armée. En mode `https`, ces deux routes ne répondent qu'en HTTPS : enregistrez le nœud dans EH3D-SERVER avec le schéma `https` et confirmez l'empreinte de son certificat. Testé sur ordinateur uniquement.

## Réglages

Modifiés dans le panneau et gardés en flash. Les clés sont sous `machine.`.

| Clé | Défaut | Signification |
|---|---|---|
| `stop.drop_tx_fifo` | `off` | Un arrêt vide la FIFO d'émission avant `0xC0` (non essayé sur carte ; demande le mot de passe ; pris au redémarrage). |
| `stop.safe_state_on_restart` | `off` | `0xC0` au démarrage du nœud et avant son redémarrage (non essayé sur carte ; demande le mot de passe ; pris au redémarrage). |
| `link.port` | `5800` | Port TCP de la liaison. |
| `link.token` | — | Jeton d'accès, en écriture seule. |
| `link.allow_open` | `off` | Accepter la commande sans jeton (établi seulement). |
| `link.allow_plain_token` | `off` | Accepter aussi le jeton en clair. |
| `link.idle_ms` | `3000` | Une session armée muette aussi longtemps est arrêtée. |
| `link.hello_timeout_ms` | `5000` | Une connexion sans Hello valide est fermée. |
| `link.max_bad_hellos` | `5` | Hello faux avant fermeture (0 : sans limite). |
| `link.queue_bytes` | `262144` | Octets que le nœud peut garder. |
| `link.finish_on_loss` | `off` | Si le programme disparaît, finir le travail en file au lieu d'arrêter. |
| `link.max_drain_s` | `600` | Durée maximale seul, s. |
| `uart.rs232_inverted` | `on` | Le convertisseur inverse les lignes de contrôle. |
| `lamps.active_low` | `on` | Un voyant allumé met la broche à l'état bas. |
| `spindle.max_rpm` | `24000` | Vitesse au signal maximal ; 0 : pas de broche. |
| `spindle.reverse_delay_ms` | `3000` | Temps d'arrêt avant de changer de sens. |
| `spindle.dir_single` | `off` | Une ligne de marche et une de sens. |
| `spindle.drive` | `analog` | `analog` ou `modbus` (trames non confirmées). |
| `estop.enabled` | `off` | Lire l'entrée d'arrêt physique. |
| `pinout.enabled` | `on (s3) / off (p4)` | Interrupteur général des broches machine. |
| `selfcheck.enabled` | `on` | Auto-contrôle du nœud. |
| `update.allow_unsigned_upload` | `off` | Accepter une image envoyée non signée (établi seulement). |
| `update.server_enabled` | `off` | Accepter une mise à jour envoyée par EH3D-SERVER (le mot de passe est demandé pour l'activer). |
| `update.server_key` | - | Clé qu'EH3D-SERVER a créée pour ce nœud, 64 caractères hexadécimaux ; écriture seule. |

## Sécurité et comportement à l'arrêt

- Rien n'est accepté avant une connexion valide, et des octets seulement armé.
- Une session armée muette ou coupée (3 s) vide la file, envoie `0xC0` (drivers coupés) et met la broche à 0, sauf si `finish_on_loss` est actif.
- Jusqu'à 128 octets déjà dans la FIFO d'émission (environ 33 ms) partent encore après un arrêt. Avec `stop.drop_tx_fifo` (ou l'option de compilation `EH3D_STOP_DROPS_TX_FIFO`) activé, ils sont abandonnés.
- Avec `estop.enabled`, un appui ou un fil coupé arrête broche, file et drivers et interdit d'armer jusqu'au relâchement. Désactivé par défaut.
- La broche ne démarre qu'armée, est limitée à `max_rpm` et ne s'inverse jamais en tournant. Aucun frein.
- Le verrou de broche propre à l'unité de commande est relâché à chaque arrêt après usage ; un nœud redémarré ignore son état (non confirmé sur une machine).
- Le nœud ne voit les fins de course que comme voyants ; la prise d'origine repose sur l'arrêt de l'axe par l'unité de commande.
- **Ce n'est pas un système de sécurité.** L'arrêt qui protège les personnes doit couper la machine par lui-même, sans firmware.

## Codes d'erreur

Trame d'erreur (0x84) de la liaison de commande :

| Code | Signification |
|---|---|
| 1 | Non connecté. |
| 2 | Mauvais jeton. |
| 3 | Non armé. |
| 4 | File pleine : attendre. |
| 5 | Trame incorrecte. |
| 6 | Commande ouverte refusée. |
| 7 | Délai d'inactivité dépassé. |
| 8 | Pas de sortie broche. |
| 9 | Arrêter la broche avant d'inverser. |
| 10 | Broche arrêtée depuis trop peu pour inverser. |
| 11 | Le nœud finit son travail. |
| 12 | Jeton envoyé en clair ; envoyer la preuve. |
| 13 | Trame scellée à étiquette ou compteur faux ; connexion fermée. |
| 14 | Trame en clair dans une session scellée. |
| 15 | Arrêt d'urgence enfoncé. |
| 16 | Bloqué par le frein des mauvais jetons. |
| 17 | Une image est en cours d'installation. |
| 18 | Quelqu'un a appuyé sur le bouton d'arrêt du panneau : la machine a été arrêtée et désarmée. |

Codes d'auto-contrôle (dans `selfcheck_codes` ; le verdict est `ok`, `warn` ou `fail`) :

| Code | Gravité | Signification |
|---|---|---|
| `BND-N01` | warn | Réseau absent. |
| `BND-S01` | warn | Pas de jeton et commande ouverte coupée : commande refusée. |
| `BND-S02` | warn | Commande ouverte : quiconque sur le réseau peut piloter. |
| `BND-S03` | info | Finit le travail si le programme part. |
| `BND-S04` | warn | Délai d'inactivité au-delà de la limite. |
| `BND-Q01` | warn | File presque pleine. |
| `BND-P01` | fail | Broche au-dessus de la vitesse maximale. |
| `BND-P02` | info | Pas de sortie broche. |
| `BND-D01` | info | Finit le travail qu'il détient. |
| `BND-C01` | info | Broches machine coupées. |
| `BND-C02` | warn | Trames du variateur RS-485 non confirmées. |
| `BND-C03` | fail | Le variateur ne répond pas : arrêt non garanti. |
| `BND-E01` | warn | Broches actives mais entrée d'arrêt physique coupée. |
| `BND-U01` | warn | Envois non signés acceptés (réglage d'atelier). |

Refus du panneau web :

| Code | Signification |
|---|---|
| `403 outside_network` | La requête vient d'un réseau non autorisé. |
| `403 forbidden` | Votre rôle ne le permet pas. |
| `429 too_many_attempts` | Trop de mauvais mots de passe ; attendre `wait_s` secondes. |
| `403 password_again` | Cette action redemande le mot de passe. |
| `403 wrong_password` | Le mot de passe ressaisi est erroné. |
| `invalid` | Un réglage est faux ; `problems` nomme chaque champ. |
| `422 would_lock_out` | La nouvelle liste de réseaux autorisés vous exclurait. |
| `409 not_newer` | L'image n'est pas plus récente que celle en cours. |
| `wrong_firmware` | L'image est pour une autre carte, ou n'indique pas sa carte (ancienne image). |
| `409 machine_armed` | Un programme tient la machine armée : les réglages ne sont pas enregistrés et le redémarrage attend. |

## Dépannage

| Symptôme | Que vérifier ou faire |
|---|---|
| Code de configuration inconnu. | Lire la console USB ; il est affiché toutes les 15 s. |
| Nœud injoignable. | Après 90 s sans adresse il rouvre le réseau de configuration. Vérifier câble ou Wi-Fi. |
| Le programme est refusé. | Jeton défini ? Autre programme connecté ? Voir le code d'erreur. |
| Les réglages ne s'enregistrent pas. | Désarmer d'abord le programme (409 `machine_armed`). |
| L'unité de commande ignore le nœud. | Vérifier convertisseur, DTR et DCD, `rs232_inverted` et câble droit. TXD au repos doit être négatif sur le DB9. |
| La broche ne démarre pas. | Armé ? `max_rpm` > 0 ? Alimentation du convertisseur, masse commune, variateur en commande externe. |
| Une nouvelle image revient en arrière. | Elle n'est confirmée que si panneau et réseau sont joignables ; sinon le chargeur revient. |

## Limites

- Une machine, une broche, un programme à la fois.
- La liaison et le panneau HTTP sont pour un réseau d'atelier de confiance, pas Internet.
- Fins de course visibles seulement comme voyants.
- Les trames RS-485 du Huanyang HY02D223B viennent de descriptions publiques et ne sont pas confirmées.
- L'envoi vérifie signature et version ; une fréquence mal réglée à la main peut abîmer une broche 400 Hz.
- Pas de Wi-Fi sur l'ESP32-P4.

## Pas essayé sur du matériel

Tout ce qui demande du matériel :

- Flashage, première mise en service et panneau sur une carte.
- La liaison avec une vraie unité de commande et tout mouvement d'axe.
- Voyants, broche (analogique ou RS-485), entrée d'arrêt et fin de travail après perte.
- Mise à jour depuis GitHub, retour arrière et image `p4-eth`.

Avant le premier mouvement, suivre HARDWARE_CHECKLIST.md, sans outil et une main près de l'interrupteur.
