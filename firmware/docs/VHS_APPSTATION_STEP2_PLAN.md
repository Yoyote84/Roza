# РO3А — VHS AppStation, plan d’implémentation étape 2/5

## Objectif
Produire un prototype de bootloader ESP-IDF 5.5.6 pour Cardputer ADV qui revient à РO3А à une mise sous tension complète, mais laisse un firmware tiers continuer après ses redémarrages logiciels. Protéger la mise à jour A/B de РO3А.

## Architecture choisie
Conserver sans modification la table actuelle (NVS, PHY, otadata, ota_0, ota_1). Ajouter un identifiant d’image unique dans le descripteur ESP-IDF de РO3А : `project_name = ROZA-ADV`. Le bootloader expérimental, reconstruit avec la même plateforme pioarduino/ESP-IDF 5.5.6 et le mode Flash DIO, vérifie les images OTA puis choisit le gestionnaire marqué lors d’une mise sous tension complète. Un redémarrage logiciel/watchdog/USB ou un réveil deep-sleep conserve le slot choisi par ESP-IDF.

La sélection ne change pas le mécanisme de rollback : une image РO3А sélectionnée en état NEW/PENDING_VERIFY reste la sélection prioritaire pour laisser le firmware exécuter son contrôle et confirmer l’image. En cas de redémarrage avant confirmation, ESP-IDF conserve la responsabilité d’abandonner l’image et de revenir à l’ancienne РO3А.

## Alternatives écartées
1. Portage direct de SmartBoot : son firmware manager fixe utilise une partition factory de 0x1B0000, trop petite pour la РO3А actuelle (~3,7 MB), et son bootloader est basé sur IDF 5.5.5 (РO3А utilise 5.5.6).
2. Désactiver globalement le rollback : cela retirerait la protection contre une mise à jour РO3А défectueuse. Rejeté.
3. Réduire les deux slots pour réserver une partition factory : impact sur l’OTA et la capacité de mise à jour ; reporté tant que le modèle à deux slots réutilisés n’est pas validé.

## Contraintes globales
- Cible exacte : M5Stack Cardputer ADV / ESP32-S3FN8 / Flash 8 MiB / sans PSRAM.
- Table de partitions et tailles OTA ne changent pas à l’étape 2.
- Le mode Flash reste DIO, pas QIO.
- `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` reste actif.
- Le bootloader prototype n’est jamais flashé automatiquement et n’est pas ajouté à l’OTA publique.
- Aucun test CI n’est assimilé à un essai physique ; pas de flash Cardputer à l’étape 2.
- Les images tierces avec auto-OTA, partition table incompatible, ou dépendance à des partitions de données non disponibles devront être refusées à l’étape 3.

## Travaux
1. Écrire un marqueur РO3А explicite dans `esp_app_desc_t` et tester son octet réel dans le binaire construit.
2. Implémenter et tester séparément la politique de sélection (mise sous tension, redémarrages chauds, deep sleep, image manager en cours de rollback, manager absent/ambigu).
3. Porter le sélecteur ESP-IDF officiel multiboot de la version 5.5.6 dans un projet PlatformIO expérimental. Construire seulement le binaire bootloader et vérifier les paramètres de cible/partition/rollback.
4. Ajouter une CI dédiée au prototype, conserver le build/OTA normal inchangé et documenter les limites et essais physiques requis.

## Validation attendue
- Tests natifs de la politique de démarrage : 8 scénarios ou davantage.
- Vérification du champ `project_name` dans le vrai `firmware.bin`.
- Build du firmware РO3А et du bootloader expérimental avec pioarduino 55.03.313 / IDF 5.5.6.
- Contrôles statiques : partitions inchangées, DIO, rollback toujours activé, aucune tâche de flash/upload dans la CI.
