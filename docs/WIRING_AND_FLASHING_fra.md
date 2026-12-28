# EH3D-NODE-BUNGARD: guide de câblage et de flashage

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · **Français** · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Manuel d'utilisation](USER_MANUAL_fra.md)

> **Rien de ce qui est décrit ici n'a été essayé sur une carte, un module ou une machine.** Tout vient du code source, de ses réglages et des fichiers publiés. Vérifiez chaque broche avec le schéma de votre carte et un multimètre, retirez l'outil et gardez une main sur l'interrupteur général. Rien de cela n'est un système de sécurité.

*Traduction non relue par un locuteur natif ; la page anglaise fait référence.*

Ce nœud remplace le PC sur le port RS-232 de l'unité de commande d'une machine Bungard CCD. Détail complet du câblage : [WIRING.md](WIRING.md).

## 1. Ce qu'il faut

- Une carte ESP32-S3 : **s3-eth** (Waveshare ESP32-S3-ETH, W5500, câble) ou **s3-wifi** (ESP32-S3-WROOM-1 N16R8, Wi-Fi seul). 16 Mo de flash et PSRAM octale. Une image ne vaut que pour une carte.
- Un câble USB de données et un ordinateur avec Python.
- Un convertisseur RS-232 MAX3232 alimenté en 3,3 V et un câble DB9 droit (pas null-modem).
- Pour les voyants, cinq transistors NPN ; pour la broche, un convertisseur PWM vers 0-10 V et deux relais ou optocoupleurs.

## 2. Carte et alimentation

Alimentez la carte par USB-C ou sa broche 5 V ; la carte Ethernet accepte aussi le PoE si elle a la partie PoE. Jamais PoE et 5 V en même temps.

Le code comporte un profil `p4-eth` (ESP32-P4) ; il est expérimental et aucune image n'en est publiée. La carte porteuse de [BOARD.md](BOARD.md) est un projet sur papier.

## 3. Câblage : entrées et sorties

Le nœud est l'extrémité DTE du câble. **Une broche ESP32 est en 3,3 V et le RS-232 à environ ±12 V : ne les reliez jamais directement.** Voici les broches d'usine des cartes S3 ; toutes se modifient dans le panneau (page Machine).

| Broche DB9 | Signal | GPIO | À travers le MAX3232 |
|---|---|---|---|
| 3 | TXD | 17 | T1IN → T1OUT |
| 4 | DTR | 15 | T2IN → T2OUT |
| 1 | DCD | 16 | R1OUT ← R1IN |
| 9 | RI | 21 | R2OUT ← R2IN |
| 5 | GND | GND | GND |

| Signal | GPIO | Sens |
|---|---|---|
| HOME X / HOME Y / HOME Z | 1 / 2 / 7 | entrée |
| ENABLE / TOOL | 8 / 38 | entrée |
| PWM de vitesse de broche | 4 | sortie |
| FWD / REV | 5 / 6 | sortie |

- Les broches 7 et 8 du DB9 sont reliées dans l'unité de commande ; 2 et 6 ne servent pas.
- Voyants : anode du voyant → 10 kΩ → base d'un NPN, émetteur à la masse, collecteur à la broche. Un voyant allumé met la broche à l'état bas. Ne mettez pas la LED d'un optocoupleur directement aux bornes d'un voyant.
- Broche : PWM (2000 Hz) vers le convertisseur 0-10 V, sa sortie vers VI et ACM du variateur. FWD et REV ferment FOR et REV sur DCM par relais ou optocoupleur, jamais directement ; ajoutez une résistance de 10 kΩ qui maintient chacun coupé pendant le démarrage de la puce.
- Reliez les masses du nœud, des convertisseurs et de la machine. Sans broche, mettez `spindle.max_rpm` à 0.
- Avant le premier démarrage, comparez les paramètres du variateur de [WIRING.md](WIRING.md) avec son manuel : une fréquence fausse peut abîmer la broche.

## 4. Arrêt physique

**L'entrée d'arrêt est désactivée d'usine** (`machine.estop.enabled` coupé et aucune broche choisie sur les cartes S3). Tant qu'elle n'est pas activée, le nœud ne lit aucun bouton et l'autotest signale `BND-E01` lorsque les broches machine sont actives. Pour l'utiliser :

1. Câblez un contact **normalement fermé (NC)** entre un GPIO libre et la masse, via un optocoupleur ou une entrée protégée.
2. Dans le panneau, page Machine, activez l'arrêt d'urgence, choisissez la broche et laissez *actif à l'état bas* désactivé.
3. Enregistrez et redémarrez. Appui ou fil coupé = arrêt. Relâchez le bouton et réarmez depuis le programme.

- Avec un contact normalement ouvert (NO), activez `estop.active_low` ; un fil coupé n'est alors **pas** détecté.
- Un fil en court-circuit à la masse n'est pas détecté.
- Le bouton doit aussi couper **par lui-même** le variateur et l'unité de commande, avec un second contact et sans microcontrôleur. L'entrée du nœud n'est jamais le seul arrêt.

## 5. Flashage

