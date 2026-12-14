/* =========================================================================
 * src/octopssp/qtt_impl.h - Perspective-Split Macro Template for Quiescent TT
 * Project: Octopus Ecosystem / OctoPSSP Search Kernel
 * Standard: C11 (-std=c11)
 *
 * Included twice by qtt.h with PLAYER_COLOR defined as white / black.
 * ========================================================================= */

#if defined(PLAYER_COLOR)

/* Specialized Zero-Branching Inlined Probe Interface */
static inline bool PLAYER(octopssp_qtt_probe)(uint64_t zobrist_key, uint16_t* move, int16_t* score, int16_t* static_eval, int8_t* depth, uint8_t* bound, uint8_t gen) {
    return octopssp_qtt_probe_generic(PLAYER(qtt), zobrist_key, move, score, static_eval, depth, bound, gen);
}

/* Specialized Zero-Branching Inlined Write Interface */
static inline void PLAYER(octopssp_qtt_write)(uint64_t zobrist_key, uint16_t move, int16_t score, int16_t static_eval, int8_t depth, uint8_t bound, uint8_t gen) {
    octopssp_qtt_write_generic(PLAYER(qtt), zobrist_key, move, score, static_eval, depth, bound, gen);
}

#endif /* defined(PLAYER_COLOR) */
