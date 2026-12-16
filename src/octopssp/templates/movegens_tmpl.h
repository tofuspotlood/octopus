/* ========================================================================= */
/* src/octopssp/templates/movegens_tmpl.h                                   */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11) | Target: AMD Zen 5 (znver5)                    */
/*                                                                           */
/* Master Monolithic MovePicker Driver Assembly Template                     */
/* Assembles the 4 sub-template partitions into a single C11 function frame  */
/* Reference Contract: movegens_blueprint.md                                 */
/* ========================================================================= */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wunused-label"

#include "movegens_part1_dispatch.tmpl.h"
#include "movegens_part2_promos_heavy_captures.tmpl.h"
#include "movegens_part3_light_captures_castle.tmpl.h"
#include "movegens_part4_quiets.tmpl.h"

#pragma GCC diagnostic pop
