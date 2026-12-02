# РO3А — VHS AppStation : étape 2/5, prototype de politique de démarrage

**Statut : prototype hôte / contrat de sécurité uniquement. Pas un bootloader ESP-IDF flashable.**

## Objectif

Définir et tester le comportement attendu avant d'intégrer une politique au second-stage bootloader. Cette étape ne doit pas casser la table de partitions, le rollback OTA A/B, ni l'installation USB de récupération.

## Blocage matériel confirmé : aucun slot firmware AppStation libre

La table réelle `firmware/partitions_8MB.csv` ne contient que deux partitions applicatives :
- `ota_0` : `0x20000` à `0x410000`, taille `0x3F0000` ;
- `ota_1` : `0x410000` à `0x800000`, taille `0x3F0000`.

Elles occupent sans espace libre toute la zone flash de `0x20000` à `0x800000`. Il n'existe ni partition `factory`, ni partition `appstation`, ni troisième emplacement applicatif. Les champs `roza_slot` et `third_party_slot` du modèle sont donc des identifiants **logiques de simulation**, pas des adresses ni des partitions utilisables.

La microSD peut stocker les fichiers `.bin`, mais le second-stage bootloader ESP-IDF standard sélectionne les applications dans les partitions flash déclarées. Un fichier présent sur SD ne devient pas automatiquement une image amorçable. Il faudrait un chargeur personnalisé qui copie l'image dans une partition flash dédiée, ou une architecture de chargement entièrement différente. Écraser `ota_0` ou `ota_1` pour y placer une application tierce compromettrait le mécanisme de mise à jour A/B.

**Conséquence : l'installation et le démarrage de vrais firmwares tiers sont bloqués tant que le partitionnement et la stratégie OTA ne sont pas redessinés.** Le test hôte ajouté vérifie que la table ne présente pas de slot tiers libre. La suite comprend maintenant 10 tests.

## Références techniques vérifiées

- РO3А est construit avec pioarduino 55.03.313, Arduino-ESP32 3.3.13 et ESP-IDF 5.5.6 ; Flash DIO 8 Mo ; rollback activé.
- Le bootloader ESP-IDF sélectionne une application selon la table et `otadata`. Le rollback A/B transforme une image `NEW` en `PENDING_VERIFY` ; si elle redémarre avant confirmation, elle est marquée `ABORTED` et le slot précédent est sélectionné.
- Espressif documente les mécanismes d'extension du bootloader et rappelle que le bootloader n'est pas mis à jour par l'OTA applicative standard.
- Le démarrage ESP32-S3 présente une voie particulière au réveil profond : la ROM peut appeler un stub situé en mémoire RTC avant le second-stage bootloader. Le modèle AppStation ne garantit donc la reprise après deep sleep que si cette voie revient bien au démarrage normal.
- SmartBoot est une référence de produit et de code, mais son bootloader ne doit pas être copié comme binaire dans ROZA : il faut reconstruire une version propre à l'IDF 5.5.6 et valider sa table de partitions/rollback.

Sources :
- https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32/api-reference/system/ota.html
- https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32/api-guides/bootloader.html
- https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/startup.html
- https://github.com/MINIsmaja/SmartBoot

## Politique candidate testée

Le modèle de référence se trouve dans `firmware/tools/appstation_boot_policy.py`.

| Marqueur persistant | Cause de reset | Choix attendu |
|---|---|---|
| absent / invalide | toute cause | récupération |
| mode РO3А | toute cause | slot РO3А |
| mode tiers | redémarrage logiciel propre | firmware tiers |
| mode tiers | réveil deep sleep* | firmware tiers |
| mode tiers | mise sous tension / brownout | РO3А |
| mode tiers | watchdog / panic / cause inconnue | РO3А |
| image РO3А absente | toute cause | récupération — aucun démarrage tiers sans gestionnaire fiable |
| image tierce absente | redémarrage logiciel ou réveil deep sleep | РO3А |
| aucune image valide | toute cause | récupération |

Le principe est volontairement conservateur : un redémarrage logiciel propre ou un réveil deep sleep contrôlé peut poursuivre le firmware tiers. Une mise sous tension, un brownout, un watchdog, un panic ou un reset non reconnu ramène au gestionnaire.

* Le cas deep sleep suppose que le stub de réveil ROM retourne au démarrage normal et laisse le second-stage bootloader appliquer la politique. Un firmware tiers qui installe un stub RTC personnalisé doit être contrôlé ou refusé tant que ce chemin n'est pas maîtrisé.

## Tests

Exécuter depuis le répertoire `firmware` (comme dans la CI) :

```sh
python3 -m unittest -v tools.test_appstation_boot_policy
```

La suite couvre 10 tests : 9 scénarios de politique (marqueur invalide, mode gestionnaire, redémarrage logiciel, reprise après deep sleep, coupure, watchdog/panic, image tierce absente, image РO3А absente et absence des deux images) et 1 vérification de la table physique confirmant l'absence de slot tiers.

## Limites non résolues — aucun flash autorisé

Ce prototype ne résout PAS encore :
1. la lecture fiable de la cause de reset dans le contexte précoce du bootloader IDF 5.5.6 ;
2. la persistance atomique et authentifiée du marqueur ;
3. la distinction robuste d'une image ROZA OTA `NEW/PENDING_VERIFY` d'une image tierce ;
4. le traitement des resets logiciel déclenchés par le firmware tiers ;
5. le retour en cas d'image corrompue ou de coupure pendant copie ;
6. la maîtrise de la voie ROM/stub RTC au réveil profond pour des firmwares tiers arbitraires ;
7. la récupération USB si le second-stage bootloader est endommagé.

Le marqueur réel devra être redondant, versionné, CRC-protégé et écrit avant toute sélection du slot tiers. Un marqueur invalide ne doit jamais fournir de numéro de slot à utiliser : le bootloader doit passer par une source indépendante et vérifiée ou entrer en récupération. Le bootloader devra continuer à appliquer intégralement le rollback ESP-IDF aux mises à jour РO3А. Il est interdit de désactiver globalement `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`.

## Critère d'acceptation pour poursuivre

Aucun code ne doit être fusionné dans le bootloader de production tant que les tests sur ESP-IDF 5.5.6 ne démontrent pas les transitions OTA standard et tierces, y compris les resets software, deep sleep, watchdog, brownout et coupures simulées. L'image de récupération série et la procédure de restauration doivent être publiées avant le premier essai sur carte.

**Conclusion provisoire :** la politique est définie et son modèle hôte est testable. L'intégration réelle au bootloader et les essais sur cible restent obligatoires ; l'étape 2 ne sera déclarée terminée qu'après ces validations.
