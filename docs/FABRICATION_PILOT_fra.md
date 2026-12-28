# EH3D-NODE-BUNGARD: pilote de fabrication

[English](FABRICATION_PILOT.md) · [Español](FABRICATION_PILOT_spa.md) · [Deutsch](FABRICATION_PILOT_deu.md) · **Français** · [Italiano](FABRICATION_PILOT_ita.md) · [日本語](FABRICATION_PILOT_jpn.md) · [中文](FABRICATION_PILOT_zho.md) · [Português](FABRICATION_PILOT_por.md)

> **Rien de ceci n'a été essayé sur une carte ni sur une machine. Le lot qui revient est simulé.**

Un seul projet `.eh3d` mène ce nœud de ses sources aux résultats d'un lot : les branches `code` (sources de la version), `firmware` (les images compilées, leurs adresses et les commandes esptool), `assembly`, `test` (l'autotest et la liste de contrôle matérielle) et `product`.

## 1. Créer le paquet

Il faut Python 3.12 ou plus récent, git, ce dépôt avec ses étiquettes de version, le dossier d'une version compilée (`dist/release-0.2.0`) et le programme `eh3d-project` de [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON). Le pilote ne contient que la carte `s3-eth`. Depuis la racine du dépôt :

```powershell
py -3 -I tools\fabrication_pilot.py --project-tool C:\path\eh3d-project.exe --dist dist\release-0.2.0 --out ..\bungard-pilot
```

Le script ne compile, ne programme et n'envoie rien. Le dossier de sortie doit être vide et hors du dépôt. Il s'arrête si une image du paquet n'est pas le fichier de `dist/` d'après son SHA-256.

| Fichier | Contenu |
|---|---|
| `pilot.eh3d` | Le projet du propriétaire, avec les résultats du lot simulé importés |
| `factory.eh3d` | Paquet signé du profil `ems` : `firmware`, `assembly`, `test`, `product` ; sans les sources |
| `return.eh3d` | Ce que renvoie l'usine (simulé) |
| `PILOT_REPORT.txt` | SHA-256 des images, ce qui est parti et revenu |
| `keys/` | Clés de signature d'essai, sans mot de passe |

Les clés sont des clés d'essai jetables. N'utilisez jamais les clés des versions et supprimez le dossier à la fin. Un retour sans la clé de l'usine est refusé ; le script le vérifie.

## 2. Essai physique (F-1), en attente

C'est l'essai sur une vraie carte. Il n'a **pas** été fait. N'utilisez que ce que contient le paquet, sur un ordinateur sans ce dépôt :

1. Vérifier le paquet : `eh3d-project verify factory.eh3d --require-project-signature --pubkey owner.key.pub`.
2. Extraire le firmware et le plan d'essais : `eh3d-project extract-branch factory.eh3d firmware fw` et `eh3d-project extract-branch factory.eh3d test test`.
3. Prendre une carte ESP32-S3-ETH neuve sans rien de câblé. Suivre `fw/esptool_steps.txt` : trouver le port, écrire, vérifier, appuyer sur RESET.
4. Ouvrir la console série USB (115200), créer l'administrateur avec le code de mise en service et définir le jeton d'accès. La version affichée doit être celle du paquet.
5. Lancer l'autotest en lecture seule : `python test/selftest.py --host NODE --token TOKEN`.
6. Uniquement avec le câblage des étapes de montage, sans outil et l'arrêt d'urgence à portée de main : le lancer avec `--active` et suivre `test/HARDWARE_CHECKLIST.md`.
7. Rédiger le lot : `lots/<lot>/lot.json`, `units.jsonl` et `issues.jsonl` avec ce qui s'est réellement passé (codes d'opérateur et de poste, jamais de noms), le placer dans une copie du paquet avec `fabrication create ... production`, l'exporter avec `--profile return` et votre propre clé, puis l'importer avec `import-results`.

## 3. Limites

**Blocage connu :** avec les images de la version 0.2.0, le script s'arrête à la branche `firmware`. `eh3d-project` répond `the file holds a private key`, car la bibliothèque TLS incluse dans les images contient les textes d'en-tête PEM (aucune clé ne s'y trouve). Tant qu'EH3D-COMMON ne les distingue pas, aucun paquet avec les vraies images ne peut être créé. Le reste du parcours a été exécuté avec des images inventées.

Les images sont celles de la version indiquée : les changements ultérieurs de `main` ne sont pas dans le paquet. L'étape `verify` prouve seulement que la mémoire flash contient le fichier. Les signatures des images sont jointes, mais la programmation par câble ne les vérifie pas. Le câblage est décrit dans [WIRING_AND_FLASHING_fra.md](WIRING_AND_FLASHING_fra.md).
