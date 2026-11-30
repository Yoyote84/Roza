# РO3A — étape 5/5 : validation matérielle Cardputer ADV

**Cible :** M5Stack Cardputer ADV / ESP32-S3FN8 / 8 Mo Flash / sans PSRAM  
**Extension facultative :** M5Stack Cap LoRa-1262 (SX1262 + GNSS)  
**Firmware CI de référence :** commit indiqué dans `BUILD_MANIFEST.json` du paquet installé
**État initial :** préparation logicielle terminée ; validation sur appareil réel à effectuer.

> Une compilation, un simulateur ou le script d'autodiagnostic ne prouvent pas qu'un périphérique physique fonctionne. Ne cocher une ligne « réussi » qu'après observation directe sur le Cardputer.

## Identité matérielle de l'écran (correctif firmware)

Le build ROZA cible exclusivement le M5Stack Cardputer ADV. Avec M5Unified/M5GFX 0.3.0, `-DBOARD_ID=24` fixe l'identité M5Unified et `-DM5GFX_BOARD=24` fournit aussi le modèle de repli M5GFX : les deux correspondent à `board_M5CardputerADV`. `main.cpp` refuse une compilation sans `BOARD_ID=24`, passe explicitement `board_M5CardputerADV` comme repli et vérifie après `M5.begin()` l'identité fixe, l'identité du panneau et la géométrie attendue 240×135. Si le panneau n'est pas adopté, le firmware journalise l'état LCD puis tente une seconde initialisation explicite. Le rétroéclairage est forcé à 100 % pendant le test/splash puis revient à la préférence utilisateur.

Le journal USB à 115200 bauds doit maintenant contenir `[lcd] after-m5-begin ...`, puis `[lcd] result=READY` ou `FAILED`. Cette vérification runtime est distincte de la compilation CI ; un build vert ne prouve toujours pas que l'écran physique fonctionne.

## Diagnostic complémentaire : démarrage sans moniteur USB

Le firmware utilise l'USB natif CDC/JTAG de l'ESP32-S3. Les traces série de démarrage ne doivent pas empêcher l'exécution lorsque l'hôte USB n'ouvre pas le moniteur ou ne lit plus les données. `main.cpp` configure désormais `Serial.setTxTimeoutMs(0)` avant les premiers marqueurs de démarrage : les écritures sont non bloquantes et peuvent être perdues, mais elles ne doivent pas retarder l'initialisation LCD.

Le mode de lecture Flash du build est également fixé explicitement à `dio`. Le paquet CI est vérifié sur l'en-tête ESP image : le troisième octet des images bootloader et application doit être `0x02` (DIO). Cela verrouille un paramètre de démarrage qui ne doit pas revenir à QIO.

Ces protections logicielles ne prouvent pas à elles seules que le panneau physique est fonctionnel. Pour distinguer un blocage de démarrage d'un défaut LCD, il faut encore le rapport série réel ou un signal matériel de diagnostic.

## Diagnostic du démarrage par la LED RGB

Le firmware préinitialise désormais le panneau ST7789 avant le démarrage complet de M5Unified. Si le reste de M5Unified bloque ensuite sur l'I²C, l'audio ou un autre périphérique, le message LCD de préinitialisation doit rester visible.

La LED RGB intégrée donne aussi la dernière étape atteinte. Elle partage l'alimentation du rétroéclairage sur GPIO38 ; le firmware ne force GPIO38 qu'avant la prise en charge du panneau par M5GFX, puis laisse M5GFX gérer le PWM.

| Signal RGB | Signification |
|---|---|
| 1 clignotement rouge puis rouge fixe | setup() est entré ; blocage éventuel avant le LCD |
| 2 clignotements orange puis orange fixe | juste avant l'initialisation LCD |
| 3 clignotements verts puis vert fixe | M5.Display.init() a réussi |
| 4 clignotements bleus puis bleu fixe | M5.begin() complet est revenu |
| 5 clignotements cyan puis cyan fixe | l'écran est enregistré dans M5Unified ; initialisation LCD validée |

La séquence est un témoin de progression, pas une preuve de fonctionnement de tous les périphériques. Noter la dernière couleur/clignotement observée. La LED peut ensuite être reprise par le mode RGB configuré dans ROZA.

## 1. Préparer l'installation sans perdre les données

