/* ========================================================================= */
/* src/octopssp/movegens.c - Layer 4A: Micro-Generator & Dispatch Drivers  */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#include <stdint.h>
#include <stdbool.h>

#if __has_include("types.h")
#include "types.h"
#elif __has_include("octopssp/include/types.h")
#include "octopssp/include/types.h"
#else
#include "../src/octopssp/include/types.h"
#endif

#if __has_include("state_info.h")
#include "state_info.h"
#elif __has_include("octopssp/include/state_info.h")
#include "octopssp/include/state_info.h"
#else
#include "../src/octopssp/include/state_info.h"
#endif

#if __has_include("bitboards.h")
#include "bitboards.h"
#elif __has_include("octopssp/include/bitboards.h")
#include "octopssp/include/bitboards.h"
#else
#include "../src/octopssp/include/bitboards.h"
#endif

#if __has_include("movegens.h")
#include "movegens.h"
#elif __has_include("octopssp/include/movegens.h")
#include "octopssp/include/movegens.h"
#else
#include "../src/octopssp/include/movegens.h"
#endif

#if __has_include("macro_utils.h")
#include "macro_utils.h"
#elif __has_include("octopssp/macro_utils.h")
#include "octopssp/macro_utils.h"
#else
#include "../src/octopssp/macro_utils.h"
#endif

/* -------------------------------------------------------------------------
 * White Specialization Driver
 * ------------------------------------------------------------------------- */
#define PLAYER_COLOR white
#define OPPONENT_COLOR black

#if __has_include("movegens_tmpl.h")
#include "movegens_tmpl.h"
#elif __has_include("octopssp/templates/movegens_tmpl.h")
#include "octopssp/templates/movegens_tmpl.h"
#elif __has_include("templates/movegens_tmpl.h")
#include "templates/movegens_tmpl.h"
#else
#include "../templates/movegens_tmpl.h"
#endif

#undef PLAYER_COLOR
#undef OPPONENT_COLOR

/* -------------------------------------------------------------------------
 * Black Specialization Driver
 * ------------------------------------------------------------------------- */
#define PLAYER_COLOR black
#define OPPONENT_COLOR white

#if __has_include("movegens_tmpl.h")
#include "movegens_tmpl.h"
#elif __has_include("octopssp/templates/movegens_tmpl.h")
#include "octopssp/templates/movegens_tmpl.h"
#elif __has_include("templates/movegens_tmpl.h")
#include "templates/movegens_tmpl.h"
#else
#include "../templates/movegens_tmpl.h"
#endif

#undef PLAYER_COLOR
#undef OPPONENT_COLOR