Les commandes ci-dessous utilisent le fichier `s3-eth`. Pour la carte Wi-Fi, remplacez `s3-eth` par `s3-wifi`.

Téléchargez `eh3d-node-bungard-0.1.6-s3-eth-complete.bin` et `eh3d-node-bungard-0.1.6-s3-eth-complete.bin.sha256` dans un même dossier depuis la [dernière release](https://github.com/JuanenRac/EH3D-NODE-BUNGARD/releases/latest) (0.1.6 à la rédaction ; prenez les noms les plus récents).

Vérifiez le téléchargement dans PowerShell. Les deux valeurs doivent être égales ; sinon, n'utilisez pas le fichier.

```powershell
(Get-FileHash .\eh3d-node-bungard-0.1.6-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-bungard-0.1.6-s3-eth-complete.bin.sha256
```

Installez esptool, branchez la carte avec un câble USB de données et trouvez son port dans le Gestionnaire de périphériques (`COM5` est un exemple). Si le port n'apparaît pas, maintenez BOOT, appuyez sur RESET puis relâchez BOOT. `flash_id` doit répondre avant toute écriture.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 flash_id
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 eh3d-node-bungard-0.1.6-s3-eth-complete.bin
```

Le fichier `-complete.bin` s'écrit à l'adresse `0x0` et **écrase les réglages et utilisateurs enregistrés**. `-app.bin` sert uniquement à la page Firmware du panneau, une fois le nœud en marche.

Les fichiers `.sig` sont les signatures que le firmware vérifie dans ses propres mises à jour ; le flashage par câble ne les vérifie pas, contrôlez donc le SHA-256.

### Images sans marque de carte et récupération par câble

À partir de la version qui suit la 0.2.0, le nœud refuse toute image de firmware qui n'indique pas sa carte (`wrong_firmware`) : un fichier envoyé depuis le panneau, une version de GitHub, une image envoyée par EH3D-SERVER et le démarrage de l'autre emplacement. **Les images déjà publiées (jusqu'à la 0.2.0) n'ont pas de marque et sont refusées** : un nœud avec le nouveau firmware ne peut donc pas y revenir depuis le panneau. Un nœud avec un firmware plus ancien se met à jour vers le nouveau comme d'habitude.

Pour remettre une ancienne image, ou récupérer un nœud qui ne peut pas être mis à jour par le réseau, utilisez le câble : écrivez le `-complete.bin` de votre carte avec les commandes ci-dessus (`write_flash 0x0`). Le câble ne vérifie pas la marque. Les réglages et utilisateurs enregistrés sont écrasés : exportez d'abord les réglages si le nœud répond encore. Non essayé sur une carte.

## 6. Premier démarrage

Le journal et le code de configuration sortent sur le **port USB natif** de la puce (GPIO 19/20), à 115200 bauds, dans tout moniteur série. Sur une carte à deux prises USB, prenez la native, pas celle du pont USB-série.

1. Ouvrez le moniteur série et réinitialisez la carte. Tant qu'il n'y a pas d'utilisateur, le code est affiché toutes les 15 secondes.
2. Rejoignez le réseau Wi-Fi `EH3D-SETUP-xxxxxx` ; son mot de passe est ce code.
3. Ouvrez `http://192.168.4.1/`, saisissez le code et créez l'administrateur.
4. Choisissez l'accès (câble ou le Wi-Fi à rejoindre) et le nom du nœud.
5. Sur la page Machine, définissez le jeton d'accès de la liaison de commande (8 à 64 caractères imprimables). Sans lui, le nœud refuse d'être commandé.

Maintenir BOOT 8 secondes dans les 30 premières secondes après la mise sous tension efface réglages et utilisateurs.

## 7. Comment vérifier

- Le journal série affiche `EH3D-NODE-BUNGARD` et la version ; la page Firmware affiche la même.
- Avant de brancher la machine : au DB9, TXD au repos doit être négatif.
- Page État : les voyants HOME changent quand les axes sont sur leurs fins de course.
- Arrêt activé : appuyez sur le bouton, puis débranchez l'un de ses fils ; les deux doivent montrer un arrêt et l'armement doit être refusé.
- Autotest en lecture seule depuis un ordinateur, dans une copie du dépôt :

```powershell
python tools/selftest.py --host NODE --token TOKEN --user admin --password PASS
```

Avec `--active`, la broche tourne et les arrêts sont chronométrés : seulement sans outil. Suivez [HARDWARE_CHECKLIST.md](HARDWARE_CHECKLIST.md) ; si une étape d'arrêt échoue, ne lancez aucun travail.

## 8. Ce qui n'est pas connu

- Le brochage complet de l'unité de commande au format eurocarte et de sa carte d'interface, au-delà des signaux DB9 et des anodes de voyants cités.
- Les trames RS-485 du variateur Huanyang HY02D223B : écrites d'après des descriptions publiques et non confirmées. Gardez `spindle.drive = analog`.
- Si ces broches sont libres sur le connecteur de votre carte et ce que peut fournir l'alimentation 5 V du coffret.