1. Vérifier que le paquet téléchargé correspond au commit attendu en lisant `BUILD_MANIFEST.json`. Vérifier les fichiers avec `sha256sum -c SHA256SUMS.txt`.
2. Sauvegarder les réglages importants et les données de la microSD.
3. **Installation complète :** `ROZA-Cardputer-ADV-full-flash.bin` à `0x0000` pour une installation neuve ou une récupération. Cette image réinitialise les préférences NVS.
4. **Migration A/B d'une ancienne installation ROZA factory :** utiliser exclusivement le kit `downloads/migration/`. Vérifier `SHA256SUMS-migration.txt` puis lancer `migrate_to_ota.sh`. Le script exige `MIGRATE-ROZA` ; il ne fait pas de chip erase et préserve NVS/PHY. Ne pas utiliser l'image complète à la place du kit si les réglages doivent être conservés.
5. Ne jamais couper l'alimentation ou retirer le câble pendant un flash. Ne pas formater la microSD.

Le mode download du Cardputer ADV se prépare appareil éteint : interrupteur latéral sur OFF, maintenir G0, brancher l'USB-C de données, puis relâcher G0 après l'alimentation. Référence : [documentation M5Stack Cardputer-Adv](https://docs.m5stack.com/en/core/Cardputer-Adv).

## 2. Premier démarrage isolé — sans SD ni Cap

- [ ] Le Cardputer démarre sans boucle de redémarrage ni écran noir.
- [ ] L'écran 240 × 135 est orienté correctement ; la palette, le menu et l'identité VHS sont visibles.
- [ ] Les animations ne bloquent pas le menu et l'affichage reste stable après plusieurs navigations.
- [ ] Le clavier répond ; vérifier les 56 touches, Entrée, retour, Fn et les modificateurs.
- [ ] Le rétroéclairage s'éteint et se rallume ; veille puis réveil fonctionnent.
- [ ] Après deux redémarrages, les préférences non destructives conservées sont toujours présentes.

Noter le temps de démarrage, les éventuels clignotements, artefacts d'écran, touches manquantes et redémarrages spontanés.

## 3. Périphériques intégrés

- [ ] Haut-parleur : bip/volume audible, sans grésillement continu.
- [ ] Prise casque : sortie audible et haut-parleur interne désactivé lorsque le casque est branché.
- [ ] Microphone : l'application Spectrum réagit au son ambiant sans blocage.
- [ ] IMU BMI270 : boussole/niveau réagit aux mouvements et revient à une valeur stable à l'arrêt.
- [ ] Batterie : lecture cohérente entre plusieurs mesures ; vérifier aussi que la charge est détectée. L'estimation logicielle doit être comparée sur plusieurs cycles, pas validée sur une seule lecture.
- [ ] LED RGB : fonctionne sans empêcher le réglage de luminosité ni l'extinction du rétroéclairage.

Les valeurs de capacité de batterie affichées par différentes révisions des pages M5Stack ne sont pas parfaitement cohérentes. Ne pas calibrer une autonomie attendue à partir d'une valeur nominale documentaire seule.

## 4. microSD, réseau et Cap LoRa-1262

### microSD

- [ ] Premier essai avec une carte de test vide et un format de système de fichiers connu.
- [ ] Détection et lecture du répertoire racine réussies.
- [ ] Création/lecture d'un petit fichier de test uniquement après avoir confirmé que la carte utilisée ne contient aucune donnée à conserver.
- [ ] Redémarrage : les fichiers de test sont toujours présents.

Ne pas tester d'abord sur la microSD 128 Go contenant les données personnelles. Le dépôt signale que l'exFAT des cartes SDXC peut ne pas être reconnu par le pilote SD utilisé ; ne jamais formater automatiquement la carte d'origine.

### Wi-Fi et Bluetooth

- [ ] Après démarrage à froid, Wi-Fi et Bluetooth restent dans l'état attendu par la politique hors ligne d'abord.
- [ ] Wi-Fi : activation volontaire, connexion à un réseau choisi, ouverture d'une application réseau, déconnexion volontaire.
- [ ] Bluetooth : scan volontaire puis arrêt ; répéter deux cycles scan → sortie → retour Wi-Fi et surveiller les blocages.
- [ ] Redémarrage : vérifier à nouveau que les radios ne s'activent pas spontanément.

Ne pas copier de mot de passe Wi-Fi, jeton ou clé API dans le rapport. Le collecteur USB masque l'adresse IP et le SSID dans son journal.

### Cap LoRa-1262 (si installé)

Éteindre le Cardputer avant de fixer ou retirer le Cap. Installer l'antenne RP-SMA LoRa avant de remettre sous tension ; M5Stack avertit qu'une alimentation sans antenne peut endommager définitivement le matériel. Ne jamais brancher/débrancher le Cap à chaud.

- [ ] Le Cap et son expandeur I²C sont détectés.
- [ ] GNSS : essai à l'extérieur, ciel dégagé ; vérifier les trames NMEA, satellites et obtention du fix.
- [ ] LoRa : commencer en réception uniquement, avec antenne adaptée et une fréquence autorisée dans la région.
- [ ] Carte microSD et radio : répéter lecture SD puis réception LoRa afin de repérer un conflit du bus SPI partagé.
- [ ] Confirmer que le firmware n'émet aucune trame spontanément.

Aucune émission LoRa n'est requise pour valider cette étape. Ne pas activer l'émission pour le test d'acceptation.

Références : [Cardputer-Adv](https://docs.m5stack.com/en/core/Cardputer-Adv) · [Cap LoRa-1262](https://docs.m5stack.com/en/cap/Cap_LoRa-1262).

## 5. Applications, OTA A/B et stabilité

- [ ] Parcourir les applications présentes ; ouvrir puis quitter les applications principales sans blocage.
- [ ] Tester hors ligne les fonctions locales avant les services Internet.
- [ ] Tester les applications réseau après connexion volontaire : noter séparément HTTP, TLS, authentification et absence de clé API. Une application sans clé configurée n'est pas un défaut de transport.
- [ ] Depuis une installation A/B déjà migrée, vérifier le manifeste OTA, la signature, le téléchargement et le redémarrage.
- [ ] Après redémarrage, confirmer que le nouveau firmware démarre et que le numéro de build est celui attendu.
- [ ] Vérifier que les préférences et la microSD sont préservées par l'OTA.
- [ ] Tester le rollback uniquement sur un appareil de test/récupérable, jamais en provoquant volontairement un échec sur l'unique appareil utilisé.
- [ ] Laisser fonctionner au moins 30 minutes : menus, veille/réveil, audio, IMU et usages réseau successifs ; noter toute chauffe anormale ou réinitialisation.
- [ ] Effectuer plusieurs cycles d'applications gourmandes et examiner `STAT`, `MEMCAP` et le plus grand bloc mémoire disponible.

Secure Boot et chiffrement Flash restent hors de cette procédure : leur provisioning peut être irréversible et n'est pas nécessaire pour cette validation fonctionnelle.

## Collecte USB automatisée

Le collecteur `firmware/tools/cardputer_acceptance.py` utilise le port série USB natif et ne fait que lire les diagnostics. Il capture deux PNG, les états mémoire, la batterie, le diagnostic GNSS/NMEA, l'IMU et le répertoire SD.

Dépendance : `python -m pip install pyserial`.

Depuis le dossier `firmware/` :

```sh
python tools/cardputer_acceptance.py --out roza-hardware-evidence
# ou, si la détection automatique échoue :
python tools/cardputer_acceptance.py --port /dev/ttyACM0 --out roza-hardware-evidence
```

Sur Linux, le port peut être `/dev/ttyACM0` ou un autre `/dev/ttyACM*`. Le Cardputer ADV utilise l'USB natif Espressif VID `0x303A`.

Le dossier produit contient :
- `summary.json` : synthèse des réponses observées ;
- `serial.log` : journal série, avec SSID et IP masqués ;
- `pc-mode.png` et `roza-home.png` : captures de l'écran réel.

Le collecteur n'active pas Wi-Fi, BLE, LoRa, RID ou IR ; ne transmet aucune donnée radio ; ne modifie pas la SD ; n'efface pas la Flash ; n'installe pas d'OTA. Le flux GNSS et l'IMU sont activés brièvement puis arrêtés. Si le Cap n'est pas installé, les observations GNSS peuvent rester vides sans bloquer le test du Cardputer de base.

## Fiche de résultat physique

Compléter après l'essai réel :

| Élément | Résultat | Commentaire / preuve |
|---|---|---|
| Commit/build installé | À renseigner | |
| Démarrage + identité VHS | À renseigner | |
| Écran + clavier | À renseigner | |
| Audio + micro | À renseigner | |
| IMU + batterie | À renseigner | |
| microSD de test | À renseigner | |
| Wi-Fi / Bluetooth | À renseigner | |
| GNSS (si Cap installé) | À renseigner | |
| LoRa RX (si Cap installé) | À renseigner | |
| OTA A/B + redémarrage | À renseigner | |
| Conservation NVS / SD | À renseigner | |
| Stabilité 30 minutes | À renseigner | |

### Critère de clôture

L'étape 5/5 ne sera déclarée **validée matériellement** que lorsque les essais applicables auront été exécutés, que les anomalies bloquantes seront corrigées et qu'un rapport réel (captures/logs + tableau ci-dessus) aura été vérifié. Les tests marqués « non applicable » doivent être justifiés (par exemple, Cap absent).