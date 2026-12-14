/* =========================================================================
 * src/octopssp/movegens.c - MovePicker Translation Unit
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#include <immintrin.h>
#include <stdint.h>
#include <stdbool.h>


#include "macro_utils.h"
#include "bitboards.h"
#include "movegens.h"

/* 1. Compile White Path */
#define PLAYER_COLOR white
#define OPPONENT_COLOR black
#include "movegens_tmpl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

/* 2. Compile Black Path */
#define PLAYER_COLOR black
#define OPPONENT_COLOR white
#include "movegens_tmpl.h"
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

