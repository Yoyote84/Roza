# РO3А — VHS AppStation : conception du bootloader (étape 2/5)

Date : 2 décembre 2026  
Dépôt : `Yoyote84/Roza`  
Cible : Cardputer ADV / ESP32-S3FN8 / Flash 8 Mio / sans PSRAM  
Base logicielle : pioarduino 55.03.313, Arduino-ESP32 3.3.13, ESP-IDF 5.5.6

## Objectif

Permettre à РO3А de lancer un firmware ESP32-S3 tiers depuis l'un des deux slots OTA, tout en conservant РO3А dans l'autre slot. Les firmwares non lancés restent stockés sur la microSD. Un seul firmware tiers est actif en Flash à la fois.

Le bootloader doit :
- conserver un firmware tiers lors d'un redémarrage logiciel, d'un réveil deep-sleep ou d'un reset USB ;
- revenir à РO3А après une mise sous tension, un watchdog, un panic, un brownout ou un reset non reconnu ;
- conserver le rollback standard des mises à jour РO3А lorsque le mode AppStation est inactif ;
- ne jamais désactiver globalement `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`.

## Approches comparées

1. **Portage SmartBoot à l'identique** — écarté. Son layout factory réserve une zone trop petite pour l'image РO3А et son bootloader désactive le rollback ESP-IDF. Sa configuration QIO contredit aussi la configuration DIO exigée par ROZA.
2. **Deux slots OTA РO3А + marqueur NVS existant** — écarté comme solution de production. Les firmwares tiers peuvent utiliser ou effacer la partition NVS partagée ; le marqueur de retour ne serait pas suffisamment isolé.
3. **Deux slots OTA + partition NVS AppState dédiée** — retenu. La partition AppState est ajoutée à la fin de la Flash et les deux slots sont réduits symétriquement. Le firmware РO3А reste présent dans un slot, un seul firmware tiers occupe l'autre. Le bootloader IDF 5.5.6 lit l'état AppStation dans la partition dédiée.

## Nouvelle table 8 Mio proposée

| Partition | Offset | Taille |
|---|---:|---:|
| nvs (préférences ROZA existantes) | 0x9000 | 0x5000 |
| phy_init | 0xE000 | 0x1000 |
| otadata | 0xF000 | 0x2000 |
| ota_0 | 0x20000 | 0x3E0000 |
| ota_1 | 0x400000 | 0x3E0000 |
| appstate (NVS AppStation) | 0x7E0000 | 0x20000 |

Les offsets des deux partitions applicatives restent alignés sur 64 Kio. Chaque slot fait 3,875 Mio. Le binaire РO3А actuellement mesuré à environ 3,69 Mo reste sous cette limite ; la CI doit échouer si le futur binaire dépasse 0x3E0000.

La partition NVS existante à 0x9000 et la partition PHY à 0xE000 sont conservées exactement. La nouvelle table exige une migration USB initiale ; aucun flash ni changement de table n'est demandé à l'utilisateur pendant le prototype.

## Protocole AppState

La partition `appstate` contient les clés NVS suivantes dans l'espace de noms `vhs` :
- `mode` : 0 = démarrage normal, 1 = session firmware tiers ;
- `roza_slot` : index OTA qui contient le firmware РO3А à préserver ;
- `external_slot` : index OTA qui contient le firmware tiers sélectionné.

Le firmware РO3А écrit et relit ces valeurs avant de sélectionner le slot tiers. Le bootloader utilise l'API en lecture seule `nvs_bootloader_read()`. Il ne dépend donc pas du NVS applicatif partagé.

## Politique de démarrage

- Mode AppStation inactif ou état illisible : sélection OTA ESP-IDF standard, rollback inchangé.
- Mode actif, slot OTA sélectionné = slot tiers, reset logiciel / deep-sleep / USB : le firmware tiers continue. S'il est encore `PENDING_VERIFY`, le bootloader écrit une nouvelle entrée OTA atomique avec le même slot et l'état `VALID`, afin qu'un redémarrage logiciel normal ne le fasse pas abandonner.
- Mode actif, mise sous tension / watchdog / panic / brownout / reset inconnu : le bootloader sélectionne le slot РO3А et écrit la sélection dans l'autre copie d'`otadata`, sans effacer l'entrée active avant vérification.
- Mode actif mais le slot sélectionné n'est ni le slot tiers attendu ni le slot РO3А : retour forcé vers РO3А.
- Si l'écriture de sélection échoue, le bootloader tente tout de même de charger РO3А ; le marqueur AppState reste actif pour permettre une nouvelle tentative au prochain démarrage.

Les resets considérés comme une continuation sont strictement limités aux codes ESP32-S3 IDF 5.5.6 : `RESET_REASON_CORE_SW`, `RESET_REASON_CPU0_SW`, `RESET_REASON_CORE_DEEP_SLEEP`, `RESET_REASON_CORE_USB_UART` et `RESET_REASON_CORE_USB_JTAG`. Tous les autres resets déclenchent le retour à РO3А.

## Contraintes et non-objectifs

- Aucun firmware tiers n'est exécuté depuis la microSD : il est copié dans un slot OTA interne avant le lancement.
- Un seul firmware tiers peut être actif en Flash à la fois.
- Les images doivent être compatibles ESP32-S3, DIO, partition OTA 0x3E0000 maximum et périphériques Cardputer ADV.
- Les firmwares qui exigent une table de partitions spécifique, des partitions de données internes non disponibles ou une image supérieure à 0x3E0000 sont exclus sans adaptation.
- La CI compile le bootloader personnalisé avec ESP-IDF 5.5.6 et vérifie qu'il tient avant l'offset de la table (0x8000).
- Le bootloader personnalisé n'est pas déployé par OTA applicative. Sa première installation se fera par le paquet de migration USB, après validation complète.
- Aucun test CI ne remplace un essai réel de coupure, watchdog, deep-sleep, USB et redémarrage sur le Cardputer.

## Critères d'acceptation de l'étape 2

1. La politique de décision est testée hors matériel pour chaque classe de reset et état OTA.
2. Le bootloader se compile avec ESP-IDF 5.5.6, cible ESP32-S3, Flash 8 Mio, DIO et rollback activé.
3. Le binaire du bootloader tient sous 0x8000 octets.
4. La table de partitions est validée et les tests de paquetage/OTA acceptent le slot 0x3E0000.
5. Les fonctions applicatives AppState savent initialiser, écrire, relire et effacer le marqueur dédié.
6. La CI construit le paquet de migration mais aucun flash physique n'est déclaré validé.
