/* ========================================================================= */
/* src/octopssp/moves.c - Layer 4B: Board State Mutations & Reversals Impl  */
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

#if __has_include("moves.h")
#include "moves.h"
#elif __has_include("octopssp/include/moves.h")
#include "octopssp/include/moves.h"
#else
#include "../src/octopssp/include/moves.h"
#endif

#if __has_include("macro_utils.h")
#include "macro_utils.h"
#elif __has_include("octopssp/macro_utils.h")
#include "octopssp/macro_utils.h"
#else
#include "../src/octopssp/macro_utils.h"
#endif

/* -------------------------------------------------------------------------
 * White Specialization (make_move, unmake_move, leaves_king_in_check)
 * ------------------------------------------------------------------------- */
#define PLAYER_COLOR white
#define OPPONENT_COLOR black

#if __has_include("makemove_tmpl.h")
#include "makemove_tmpl.h"
#elif __has_include("octopssp/templates/makemove_tmpl.h")
#include "octopssp/templates/makemove_tmpl.h"
#elif __has_include("templates/makemove_tmpl.h")
#include "templates/makemove_tmpl.h"
#else
#include "../templates/makemove_tmpl.h"
#endif

#if __has_include("unmakemove_tmpl.h")
#include "unmakemove_tmpl.h"
#elif __has_include("octopssp/templates/unmakemove_tmpl.h")
#include "octopssp/templates/unmakemove_tmpl.h"
#elif __has_include("templates/unmakemove_tmpl.h")
#include "templates/unmakemove_tmpl.h"
#else
#include "../templates/unmakemove_tmpl.h"
#endif

#undef PLAYER_COLOR
#undef OPPONENT_COLOR

/* -------------------------------------------------------------------------
 * Black Specialization (make_move, unmake_move, leaves_king_in_check)
 * ------------------------------------------------------------------------- */
#define PLAYER_COLOR black
#define OPPONENT_COLOR white

#if __has_include("makemove_tmpl.h")
#include "makemove_tmpl.h"
#elif __has_include("octopssp/templates/makemove_tmpl.h")
#include "octopssp/templates/makemove_tmpl.h"
#elif __has_include("templates/makemove_tmpl.h")
#include "templates/makemove_tmpl.h"
#else
#include "../templates/makemove_tmpl.h"
#endif

#if __has_include("unmakemove_tmpl.h")
#include "unmakemove_tmpl.h"
#elif __has_include("octopssp/templates/unmakemove_tmpl.h")
#include "octopssp/templates/unmakemove_tmpl.h"
#elif __has_include("templates/unmakemove_tmpl.h")
#include "templates/unmakemove_tmpl.h"
#else
#include "../templates/unmakemove_tmpl.h"
#endif

#undef PLAYER_COLOR
#undef OPPONENT_COLOR
