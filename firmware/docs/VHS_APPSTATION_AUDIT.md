# РO3A — VHS AppStation : audit technique (étape 1/5)

Date de l'audit : 2 décembre 2026  
Dépôt : `Yoyote84/Roza`  
Branche examinée : `main`  
Dernier commit source examiné : `1e4eb8952c03abef629f56e87e1f7c7c4f8431ce` (30 novembre 2026)  
Cible : M5Stack Cardputer ADV / ESP32-S3FN8 / Flash 8 Mio.

## 1. Conclusion exécutive

Le magasin `ROZA Apps` actuel ne peut pas installer ni exécuter des firmwares `.bin`. Il accepte uniquement des paquets JSON déclaratifs. La table de partitions actuelle réserve pratiquement toute la Flash aux deux slots OTA de РO3A : aucun slot supplémentaire n'est libre.

L'intégration d'un gestionnaire de firmwares est techniquement envisageable, mais SmartBoot ne peut pas être copié tel quel : son architecture réserve une partition `factory` permanente au gestionnaire, puis répartit le reste de la Flash entre les applications. Sa partition `factory` de départ (0x1B0000, soit 1 769 472 octets) est trop petite pour accueillir le dernier binaire РO3A publié que nous avons pu mesurer (3 692 240 octets, publication du 5 novembre 2026).

**Décision proposée pour l'étape 2 :** étudier une architecture à deux slots réutilisés, sans agrandir la table de partitions : РO3A reste le gestionnaire principal dans un slot ; un seul firmware tiers est chargé à la demande dans l'autre slot ; les autres fichiers `.bin` restent stockés sur la microSD et sont copiés vers le slot d'exécution au lancement. Un bootloader adapté doit ramener РO3A au démarrage à froid tout en laissant un firmware tiers continuer après ses redémarrages logiciels. Cette approche est une piste à prototyper, pas encore une architecture validée.

## 2. Matériel et contraintes

La fiche officielle M5Stack identifie le Cardputer ADV comme un Stamp-S3A / ESP32-S3FN8 avec 8 Mo de Flash, écran 240 × 135, clavier 56 touches et lecteur microSD. Le projet ROZA cible également 8 Mo de Flash et ne configure pas de PSRAM.

Conséquences :
- les firmwares exécutables doivent résider dans la Flash interne pour être démarrés normalement par le bootloader ESP32 ;
- la microSD peut conserver de nombreux fichiers `.bin`, mais elle ne constitue pas à elle seule une partition d'exécution ESP-IDF ;
- chaque image doit être validée pour ESP32-S3, le mode Flash compatible avec la carte, le clavier Cardputer ADV et les périphériques réellement disponibles.

Référence matérielle : https://docs.m5stack.com/en/core/Cardputer-Adv

## 3. Table de partitions réellement utilisée par РO3А

Fichier examiné : `firmware/partitions_8MB.csv`.

| Partition | Offset | Taille |
|---|---:|---:|
| nvs | 0x9000 | 0x5000 (20 Kio) |
| phy_init | 0xE000 | 0x1000 (4 Kio) |
| otadata | 0xF000 | 0x2000 (8 Kio) |
| ota_0 | 0x20000 | 0x3F0000 (3,94 Mio) |
| ota_1 | 0x410000 | 0x3F0000 (3,94 Mio) |

Les deux slots applicatifs couvrent exactement l'espace Flash restant jusqu'à 0x800000. Il n'y a pas de partition applicative libre pour SmartBoot ou pour une application tierce.

Les mêmes limites sont imposées dans :
- `firmware/tools/package_flash.py` : le paquet de flash exige exactement les partitions NVS/PHY/otadata/ota_0/ota_1 et limite l'image à 0x3F0000 ;
- `firmware/src/ota_update.cpp` : le manifeste OTA refuse une image supérieure à 0x3F0000 et vérifie aussi la capacité du slot cible.

## 4. Protections OTA à conserver

Le code actuel ne fait pas une simple mise à jour non vérifiée :
- manifeste HTTPS avec validation du certificat CA ;
- signature ECDSA P-256 contrôlée avec la clé publique embarquée ;
- SHA-256 du binaire et taille attendue vérifiés ;
- URL du binaire épinglée, identifiant de carte et numéro de build contrôlés ;
- garde anti-rejeu du numéro de build persistée et relue dans NVS ;
- écriture dans le slot OTA inactif ;
- confirmation au premier démarrage après les contrôles d'écran/canvas ;
- rollback ESP-IDF si l'image échoue avant confirmation.

Le rollback est activé dans `firmware/sdkconfig.roza.defaults`. **Il ne faut pas perdre ces propriétés pour ajouter le lancement des firmwares tiers.**

La documentation Espressif confirme que l'OTA applicative sûre utilise au moins deux slots applicatifs et `otadata`. Elle distingue cette mise à jour de l'écriture du bootloader ou de la table de partitions, qui n'ont pas le même mécanisme de rollback applicatif et peuvent rendre le démarrage impossible si l'écriture est interrompue.

Référence : https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html

## 5. Limite du magasin d'applications actuel

