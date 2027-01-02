/* ========================================================================= */
/* src/octopssp/templates/movegens_tmpl.h                                   */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11) | Target: AMD Zen 5 (znver5)                     */
/* Scope: Master Monolithic Inclusion Driver Template                        */
/* Reference Contract: movegens_blueprint.md                                 */
/* ========================================================================= */

/* ------------------------------------------------------------------------- */
/* Sub-Generator Source Piece Cursor DSL Macros                              */
/* Scope: Local to movegens_tmpl.h and included sub-generator templates.     */
/* ------------------------------------------------------------------------- */

/* Unified Mask-Aware Source Cursor & Flag Initialization */
#define SET_FROMS_MASK(piece_field, mask, flag)                             \
    if (picker->froms == 0ULL) {                                            \
        picker->froms = brd->PLAYER(piece_field) & (mask);                  \
        if (picker->froms == 0ULL) continue;                                \
    }                                                                       \
    picker->current_from_sq = octopssp_tzcnt_u64(picker->froms);            \
    picker->froms = octopssp_blsr_u64(picker->froms);                       \
    picker->current_flags = (flag)

/* Convenience Alias for Unmasked Standard Pieces (Defaults to FLAG_NORMAL) */
#define SET_FROMS(piece_field) SET_FROMS_MASK(piece_field, ~0ULL, FLAG_NORMAL)

/* ------------------------------------------------------------------------- */
/* Atomic Move Generator Stage Inclusions                                    */
/* ------------------------------------------------------------------------- */

#include "movegens_part1_dispatch_tmpl.h"
#include "movegens_part2_promos_heavy_captures_tmpl.h"
#include "movegens_part3_light_captures_castle_tmpl.h"
#include "movegens_part4_quiets_tmpl.h"

/* ------------------------------------------------------------------------- */
/* Scope Cleanup                                                             */
/* ------------------------------------------------------------------------- */

#undef SET_FROMS_MASK
#undef SET_FROMS
