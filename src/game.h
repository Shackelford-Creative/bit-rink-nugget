/* SPDX-License-Identifier: GPL-2.0-only */
/* game.h: the game's name, its teams and its pictures. With the art folder
 * here, this is Bit Rink, whose name and art are not free to use. Without
 * it, this is Nugget Hockey: the same game with a name, teams and pictures
 * that are all open source, for forks to release or start from (FORKING.md).
 * (Scripts read these too, with tools/game.sh: keep a #define a line.) */
#ifndef GAME_H
#define GAME_H

#if !defined(STAND_IN) && __has_include("../art/game.h")
#include "../art/game.h"
#else

#define GAME		"Nugget Hockey"	/* on the desktop and the disk: up to 27 letters */
#define GAME_TITLE	"NUGGET HOCKEY"	/* on the menu: capitals, up to 16 letters */
#define GAME_FILE	"nugget-hockey"	/* the floppies' file names */
#define GAME_LINE	"AN OPEN SOURCE HOCKEY GAME"
#define GAME_HOME	"GITHUB.COM/YOUR-NAME/NUGGET-HOCKEY"

/* fourteen, in the order of their crests: a name of up to 15 letters, and three for the scoreboard */
#define GAME_TEAMS \
	{ "ANCHORS", "ANC" }, { "BADGERS", "BAD" }, { "COMETS", "COM" }, { "DRAGONS", "DRA" }, \
	{ "ENGINES", "ENG" }, { "FOSSILS", "FOS" }, { "GEARS", "GEA" }, { "HAMMERS", "HAM" }, \
	{ "ICEBERGS", "ICE" }, { "JUGGLERS", "JUG" }, { "KETTLES", "KET" }, { "LANTERNS", "LAN" }, \
	{ "MOOSE", "MOO" }, { "NOMADS", "NOM" }

/* whose skater wears number 67 (your teammate, in 2 on 2), from 0 */
#define TEAM_67		9

#define ART_FILE	"tools/art/plain.art"
#define ART_LISA	"tools/art/plain-lisa.art"	/* the Lisa's */

#endif
#endif
