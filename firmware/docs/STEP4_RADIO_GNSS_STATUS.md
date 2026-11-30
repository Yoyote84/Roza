# ROZA — étape 4/5 : intégration GNSS et LoRa

**Date :** 30 novembre 2026  
**Cible :** M5Stack Cardputer ADV + Cap LoRa-1262 (SX1262 + ATGM336H-6N / AT6668)

## Objectif

Stabiliser les fonctions GNSS et LoRa existantes sans remplacer les pilotes déjà intégrés. La priorité est la réception : lecture GNSS en UART, réception de paquets SX1262, diagnostic, et coexistence avec la microSD sur le bus SPI partagé. Aucune émission radio n'est activée par défaut.

## Référence matérielle et correction importante

La documentation M5Stack du Cap LoRa-1262 décrit le GNSS comme un récepteur avec antenne céramique intégrée. La documentation du Mesh Kit M5Stack précise que **P0 du PI4IOE5V6408 pilote `SX_ANT_SW`**, le commutateur RF du SX1262, et doit être placé à HIGH pour activer le chemin RF.

Sources matérielles :
- Cap LoRa-1262 : https://docs.m5stack.com/en/cap/Cap_LoRa-1262
- Cardputer Mesh Kit — tableau IO Expander / SX_ANT_SW : https://docs.m5stack.com/en/core/Cardputer_Mesh_Kit
- Cardputer ADV — brochage SPI partagé : https://docs.m5stack.com/en/core/Cardputer-Adv

**Défaut corrigé :** l'ancien écran GNSS appelait P0 « alimentation de l'antenne GPS » et proposait de l'éteindre. Cela coupait en réalité le commutateur d'antenne RF du SX1262 et pouvait rendre la réception LoRa muette. Le nouveau code nomme correctement cette ressource `capLoraRfSwitchOn`, n'expose qu'une opération d'activation P0=HIGH, affiche l'état « LoRa RF » et ne peut plus couper ce chemin depuis la configuration GNSS. L'écran GNSS ne prétend plus que la désactivation de P0 empêche le GNSS de recevoir.

## Intégration déjà présente et conservée

- GNSS sur UART1, GPIO13 TX et GPIO15 RX, 115200 bauds, tampon RX de 4096 octets ; TinyGPSPlus traite les trames NMEA.
- Outils GNSS conservés : état de fix, satellites et constellations, qualité, TTFF, réacquisition, vitesse, trajet, coordonnées et cartes.
- SX1262 piloté par RadioLib 8.0.0, avec NSS GPIO5, BUSY GPIO6, DIO1 GPIO4 et RESET GPIO3.
- Bus SPI partagé avec la microSD : SCK GPIO40, MISO GPIO39, MOSI GPIO14 ; les pilotes ne créent pas un second bus concurrent.
- La page LoRa arrive en réception ; les modes de scan, écoute et analyse de trames existants sont conservés.
- `CFG_LORA_TX_ENABLED` reste à `0` par défaut. Aucun test logiciel ne prétend démontrer qu'une émission est conforme en France ou dans l'UE.

## Tests logiciels ajoutés

`tools/cap_radio_contract_test.py` verrouille les contrats suivants :
- P0 n'est plus coupé par le code GNSS ;
- le menu GNSS ne présente plus P0 comme une alimentation d'antenne GPS ;
- les diagnostics de démarrage utilisent le nom du commutateur RF LoRa ;
- le pilote SX1262 conserve l'activation du chemin RF et la réception ;
- l'émission demeure désactivée dans la configuration par défaut.

La suite GNSS existante teste les maths et le parsing NMEA/GSA côté hôte. La suite LoRa teste le parsing de commande et le format du flux de capture ; elle ne remplace pas un test radio physique.

## À confirmer sur le matériel réel — étape 5/5

- Vérifier le connecteur et installer l'antenne LoRa adaptée **avant toute mise sous tension** du Cap.
- Confirmer l'acquisition GNSS en extérieur, la fraîcheur NMEA et la stabilité du fix.
- Confirmer une réception SX1262 avec un second émetteur/récepteur connu, sans activer l'émission ROZA.
- Vérifier la coexistence microSD / SX1262 sur le bus SPI partagé et les sorties diagnostic.
- Contrôler température, consommation et stabilité après plusieurs minutes de réception.
- Ne pas activer l'émission tant que la fréquence, la puissance, l'antenne, le duty-cycle et les règles locales applicables ne sont pas validés.

**Limite :** une compilation CI et des tests hôte valident le logiciel, pas la réception RF ni la sensibilité GNSS du matériel physique.
