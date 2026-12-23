/* ========================================================================= */
/* src/literals.c - Centralized String Literals Catalog Implementation      */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                       */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#include "literals.h"
#include <stdio.h>

static const char* const g_string_catalog[STR_COUNT] = {
#define DEFINE_STR(id, text) [id] = text,
#include "literals-en.inc"
#undef DEFINE_STR
};

const char* literals_get_str(str_id_t str_id) {
    if (str_id < 0 || str_id >= STR_COUNT) {
        return "";
    }
    return g_string_catalog[str_id];
}

void literals_print_str(str_id_t str_id) {
    const char* str = literals_get_str(str_id);
    if (str && *str != '\0') {
        fputs(str, stdout);
        fflush(stdout);
    }
}

void literals_print_str_fmt(str_id_t str_id, ...) {
    const char* fmt = literals_get_str(str_id);
    if (!fmt || *fmt == '\0') return;

    va_list args;
    va_start(args, str_id);
    vprintf(fmt, args);
    va_end(args);
    fflush(stdout);
}
