/* =========================================================================
 * src/octopssp/moves.c - Layer 4B: Board Mutations & Legality Guards Impl
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#if __has_include("moves.h")
#include "moves.h"
#elif __has_include("octopssp/include/moves.h")
#include "octopssp/include/moves.h"
#else
#include "../moves.h"
#endif

#if __has_include("macro_utils.h")
#include "macro_utils.h"
#elif __has_include("octopssp/macro_utils.h")
#include "octopssp/macro_utils.h"
#else
#include "../macro_utils.h"
#endif

/* Include makemove_impl.h for White Specialization */
#define PLAYER_COLOR white
#define OPPONENT_COLOR black
#if __has_include("makemove_impl.h")
#include "makemove_impl.h"
#elif __has_include("octopssp/include/makemove_impl.h")
#include "octopssp/include/makemove_impl.h"
#else
#include "../makemove_impl.h"
#endif
#undef PLAYER_COLOR
#undef OPPONENT_COLOR

/* Include makemove_impl.h for Black Specialization */
#define PLAYER_COLOR black
#define OPPONENT_COLOR white
#if __has_include("makemove_impl.h")
#include "makemove_impl.h"
#elif __has_include("octopssp/include/makemove_impl.h")
#include "octopssp/include/makemove_impl.h"
#else
#include "../makemove_impl.h"
#endif
#undef PLAYER_COLOR
#undef OPPONENT_COLOR
