/* =========================================================================
 * src/macro_utils.h - Perspective-Split Macro DSL Utilities
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 * ========================================================================= */

#ifndef OCTOPUS_MACRO_UTILS_H
#define OCTOPUS_MACRO_UTILS_H

/* Token Concatenation Primitives (Two-stage evaluation for macro expansion) */
#define CONCAT_IMPL(a, b) a ## _ ## b
#define CONCAT(a, b) CONCAT_IMPL(a, b)

/* 
 * Perspective Concatenation Macros
 * Evaluated dynamically at point of invocation inside template headers (e.g., pinrays.h).
 * Requires PLAYER_COLOR and OPPONENT_COLOR to be defined in the active scope.
 * 
 * Examples:
 *   PLAYER(king)                    -> king_white   (when PLAYER_COLOR=white)
 *   OPPONENT(rooks)                 -> rooks_black  (when OPPONENT_COLOR=black)
 *   PLAYER(octopssp_init_pin_rays)  -> octopssp_init_pin_rays_white
 */
#define PLAYER(name)   CONCAT(name, PLAYER_COLOR)
#define OPPONENT(name) CONCAT(name, OPPONENT_COLOR)

#endif /* OCTOPUS_MACRO_UTILS_H */
