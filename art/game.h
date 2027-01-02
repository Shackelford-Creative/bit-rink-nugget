/* SPDX-License-Identifier: GPL-2.0-only */
/* game.h: Bit Rink's name, its teams' names and its pictures. src/game.h takes
 * them from here as long as this folder is here. The GPL is for this file's
 * code: it gives no right to the name "Bit Rink", a trademark of Shackelford
 * Creative, LLC, or to the pictures. See README.md in this folder. */
#define GAME		"Bit Rink"	/* on the desktop and the disk: up to 27 letters */
#define GAME_TITLE	"BIT RINK"	/* on the menu: capitals, up to 16 letters */
#define GAME_FILE	"bit-rink"	/* the floppies' file names */
#define GAME_LINE	"A RETRO HOCKEY GAME"
#define GAME_HOME	"GITHUB.COM/SHACKELFORD-CREATIVE/BIT-RINK-NUGGET"

/* fourteen, in the order of their crests: a name of up to 15 letters, and three for the scoreboard */
#define GAME_TEAMS \
	{ "CARDINALS", "CAR" }, { "NUT HEADS", "NHD" }, { "SCREWDRIVERS", "SCR" }, \
	{ "RUBBER DUCKS", "DUX" }, { "THUNDER HAWKS", "HWK" }, { "COUGARS", "COU" }, \
	{ "WOLVES", "WLV" }, { "EAGLES", "EGL" }, { "HARBOR SEALS", "SEL" }, \
	{ "FOXES", "FOX" }, { "STALLIONS", "STA" }, { "ATOMIC GATORS", "GTR" }, \
	{ "PENALTY PIRATES", "PIR" }, { "RINK RATS", "RAT" }

/* whose skater wears number 67 (your teammate, in 2 on 2), from 0 */
#define TEAM_67		3

#define ART_FILE	"art/bit-rink.art"
#define ART_LISA	"art/bit-rink-lisa.art"	/* the Lisa's */
