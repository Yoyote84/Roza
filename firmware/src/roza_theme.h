// РO3A — identité VHS analogique 70/80.
// Palette RGB565 légère pour le ST7789V2 240x135 : nuit bleu-encre,
// cyan CRT, rose magnétique, ambre de bande et ivoire chaud.
// Aucun bitmap, dégradé coûteux ou accès réseau n'est nécessaire.
#pragma once
#include <stdint.h>

static constexpr uint16_t ROZA_BG         = 0x0863; // #080C18 — noir bleuté CRT
static constexpr uint16_t ROZA_INK        = 0x0883; // #0C111E — encre bleu nuit
static constexpr uint16_t ROZA_CARD       = 0x18C5; // #191B2A — panneau
static constexpr uint16_t ROZA_CARD_ALT   = 0x20E6; // #221C31 — panneau sélectionné
static constexpr uint16_t ROZA_LINE       = 0x4969; // #482C4A — filet violet magnétique
static constexpr uint16_t ROZA_SCANLINE   = 0x10C4; // #131927 — ligne CRT discrète

static constexpr uint16_t ROZA_CYAN      = 0x675C; // #67E8E0 — phosphore cyan
static constexpr uint16_t ROZA_PINK      = 0xF2EF; // #F05D7D — rose VHS
static constexpr uint16_t ROZA_AMBER     = 0xFDCD; // #F8B86B — repère de bande
static constexpr uint16_t ROZA_VIOLET    = 0xBD1F; // #B8A0FF — violet analogique
static constexpr uint16_t ROZA_BLUE      = 0x7D3F; // #7AA7FF — bleu cathodique
static constexpr uint16_t ROZA_MINT      = 0x8F17; // #8EE3BD — vert phosphore
static constexpr uint16_t ROZA_PAPER     = 0xF75A; // #F5E9D1 — ivoire chaud
static constexpr uint16_t ROZA_TEXT_DIM  = 0xA5B9; // #A6B4C8 — texte secondaire
static constexpr uint16_t ROZA_ALERT     = 0xF28C; // #F05266 — alerte rouge

// Compatibilité avec les écrans applicatifs existants : aucune application retirée.
static constexpr uint16_t ROZA_OLIVE_DARK  = ROZA_LINE;
static constexpr uint16_t ROZA_OLIVE       = ROZA_PINK;
static constexpr uint16_t ROZA_OLIVE_LIGHT = ROZA_CYAN;
static constexpr uint16_t ROZA_PAPER_DIM   = ROZA_TEXT_DIM;
static constexpr uint16_t ROZA_BURGUNDY    = ROZA_ALERT;
