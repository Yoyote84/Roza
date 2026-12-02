# AppStation — bootloader expérimental

Ce projet construit un prototype de second-stage bootloader pour Cardputer ADV.
Il est séparé du firmware actif et ne modifie ni la table de partitions ni le
mécanisme OTA de production.

## Ce qu'il fait

- utilise le sélecteur de partitions ESP-IDF 5.5.6 ;
- reconnaît le gestionnaire РO3А uniquement si l'image ESP32-S3 est valide et
  si `esp_app_desc.project_name` vaut exactement `ROZA-ADV` ;
- à une mise sous tension complète, revient au seul gestionnaire РO3А valide ;
- lors de ce retour, écrit une nouvelle sélection dans la copie inactive de `otadata`, afin que les redémarrages logiciels suivants restent sur РO3А ;
- sur redémarrage logiciel/watchdog/USB, conserve l'application sélectionnée ;
- laisse le chemin deep-sleep ESP-IDF prioritaire ;
- refuse d'écrire `otadata` si la taille de partition est insuffisante, si la lecture échoue ou si le chiffrement Flash matériel est actif ;
- conserve la sélection d'une nouvelle image РO3А pour le contrôle OTA initial
  et conserve `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`.

Si aucun gestionnaire n'est trouvé, ou si plusieurs candidats valides rendent
la sélection ambiguë, il conserve la sélection ESP-IDF au lieu de choisir au
hasard. La persistance n'efface que la copie inactive des deux secteurs OTA ;
la copie active reste l'ancienne sélection jusqu'à l'écriture complète du
nouvel enregistrement et de son CRC. Si l'écriture échoue, le gestionnaire peut
être lancé pour ce démarrage, mais son retour automatique n'est pas garanti
après un nouveau reset.

Ce prototype ne fournit pas encore de raccourci de sortie universel depuis un
firmware tiers : un firmware générique continue après ses resets logiciels.
Le retour au gestionnaire dépend du type de redémarrage matériel et du chemin
de mise hors tension réel du Cardputer ; ce comportement doit être mesuré sur
la carte ADV à l'étape 5. Les firmwares qui écrivent eux-mêmes dans l'autre
slot OTA ou changent leur table de partitions ne seront pas autorisés par le
catalogue de l'étape 3 sans qualification spécifique.

## Construire sans flasher

Depuis ce dossier :

```sh
pio run -e appstation-bootloader
```

Le binaire attendu est produit dans le répertoire de build PlatformIO sous
`.pio/build/appstation-bootloader/`. Le workflow CI publie ce binaire comme
artefact expérimental identifié **NOT-FOR-FLASH**.

**Ne pas flasher ce bootloader sur le Cardputer.** Avant tout essai matériel,
il faudra d'abord installer une version РO3А portant le marqueur `ROZA-ADV`,
préparer un kit de récupération USB, puis valider le démarrage à froid, les
redémarrages logiciels, la veille, une mise à jour OTA et plusieurs coupures
d'alimentation sur carte de test.
