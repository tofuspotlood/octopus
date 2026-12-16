/* ========================================================================= */
/* src/octopssp/templates/movegens_part1_dispatch.tmpl.h                    */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11) | Target: AMD Zen 5 (znver5)                    */
/*                                                                           */
/* Part 1 of 4: Monolithic Frame Entry, Dispatch Loop & Cursor Draining     */
/* Reference Contract: movegens_blueprint.md (Sections 1, 2, 3, 5)           */
/* In-Scope State: picker (move_picker_t*), brd (board_t*), st (state_t*)   */
/* Macro DSL Contract: Pure CONCAT(name, PLAYER_COLOR) via macro_utils.h     */
/* ========================================================================= */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wunused-label"
/* ========================================================================= */
/* src/octopssp/templates/movegens_tmpl.h                                   */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11)                                                  */
/* Note: Monolithic perspective-split MovePicker driver template            */
/* ========================================================================= */

uint16_t PLAYER(octopssp_get_next_move)(move_picker_t* picker, const board_t* brd, state_info_t* st) {
    if (!picker || !brd || !st) return MOVE_NONE;

    static const void* const gen_labels[NUM_GENERATORS] = {
        /* STAGE 2: TACTICAL SUB-GENERATORS (Indices 0..40) */
        &&PLAYER(label_promote_pawns_queens),
        &&PLAYER(label_promote_pawns_rooks),
        &&PLAYER(label_promote_pawns_bishops),
        &&PLAYER(label_promote_pawns_knights),
        &&PLAYER(label_promote_pawns_safe),
        &&PLAYER(label_promote_pawns_neutral),
        &&PLAYER(label_promote_pawns_open),
        &&PLAYER(label_att_pawns_queens),
        &&PLAYER(label_att_knights_queens),
        &&PLAYER(label_att_bishops_queens),
        &&PLAYER(label_att_rooks_queens),
        &&PLAYER(label_att_queens_queens),
        &&PLAYER(label_att_kings_queens),
        &&PLAYER(label_att_pawns_rooks),
        &&PLAYER(label_att_knights_rooks),
        &&PLAYER(label_att_bishops_rooks),
        &&PLAYER(label_att_rooks_rooks),
        &&PLAYER(label_att_queens_rooks),
        &&PLAYER(label_att_kings_rooks),
        &&PLAYER(label_att_pawns_bishops),
        &&PLAYER(label_att_knights_bishops),
        &&PLAYER(label_att_bishops_bishops),
        &&PLAYER(label_att_rooks_bishops),
        &&PLAYER(label_att_queens_bishops),
        &&PLAYER(label_att_kings_bishops),
        &&PLAYER(label_att_pawns_knights),
        &&PLAYER(label_att_knights_knights),
        &&PLAYER(label_att_bishops_knights),
        &&PLAYER(label_att_rooks_knights),
        &&PLAYER(label_att_queens_knights),
        &&PLAYER(label_att_kings_knights),
        &&PLAYER(label_att_pawns_pawns),
        &&PLAYER(label_att_passing),
        &&PLAYER(label_att_knights_pawns),
        &&PLAYER(label_att_bishops_pawns),
        &&PLAYER(label_att_rooks_pawns),
        &&PLAYER(label_att_queens_pawns),
        &&PLAYER(label_att_kings_pawns),
        &&PLAYER(label_mov_short_castle),
        &&PLAYER(label_mov_long_castle),
        &&PLAYER(label_promote_pawns_sacrifice),

        /* STAGE 3: QUIET SUB-GENERATORS (Indices 41..62) */
        &&PLAYER(label_mov_pawns_safe),
        &&PLAYER(label_mov_knights_safe),
        &&PLAYER(label_mov_bishops_safe),
        &&PLAYER(label_mov_rooks_safe),
        &&PLAYER(label_mov_queens_safe),
        &&PLAYER(label_mov_kings_safe),
        &&PLAYER(label_mov_pawns_neutral),
        &&PLAYER(label_mov_knights_neutral),
        &&PLAYER(label_mov_bishops_neutral),
        &&PLAYER(label_mov_rooks_neutral),
        &&PLAYER(label_mov_queens_neutral),
        &&PLAYER(label_mov_kings_neutral),
        &&PLAYER(label_mov_pawns_contested),
        &&PLAYER(label_mov_knights_contested),
        &&PLAYER(label_mov_bishops_contested),
        &&PLAYER(label_mov_rooks_contested),
        &&PLAYER(label_mov_queens_contested),
        &&PLAYER(label_mov_pawns_hostile),
        &&PLAYER(label_mov_knights_hostile),
        &&PLAYER(label_mov_bishops_hostile),
        &&PLAYER(label_mov_rooks_hostile),
        &&PLAYER(label_mov_queens_hostile)
    };

    while (1) {
        /* 1. Drain active destination target square cursor */
        if (picker->tos != 0ULL) {
            uint32_t to_sq = octopssp_tzcnt_u64(picker->tos);
            picker->tos = octopssp_blsr_u64(picker->tos);
            uint16_t move = PACK_MOVE(picker->current_from_sq, to_sq, picker->current_flags);

            /* Stage 1 Hash Move Deduplication Guard */
            if (move == picker->tt_move) {
                continue;
            }
            return move;
        }

        /* 1b. Check if current sub-generator has remaining origin pieces to process */
        if (picker->froms != 0ULL) {
            goto *gen_labels[picker->current_gen];
        }

        /* 2. Check generator bitfield termination */
        if (picker->generator_bitfield == 0ULL) {
            return MOVE_NONE;
        }

        /* 3. Dispatch next set bit in generator bitfield */
        uint32_t gen_index = octopssp_tzcnt_u64(picker->generator_bitfield);
        picker->generator_bitfield = octopssp_blsr_u64(picker->generator_bitfield);
        picker->current_gen = (uint8_t)gen_index;
        picker->froms = 0ULL; /* Reset origin cursor for NEW sub-generator */

        goto *gen_labels[gen_index];

        /* ===================================================================== */
        /* STAGE 2 TACTICAL SUB-GENERATOR LABELS (Indices 0..40)                 */
        /* ===================================================================== */

        /* Pawn Promotions (Indices 0..6) */
        __asm__ volatile (".p2align 6");
        