Fichiers examinés :
- `firmware/src/app_store.cpp`
- `firmware/docs/APP_PACKAGES.md`
- `firmware/data/apps/catalog.json`

Le format actuel :
- limite catalogue et paquets à 8 Kio ;
- accepte des paquets JSON avec un maximum de 6 pages ;
- autorise les actions `none`, `time`, `files`, `weather`, `gnss`, `calc` et `settings` ;
- écrit les fichiers sous `/ROZA/apps/` sur la microSD ;
- ne télécharge ni ne démarre de code natif et n'écrit jamais dans la Flash interne.

Le magasin JSON ne peut donc pas être simplement alimenté avec les URL des fichiers binaires. Il lui faut un véritable moteur d'installation et de lancement.

## 6. Comparaison avec SmartBoot

Projet de référence : https://github.com/MINIsmaja/SmartBoot  
Version publiée examinée : v1.0.0 du 30 octobre 2026, licence MIT.

SmartBoot apporte des éléments réutilisables :
- catalogue de firmwares et filtrage des appareils compatibles ;
- inspection des images avant installation ;
- planification de l'espace Flash ;
- installation depuis Internet ou depuis la microSD ;
- registre des applications installées ;
- bootloader modifié pour revenir au gestionnaire lors d'une mise sous tension complète.

Son architecture de départ utilise une partition `factory` à 0x10000 de taille 0x1B0000, puis environ 6,17 Mio disponibles pour les applications et leurs données. Le démarrage à froid revient à l'application `factory` ; les autres redémarrages conservent le firmware sélectionné. Son moteur ajoute/supprime des partitions applicatives et écrit la table de partitions après la préparation de l'image.

Cette architecture est pertinente comme référence, mais sa table de partitions ne convient pas à РO3A sans réorganisation importante : la partition `factory` de SmartBoot ne peut pas accueillir le binaire РO3A publié de 3 692 240 octets. En outre, les écritures de table de partitions en cours de fonctionnement constituent un risque supplémentaire sur un appareil qui doit rester récupérable.

Code de référence :
- https://github.com/MINIsmaja/SmartBoot/blob/main/custom_8mb.csv
- https://github.com/MINIsmaja/SmartBoot/blob/main/src/partitions.cpp
- https://github.com/MINIsmaja/SmartBoot/blob/main/bootloader/bootloader_components/main/bootloader_start.c

## 7. Architecture candidate à prototyper (pas encore validée)

Pour préserver la table actuelle et ses deux slots OTA, le scénario candidat est le suivant :

1. РO3А démarre depuis un slot OTA et présente VHS AppStation.
2. Les fichiers `.bin` sont conservés dans un dossier de la microSD ; le catalogue contient leurs métadonnées, leur compatibilité et leur empreinte.
3. À la demande de lancement, le gestionnaire contrôle la cible ESP32-S3, la taille, l'en-tête d'image, le mode Flash et le SHA-256, puis écrit le firmware choisi dans le slot inactif.
4. Le gestionnaire sélectionne ce slot et redémarre le Cardputer.
5. Le bootloader personnalisé laisse le firmware tiers continuer après ses redémarrages logiciels. Lors d'une mise sous tension complète, il doit reconnaître le slot contenant РO3А et revenir à celui-ci.
6. Pendant qu'un slot tiers est utilisé, РO3А reste présent dans l'autre slot. Une mise à jour РO3А peut donc remplacer le slot tiers par une nouvelle image РO3А, puis utiliser le mécanisme de confirmation/rollback actuel.
7. Les autres firmwares restent sur la microSD et sont copiés dans le slot d'exécution lorsqu'ils sont sélectionnés.

### Limite explicite de cette architecture

Un seul firmware tiers serait présent dans la Flash et exécutable à la fois. Plusieurs fichiers peuvent être conservés sur la microSD et sélectionnés depuis le magasin, mais le firmware choisi doit être chargé dans le slot inactif avant son lancement. Les applications exigeant une table de partitions personnalisée ou de grandes partitions de données internes ne seront pas compatibles sans adaptation ; il faudra privilégier celles qui utilisent la microSD ou qui n'ont pas besoin de partition de données séparée.

### Risques à traiter avant toute implémentation

- Le bootloader doit distinguer une image РO3А en mise à jour (état OTA `PENDING_VERIFY`) d'un firmware tiers, qui ne connaît pas les fonctions de confirmation/rollback de РO3А.
- Le retour à РO3А après une mise sous tension complète doit fonctionner même si un firmware tiers a modifié `otadata`.
- Une coupure pendant l'installation d'une application doit laisser le slot РO3А actif intact.
- Le téléchargement doit être authentifié ; le SHA-256 seul détecte la corruption mais ne prouve pas l'origine du programme. Le catalogue doit être servi en HTTPS avec validation TLS et l'origine/empreinte des paquets contrôlée.
- Le bootloader personnalisé nécessite une migration USB initiale, une image de récupération et des essais de coupure d'alimentation. Son propre remplacement ne doit pas être effectué par l'OTA applicative ordinaire.
- Les licences MIT d'origine et les notices ESP-IDF Apache-2.0 doivent être conservées pour tout code réutilisé.

