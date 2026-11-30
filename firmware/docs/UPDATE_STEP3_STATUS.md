# ROZA — étape 3/5 : sécurisation des mises à jour

## État du dépôt (30 novembre 2026)

Le mécanisme A/B OTA, la signature ECDSA P-256 du manifeste, la validation TLS, SHA-256, le contrôle de version, l'installation sur le slot inactif, et le rollback ESP-IDF étaient déjà présents dans le dépôt. Cette étape ne les réécrit pas à l'aveugle : elle renforce leurs tests de garde.

Les renforcements OTA et les corrections de tests sont intégrés sur `main`; le dernier état est suivi dans ce document et dans le workflow GitHub Actions.

## Protection déjà intégrée

- Manifeste limité en taille et en schéma, ciblé Cardputer ADV.
- URL du binaire fixée, manifeste signé ECDSA P-256 et vérification côté firmware avec la clé publique embarquée.
- SHA-256, taille, hash Git, numéro de build et signature contrôlés.
- Refus de versions égales/anciennes en s'appuyant sur build actuel et plus haut build confirmé en NVS.
- Relecture et revalidation du manifeste avant installation; vérification que les champs n'ont pas changé entre la consultation et l'installation.
- HTTPS avec CA validée; pas de TLS insecure.
- Flux binaire écrit par blocs, annulation et erreurs d'écriture gérées, validation SHA-256 par Update, abandon sur échec.
- Deux slots OTA de 0x3F0000, otadata, rollback ESP-IDF configuré.
- Confirmation du nouveau firmware après contrôle de démarrage essentiel; rollback sur échec.
- Mise à jour sans accès ni modification de la carte microSD.

## Renforcement de tests ajouté

Le script `firmware/tools/ota_security_test.py` ajoute des tests structurels et cryptographiques qui vérifient :
- URL de téléchargement verrouillée et parser qui échoue fermé;
- taille et formats de hash/commit;
- revalidation du manifeste avant écriture;
- SHA-256, abandon et fin d'installation;
- TLS HTTPS et absence de `setInsecure()` ;
- lecture du manifeste bornée à 2 Kio avec `Content-Length` obligatoire ;
- correspondance exacte entre la clé privée du pipeline et la clé publique ECDSA embarquée ;
- confirmation/rollback et monotonie du numéro de build;
- migration USB sans chip erase et confirmation explicite;
- conservation de NVS/PHY et non-intervention sur la SD ;
- contrôle SHA-256 du kit de migration USB avant toute demande de confirmation ou opération d'effacement.

La suite de sécurité existante vérifie aussi la signature cryptographique générée, l'altération du payload, la table de partitions, la clé publique et le rollback configuré.

## Migration initiale (important)

Les anciennes installations à partition factory unique doivent faire une migration USB unique vers la table A/B. Le script `tools/migrate_to_ota.sh` exige la chaîne `MIGRATE-ROZA`, ne fait aucun chip erase et efface seulement la zone otadata `0xF000..0x10FFF` avant d'écrire le bootloader, la table et l'application OTA_0. NVS et PHY restent à leurs adresses. La carte microSD n'est jamais touchée.

Cette migration initiale est une opération de flashage et doit être exécutée uniquement avec le kit de migration publié par une CI validée, après sauvegarde des réglages importants et lecture de la fiche d'installation. Ne pas flasher l'image full-flash si l'objectif est de conserver NVS : elle réinitialise les réglages.

## Éléments qui nécessitent encore confirmation

- [x] Analyse du run #229 : le 25 novembre 2026, la compilation a atteint la limite de 120 minutes à cause d'une boucle de reconstruction HybridCompile. La séparation de la source versionnée `sdkconfig.roza.defaults` et de la sortie générée `sdkconfig.defaults` a été intégrée.
- [x] Run #231 (commit `e11e9f75afff05c8d78051d55d4ff58a1e9aec17`) : compilation PlatformIO réussie et contrôle de retrait du jeu réussi ; la suite logicielle s'arrête sur `gnsstest`, car le faux `HTTPClient` du banc de test ne déclarait pas `setReuse(bool)`, pourtant présent dans Arduino-ESP32 3.3.13. La correction est limitée au stub de test ; aucune option TLS ni aucun code réseau de production n'est supprimé.
- [x] Run #232 (commit `3d68e43e482f948ae46ea7133dad2049136a9dd5`) : compilation PlatformIO et `gnsstest` réussis (129 tests) ; `jsontest` révèle un second faux `HTTPClient` incomplet, sans `setReuse(bool)`, `errorToString(int)` ni `getSize()`. Le stub `firmware/tools/jsontest/stubs/HTTPClient.h` a été aligné sur ces méthodes de l'API Arduino-ESP32, sans changement du code de production. Nouvelle CI requise.
- [x] Run #234 (commit `82378da6a56cd462eba473d8b21d20c4fd54c4c2`) : compilation et contrôles précédents réussis ; les 8 tests du contrat de modernisation échouent uniquement parce que le script cherche `src/` et `platformio.ini` à la racine du dépôt. Les chemins ont été corrigés vers `firmware/src/` et `firmware/platformio.ini`.
- [x] Le numéro de build utilisé à la compilation et dans le manifeste signé provient du même `GITHUB_RUN_NUMBER`; un test de contrat le vérifie.
- [x] Le watermark anti-retour arrière NVS est désormais écrit et relu avant la confirmation du nouveau slot. Si la persistance échoue, l'OTA est bloquée et une image encore en attente est rejetée.
- [x] La fiche de flash USB utilise maintenant les vrais noms de fichiers du workflow Actions : `ROZA-Cardputer-ADV-full-flash.bin` et `SHA256SUMS.txt`. Le checksum spécifique au kit de migration reste `SHA256SUMS-migration.txt`.


