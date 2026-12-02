# РO3А — VHS AppStation : étape 2/5, prototype de politique de démarrage

**Statut : prototype hôte / contrat de sécurité uniquement. Pas un bootloader ESP-IDF flashable.**

## Objectif

Définir et tester le comportement attendu avant d'intégrer une politique au second-stage bootloader. Cette étape ne doit pas casser la table de partitions, le rollback OTA A/B, ni l'installation USB de récupération.

## Références techniques vérifiées

- РO3А est construit avec pioarduino 55.03.313, Arduino-ESP32 3.3.13 et ESP-IDF 5.5.6 ; Flash DIO 8 Mo ; rollback activé.
- Le bootloader ESP-IDF sélectionne une application selon la table et `otadata`. Le rollback A/B transforme une image `NEW` en `PENDING_VERIFY`; si elle redémarre avant confirmation, elle est marquée `ABORTED` et le slot précédent est sélectionné.
- Espressif documente les mécanismes d'extension du bootloader et rappelle que le bootloader n'est pas mis à jour par l'OTA applicative standard.
- SmartBoot est une référence de produit et de code, mais son bootloader ne doit pas être copié comme binaire dans ROZA : il faut reconstruire une version propre à l'IDF 5.5.6 et valider sa table de partitions/rollback.

Sources :
- https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32/api-reference/system/ota.html
- https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32/api-guides/bootloader.html
- https://github.com/MINIsmaja/SmartBoot

## Politique candidate testée

Le modèle de référence se trouve dans `firmware/tools/appstation_boot_policy.py`.

| Marqueur persistant | Cause de reset | Choix attendu |
|---|---|---|
| absent / invalide | toute cause | РO3А |
| mode РO3А | toute cause | slot РO3А |
| mode tiers | redémarrage logiciel propre | firmware tiers |
| mode tiers | mise sous tension / brownout / deep sleep | РO3А |
| mode tiers | watchdog / panic / cause inconnue | РO3А |
| image РO3А absente | tiers valide | tiers, dernier recours |
| aucune image valide | toute cause | récupération |

Le principe est volontairement conservateur : seul un redémarrage logiciel propre peut poursuivre le firmware tiers. Une coupure, un watchdog, un panic ou un reset non reconnu ramène au gestionnaire.

## Tests

Exécuter depuis le répertoire `firmware` (comme dans la CI) :

```sh
python3 -m unittest -v tools.test_appstation_boot_policy
```

Le test couvre 8 scénarios : marqueur invalide, mode gestionnaire, redémarrage logiciel, coupure, watchdog/panic, image tierce absente, image РO3А absente et absence des deux images.

## Limites non résolues — aucun flash autorisé

Ce prototype ne résout PAS encore :
1. la lecture fiable de la cause de reset dans le contexte précoce du bootloader IDF 5.5.6 ;
2. la persistance atomique et authentifiée du marqueur de lancement ;
3. la distinction robuste d'une image ROZA OTA `NEW/PENDING_VERIFY` d'une image tierce ;
4. le traitement des resets logiciel déclenchés par le firmware tiers ;
5. le retour en cas d'image corrompue ou de coupure pendant copie ;
6. la récupération USB si le second-stage bootloader est endommagé.

Le marqueur réel devra être redondant, versionné, CRC-protégé et écrit avant toute sélection du slot tiers. Le bootloader devra continuer à appliquer intégralement le rollback ESP-IDF aux mises à jour РO3А. Il est interdit de désactiver globalement `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`.

## Critère d'acceptation pour poursuivre

Aucun code ne doit être fusionné dans le bootloader de production tant que les tests sur ESP-IDF 5.5.6 ne démontrent pas les transitions OTA standard et tierces, y compris les resets software, watchdog, brownout et coupures simulées. L'image de récupération série et la procédure de restauration doivent être publiées avant le premier essai sur carte.

**Conclusion provisoire :** la politique est définie et son modèle hôte est testable. L'intégration réelle au bootloader et les essais sur cible restent obligatoires ; l'étape 2 ne sera déclarée terminée qu'après ces validations.
