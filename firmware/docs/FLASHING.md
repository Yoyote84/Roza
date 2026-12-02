# ROZA — Flash et migration Cardputer ADV

Cible : M5Stack Cardputer ADV, ESP32-S3FN8, Flash 8 Mio, sans PSRAM.

## Règles

- Ne jamais utiliser Erase all, Chip erase ou un effacement complet pour conserver les réglages NVS.
- Ne pas flasher un binaire applicatif à une adresse supposée.
- La microSD ne participe pas aux mises à jour : elle ne sera ni montée, ni formatée, ni écrite.
- L'image complète écrite à 0x0000 réinitialise les préférences NVS ; les fichiers de la microSD restent séparés et ne sont pas inclus dans l'image.

## 1. Migration USB unique de l'ancienne table factory vers A/B

Nécessaire uniquement aux appareils utilisant encore l'ancienne table factory à 0x10000. Cette ancienne table ne possède aucun slot OTA.

La table AppStation conserve NVS à `0x9000/0x5000` et PHY à `0xE000/0x1000`, puis réserve `ota_0` à `0x20000/0x3E0000`, `ota_1` à `0x400000/0x3E0000` et `appstate` à `0x7E0000/0x20000`. Le bootloader personnalisé est compilé avec ESP-IDF 5.5.6 en DIO et garde le rollback OTA РO3А.

Le paquet de migration contient :
- bootloader.bin à 0x0000 ;
- partitions.bin à 0x8000 ;
- firmware.bin à 0x20000 (slot OTA_0) ;
- migrate_to_ota.sh et SHA256SUMS-migration.txt.

Depuis le dossier du paquet :
    
    sha256sum -c SHA256SUMS-migration.txt
    chmod +x migrate_to_ota.sh
    ./migrate_to_ota.sh /dev/ttyACM0 .

Remplace /dev/ttyACM0 par le port série réellement attribué au Cardputer. Sur Android, identifie le port OTG avant d'exécuter le script.

Le script exige que tu saisisses MIGRATE-ROZA. Il efface seulement otadata (0xF000, 8 Kio) et la nouvelle zone AppState (0x7E0000, 128 Kio), puis écrit le bootloader, la table et OTA_0, sans effacer la puce. NVS (0x9000..0xDFFF) et PHY (0xE000..0xEFFF) sont préservées. AppState est une zone neuve réservée au mode de démarrage multi-firmware. Ne débranche pas le câble et ne coupe pas l'alimentation pendant les écritures. Après migration, redémarre et vérifie ROZA avant toute OTA.

## 2. Image complète USB

Pour une installation neuve, une récupération ou un changement depuis un autre firmware, utilise l'artefact GitHub Actions `ROZA-Cardputer-ADV-<commit>` :
1. Vérifie les sommes du paquet avec `sha256sum -c SHA256SUMS.txt`.
2. Flashe `ROZA-Cardputer-ADV-full-flash.bin` à l'adresse `0x0000`.
3. Cette image complète réinitialise les préférences NVS ; elle ne contient pas les fichiers de la microSD et ne la formate pas.

Le fichier `SHA256SUMS.txt` est le manifeste de contrôle du paquet complet publié par le workflow. Pour la migration qui conserve NVS, le script utilise séparément `SHA256SUMS-migration.txt`.

## 3. Mode téléchargement Cardputer ADV

1. Débranche le câble USB.
2. Mets l'interrupteur latéral sur OFF.
3. Maintiens G0.
4. Branche le câble USB-C de données.
5. Relâche G0 quand la carte est alimentée.

## 4. OTA après migration

Après installation de la table A/B et vérification du démarrage :
1. Active Wi-Fi depuis Paramètres et connecte-toi à un réseau mémorisé.
2. Ouvre Paramètres → Mise à jour.
3. Appuie sur R ou Entrée pour vérifier le manifeste signé.
4. Vérifie le numéro de build puis appuie sur Y pour confirmer.
5. Laisse le Cardputer alimenté jusqu'au redémarrage.
6. ROZA ne confirme le nouveau firmware qu'après le contrôle de démarrage ; un échec doit déclencher le retour au slot précédent.

Une OTA signée n'est publiée qu'après configuration du secret Actions ROZA_OTA_SIGNING_KEY_PEM. Sans ce secret, aucune image OTA non signée n'est publiée ou installable.

## 5. Essais matériels — étape 5/5

La procédure complète et la fiche de résultats sont dans [HARDWARE_VALIDATION_STEP5.md](HARDWARE_VALIDATION_STEP5.md).

Pour collecter les diagnostics sans écrire sur la SD ni activer les radios :
```sh
python -m pip install pyserial
python tools/cardputer_acceptance.py --out roza-hardware-evidence
```

Le collecteur produit deux captures PNG, un journal série avec IP/SSID masqués et un résumé JSON. Il vérifie le protocole PC MODE, les compteurs mémoire, la batterie, le GNSS/NMEA, l'IMU et la lecture du répertoire SD. Il n'effectue ni flash, ni OTA, ni émission radio. La collecte physique reste obligatoire ; la CI ne remplace pas ces essais.