## 8. Verdict de l'étape 1/5

| Point | Résultat |
|---|---|
| Intégrer le catalogue et l'interface dans РO3А | Faisable |
| Installer des `.bin` dans les partitions actuelles sans changer le bootloader | Non |
| Copier SmartBoot tel quel | Non, sa table factory ne convient pas à la taille de РO3А |
| Garder les deux slots OTA comme deux slots sûrs pour РO3А | Oui, mais ils ne sont pas simultanément disponibles pour plusieurs applications |
| Garder plusieurs fichiers `.bin` sur microSD et en lancer un à la demande | Architecture candidate, à prototyper |
| Compatibilité universelle de tous les firmwares du catalogue | Non garantie ; chaque image doit être qualifiée |

**Étape 1 terminée :** l'espace Flash, le magasin JSON, les protections OTA et les limites de SmartBoot sont identifiés. Aucun code firmware, bootloader, manifeste OTA ou fichier de partition n'a été modifié pendant cet audit.

**Étape 2 à venir :** prototype de sélection/retour du bootloader et qualification d'un petit lot d'applications Cardputer ADV, avant toute modification du schéma de Flash.


## 9. Vérification après commit — 2 décembre 2026

Commit de l'audit : `f4b98404f2bf1edd11619625f4b869b794e603d6`. La branche `main` pointe sur ce commit au moment du contrôle.

Les deux jobs GitHub Actions associés sont terminés avec succès :
- `Build firmware and render ROZA screens` : succès ;
- `Publish web viewer and firmware` : succès.

Le job de build a terminé les étapes de vérification des dépendances, compilation Cardputer ADV, suites de régression logicielles, assemblage des images flashables, génération des rendus écran et création de l'artefact. L'artefact `ROZA-Cardputer-ADV-f4b98404f2bf1edd11619625f4b869b794e603d6` est disponible (archive de 7 697 315 octets). Déploiement Pages également réussi.

Cette CI valide le firmware РO3А déjà présent et la documentation de l'audit ; **elle ne compile pas le futur bootloader AppStation**, qui n'existe pas encore, et ne constitue pas un essai sur Cardputer physique.

## 10. Précisions nécessaires avant le prototype

### Version ESP-IDF du bootloader SmartBoot

Le source du bootloader de SmartBoot indique explicitement qu'il est copié d'ESP-IDF 5.5.5. Le dépôt РO3А résout actuellement la plateforme pioarduino 55.03.313 avec Arduino-ESP32 3.3.13 / ESP-IDF 5.5.6. Il ne faut donc pas intégrer le fichier de bootloader SmartBoot sans portage ou reconstruction contrôlée contre la version IDF de РO3А. Un simple mélange de binaires issus de ces deux environnements n'est pas validé.

### Comportement rollback des applications tierces

Avec le rollback ESP-IDF activé, une nouvelle application OTA passe par `NEW`, puis `PENDING_VERIFY` au premier démarrage. Si elle redémarre avant confirmation, le bootloader la marque abandonnée et revient à l'application précédente. Un firmware tiers générique ne connaît pas forcément l'API de confirmation РO3А : avec le bootloader standard, il peut donc ne pas survivre à son premier redémarrage logiciel.

Le prototype devra gérer un état persistant distinct « lancement tiers demandé », sans désactiver globalement le rollback des mises à jour РO3А. Les scénarios à couvrir sont : lancement tiers, redémarrage logiciel tiers, watchdog tiers, arrêt/remise sous tension, OTA РO3А en attente, coupure pendant copie et retour forcé au gestionnaire. À défaut d'une séparation fiable de ces états, le lancement natif de firmwares tiers doit être refusé et le magasin rester limité aux paquets JSON.

Référence SmartBoot : https://github.com/MINIsmaja/SmartBoot/blob/main/bootloader/bootloader_components/main/bootloader_start.c  
Référence ESP-IDF : https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html


## 11. Révision d'architecture au début de l'étape 2/5

La proposition initiale de l'étape 1 — utiliser uniquement NVS existant comme marqueur de lancement — n'est pas retenue pour la version AppStation. Un firmware tiers pourrait effacer ou réinitialiser ce NVS partagé.

Le prototype de l'étape 2 introduit donc une partition NVS dédiée `appstate` à `0x7E0000`, taille `0x20000`. Pour conserver deux slots OTA de même taille et des offsets alignés, les slots deviennent `0x20000/0x3E0000` et `0x400000/0x3E0000`. La limite OTA est réduite en conséquence ; le binaire РO3А mesuré lors de l'audit reste sous cette limite.

Le bootloader AppStation est reconstruit depuis ESP-IDF 5.5.6 en DIO, avec rollback ESP-IDF conservé. La partition `appstate` isole les trois métadonnées `mode`, `roza_slot` et `external_slot` du NVS normal des applications tierces. Cette conception remplace la proposition initiale sans changer les constats de capacité Flash et de limitation du magasin JSON.

Cette révision est un prototype sur branche de travail. Elle n'autorise aucun flash physique avant la réussite des builds, des tests de paquetage et des essais de récupération matériels de l'étape 5/5.
