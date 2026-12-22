/* ========================================================================= */
/* src/octopssp/templates/movegens_part1_dispatch_tmpl.h                    */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                      */
/* Standard: C11 (-std=c11) | Target: AMD Zen 5 (znver5)                    */
/*                                                                           */
/* Part 1 of 4 (v4 Aligned): Monolithic Frame Entry, Dispatch Loop & Draining*/
/* Reference Contract: movegens_blueprint.md (Sections 1, 2, 3, 5)           */
/* In-Scope State: picker (move_picker_t*), brd (board_t*), st (state_info_t*)*/
/* Macro DSL Contract: Pure CONCAT(name, PLAYER_COLOR) via macro_utils.h     */
/* ========================================================================= */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wunused-label"

uint16_t PLAYER(octopssp_get_next_move)(move_picker_t* picker, const board_t* brd, state_info_t* st) {
    if (!picker || !brd || !st) return MOVE_NONE;

    static const void* const gen_labels[NUM_GENERATORS] = {
        /* STAGE 2: TACTICAL SUB-GENERATORS (Indices 0..37) */
        &&PLAYER(label_promote_pawns_queens),      /* 0 */
        &&PLAYER(label_promote_pawns_rooks),       /* 1 */
        &&PLAYER(label_promote_pawns_bishops),     /* 2 */
        &&PLAYER(label_promote_pawns_knights),     /* 3 */
        &&PLAYER(label_att_pawns_queens),          /* 4 */
        &&PLAYER(label_att_knights_queens),        /* 5 */
        &&PLAYER(label_att_bishops_queens),        /* 6 */
        &&PLAYER(label_att_rooks_queens),          /* 7 */
        &&PLAYER(label_att_queens_queens),         /* 8 */
        &&PLAYER(label_att_kings_queens),          /* 9 */
        &&PLAYER(label_att_pawns_rooks),           /* 10 */
        &&PLAYER(label_att_knights_rooks),         /* 11 */
        &&PLAYER(label_att_bishops_rooks),         /* 12 */
        &&PLAYER(label_att_rooks_rooks),           /* 13 */
        &&PLAYER(label_att_queens_rooks),          /* 14 */
        &&PLAYER(label_att_kings_rooks),           /* 15 */
        &&PLAYER(label_att_pawns_bishops),         /* 16 */
        &&PLAYER(label_att_knights_bishops),       /* 17 */
        &&PLAYER(label_att_bishops_bishops),       /* 18 */
        &&PLAYER(label_att_rooks_bishops),         /* 19 */
        &&PLAYER(label_att_queens_bishops),        /* 20 */
        &&PLAYER(label_att_kings_bishops),         /* 21 */
        &&PLAYER(label_att_pawns_knights),         /* 22 */
        &&PLAYER(label_att_knights_knights),       /* 23 */
        &&PLAYER(label_att_bishops_knights),       /* 24 */
        &&PLAYER(label_att_rooks_knights),         /* 25 */
        &&PLAYER(label_att_queens_knights),        /* 26 */
        &&PLAYER(label_att_kings_knights),         /* 27 */
        &&PLAYER(label_att_pawns_pawns),           /* 28 */
        &&PLAYER(label_att_passing),               /* 29 */
        &&PLAYER(label_att_knights_pawns),         /* 30 */
        &&PLAYER(label_att_bishops_pawns),         /* 31 */
        &&PLAYER(label_att_rooks_pawns),           /* 32 */
        &&PLAYER(label_att_queens_pawns),          /* 33 */
        &&PLAYER(label_att_kings_pawns),           /* 34 */
        &&PLAYER(label_mov_short_castle),          /* 35 */
        &&PLAYER(label_mov_long_castle),           /* 36 */
        &&PLAYER(label_promote_pawns_sacrifice),   /* 37 */

        /* STAGE 3: QUIET SUB-GENERATORS (Indices 38..63) */
        &&PLAYER(label_mov_pawns_single_safe),     /* 38 */
        &&PLAYER(label_mov_pawns_double_safe),     /* 39 */
        &&PLAYER(label_mov_knights_safe),          /* 40 */
        &&PLAYER(label_mov_bishops_safe),          /* 41 */
        &&PLAYER(label_mov_rooks_safe),            /* 42 */
        &&PLAYER(label_mov_queens_safe),           /* 43 */
        &&PLAYER(label_mov_kings_safe),            /* 44 */

        &&PLAYER(label_mov_pawns_single_neutral),  /* 45 */
        &&PLAYER(label_mov_pawns_double_neutral),  /* 46 */
        &&PLAYER(label_mov_knights_neutral),       /* 47 */
        &&PLAYER(label_mov_bishops_neutral),       /* 48 */
        &&PLAYER(label_mov_rooks_neutral),         /* 49 */
        &&PLAYER(label_mov_queens_neutral),        /* 50 */
        &&PLAYER(label_mov_kings_neutral),         /* 51 */

        &&PLAYER(label_mov_pawns_single_contested),/* 52 */
        &&PLAYER(label_mov_pawns_double_contested),/* 53 */
        &&PLAYER(label_mov_knights_contested),     /* 54 */
        &&PLAYER(label_mov_bishops_contested),     /* 55 */
        &&PLAYER(label_mov_rooks_contested),       /* 56 */
        &&PLAYER(label_mov_queens_contested),      /* 57 */

        &&PLAYER(label_mov_pawns_single_hostile),  /* 58 */
        &&PLAYER(label_mov_pawns_double_hostile),  /* 59 */
        &&PLAYER(label_mov_knights_hostile),       /* 60 */
        &&PLAYER(label_mov_bishops_hostile),       /* 61 */
        &&PLAYER(label_mov_rooks_hostile),         /* 62 */
        &&PLAYER(label_mov_queens_hostile)         /* 63 */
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
