# Identité visuelle РO3A — Grande mise à jour VHS

## Direction artistique

РO3A adopte une identité d'interface inspirée des magnétoscopes, des écrans CRT et des génériques analogiques de la fin des années 1970 et des années 1980. La référence est une ambiance de mystère audiovisuel et de science-fiction rétro : image légèrement décalée, affichage de lecture, timecodes, couleurs phosphore et bande magnétique.

L'interface ne copie aucun logo, écran ou élément graphique protégé d'une série ou d'un artiste. Elle construit un langage propre à РO3A : **un terminal de poche qui semble lire une cassette de données**.

## Règles non négociables

- Conserver les 40 applications, leurs fonctions, raccourcis, réglages, compatibilités et états.
- Modifier le rendu, pas les comportements métier ni les données réelles.
- Garder l'écran lisible à 240 × 135 pixels : l'effet VHS reste discret derrière le contenu.
- Ne pas embarquer de vidéo, texture ou police bitmap lourde pour produire l'effet.
- Pas de faux indicateur « REC » : le badge de démarrage utilise « PLAY » comme identité visuelle, pas comme état d'enregistrement.
- Aucune animation permanente sur toutes les pages : les lignes CRT sont réservées aux écrans qui en tirent un bénéfice, pour ne pas consommer inutilement CPU et batterie.
- Français par défaut ; le nom РO3A est dessiné en vecteur lorsque Font0 ne sait pas afficher le Р cyrillique.
- Wi-Fi, Bluetooth, GNSS, LoRa et applications conservent leurs états réels et leur politique hors ligne.

## Palette RGB565

| Rôle | Teinte | Valeur |
|---|---|---|
| Fond CRT | bleu-noir | `#080C18` |
| Encre / cartes | bleu nuit | `#0C111E` / `#191B2A` |
| Filets | violet magnétique | `#482C4A` |
| Phosphore principal | cyan | `#67E8E0` |
| Couche chromatique | rose VHS | `#F05D7D` |
| Repère de bande | ambre | `#F8B86B` |
| Texte principal | ivoire chaud | `#F5E9D1` |
| Texte secondaire | bleu-gris | `#A6B4C8` |
| Alerte | rouge analogique | `#F05266` |

Les couleurs sont définies dans `firmware/src/roza_theme.h`. Les anciens noms `ROZA_OLIVE_*` restent des alias de compatibilité pour éviter de modifier sans nécessité les 40 applications.

## Grammaire visuelle

- Cadres doubles cyan/rose, légèrement décalés, pour suggérer le chroma shift.
- Badges PLAY, SP, TRACK et timecode uniquement lorsqu'ils servent l'identité ou l'état réel.
- Lignes CRT fines, rarement, sans couvrir les libellés.
- Cartes sombres et filets sobres ; l'accent rose sert à la sélection ou aux repères, pas à tout colorer.
- La couleur de groupe est une nuance VHS ; elle ne change pas la disposition des applications.
- Les menus gardent la grille 4 × 2, la navigation clavier et la barre d'aide.

## Déploiement en cinq étapes

1. **Socle analogique** — palette RGB565, tokens de couleurs, règles de contraste.
2. **Identité d'accueil** — logo РO3A, démarrage cassette, signature VHS.
3. **Navigation et composants** — menu, onglets, barre supérieure, en-têtes, badges, états et réglages communs.
4. **Harmonisation globale** — propagation des couleurs sur les écrans applicatifs existants, cohérence des sous-pages, rendu du simulateur et garde-fous de non-régression. Cette étape ne retire aucune application.
5. **Validation finale** — revoir toutes les captures du simulateur, compiler le commit exact, puis vérifier le rendu, la lisibilité, la consommation et les transitions sur le Cardputer ADV physique.

Les captures du simulateur compilent le vrai code de dessin ; elles contrôlent le rendu logiciel, mais ne remplacent pas le test sur la carte réelle.