- [x] Le stub `firmware/tools/gnsstest/stubs/HTTPClient.h` déclare maintenant `setReuse(bool)`, sans modifier `http_json.h` ni le comportement réseau du firmware.
- [x] Le filtre de déclenchement du workflow web viewer surveille désormais `firmware/tools/**` et `firmware/docs/**`, afin que les bancs de test et leurs documents déclenchent la validation complète.
- [x] CI verte après ajout du secret : run #46349555514, commit `563bea1e1149b17d9c710736912b3ec84eb88c11` (30 novembre 2026). Les deux jobs `Build firmware and render ROZA screens` et `Publish web viewer and firmware` sont terminés avec succès.
- [x] Nouvelle paire de signature OTA ECDSA P-256 générée et vérifiée le 30 novembre 2026 ; seule la clé publique est versionnée dans `firmware/src/ota_public_key.h`. La clé privée est conservée hors dépôt et doit être enregistrée manuellement comme secret de dépôt `ROZA_OTA_SIGNING_KEY_PEM`.
- [x] Le propriétaire confirme avoir créé le secret GitHub Repository Actions `ROZA_OTA_SIGNING_KEY_PEM` le 30 novembre 2026. Sa valeur reste inaccessible au connecteur ; seul le workflow postérieur à sa création peut confirmer que le secret est transmis et que la clé privée correspond à la clé publique embarquée.
- [x] CI postérieure à la création du secret : run #46349555514 ; le secret est transmis (valeur masquée dans les logs), le manifeste signé du build 249 est généré, `ota-manifest.json` passe la vérification SHA-256, et le paquet firmware est téléversé (artefact `ROZA-Cardputer-ADV-563bea1e1149b17d9c710736912b3ec84eb88c11`).
- [ ] Migration des appareils contenant l'ancienne clé publique : effectuer d'abord une installation USB du firmware contenant la nouvelle clé publique. Ces appareils ne peuvent pas accepter directement une signature de la nouvelle paire par OTA, car leur ancienne clé privée n'est pas disponible pour signer une mise à jour de transition.
- [ ] Essai sur Cardputer ADV réel : migration USB, vérification, installation OTA, démarrage, retour arrière simulé si possible. À faire en étape 5.
- [ ] Secure Boot et chiffrement flash : volontairement non activés automatiquement, car leur provisioning peut rendre la récupération difficile ou irréversible.

## Résultat de clôture logicielle (30 novembre 2026)

**Étape 3/5 — clôture logicielle validée.** Le run GitHub Actions #46349555514 est vert sur ses deux jobs et porte le commit `563bea1e1149b17d9c710736912b3ec84eb88c11`.

Vérifications observées dans ce run :
- Compilation PlatformIO Cardputer ADV réussie ; RAM statique 35,1 % (114 924 / 327 680 octets) et flash application 88,2 % (3 640 043 / 4 128 768 octets).
- Suites de régression réussies ; la suite GNSS rapporte 129 tests, la suite JSON 149 tests, et les 18 tests de sécurité OTA sont verts.
- Le manifeste OTA signé du build 249 a été généré ; `ROZA-OTA.bin` et `ota-manifest.json` passent les contrôles SHA-256 du paquet.
- Le simulateur passe le contrôle FX : `http-v2=24 v1-nested=24 v1-flat=24`, puis le rendu des écrans termine avec succès.
- Le paquet firmware est téléversé et le job de publication GitHub Pages termine avec succès.
- Contrôle externe des fichiers publiés : `downloads/ota-manifest.json` et `downloads/BUILD_MANIFEST.json` sont accessibles ; ils correspondent au commit `563bea1e1149b17d9c710736912b3ec84eb88c11`, au build 249 et à la cible Cardputer ADV.

Liens de livraison :
- Workflow : https://github.com/Yoyote84/Roza/actions/runs/46349555514
- Manifeste OTA signé : https://yoyote84.github.io/Roza/downloads/ota-manifest.json
- Binaire OTA : https://yoyote84.github.io/Roza/downloads/ROZA-OTA.bin
- Image USB complète : https://yoyote84.github.io/Roza/downloads/ROZA-Cardputer-ADV-full-flash.bin
- Kit de migration : https://yoyote84.github.io/Roza/downloads/migration/

**Limite restante, réservée à l'étape 5/5 :** aucune migration, installation, confirmation de démarrage ni simulation de rollback n'a encore été effectuée sur un Cardputer ADV physique. Les appareils qui embarquent l'ancienne clé publique doivent d'abord recevoir par USB le firmware qui contient la nouvelle clé publique. Secure Boot et le chiffrement flash restent volontairement non provisionnés automatiquement, car leur activation peut compliquer ou rendre irréversible la récupération.

La clôture logicielle de l'étape 3 est donc acquise ; elle ne vaut pas validation matérielle OTA.
