/* ========================================================================= */
/* src/strings.c - Centralized String Catalog Implementation for Octopus     */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                       */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#include "strings.h"
#include <stdio.h>

static const char* const g_string_catalog[MSG_COUNT] = {
#define DEFINE_MSG(id, text) [id] = text,
#include "strings.inc"
#undef DEFINE_MSG
};

const char* strings_get_str(msg_id_t msg_id) {
    if (msg_id < 0 || msg_id >= MSG_COUNT) {
        return "";
    }
    return g_string_catalog[msg_id];
}

void strings_print_msg(msg_id_t msg_id) {
    const char* str = strings_get_str(msg_id);
    if (str && str[0] != '\0') {
        fputs(str, stdout);
    }
}

void strings_print_msg_fmt(msg_id_t msg_id, ...) {
    const char* fmt = strings_get_str(msg_id);
    if (!fmt || fmt[0] == '\0') return;

    va_list args;
    va_start(args, msg_id);
    vprintf(fmt, args);
    va_end(args);
}
