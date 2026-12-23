/* ========================================================================= */
/* src/strings.h - Centralized String Catalog Header for Octopus Ecosystem   */
/* Project: Octopus Ecosystem / OctoPSSP Search Kernel                       */
/* Standard: C11 (-std=c11)                                                  */
/* ========================================================================= */

#ifndef OCTOPUS_STRINGS_H
#define OCTOPUS_STRINGS_H

#include <stdarg.h>
#include <stdbool.h>

#ifndef OCTOPUS_BUILD_TAG
#define OCTOPUS_BUILD_TAG "dist-b0-0000.000"
#endif

typedef enum {
#define DEFINE_MSG(id, text) id,
#include "strings.inc"
#undef DEFINE_MSG

    /* Array Bounds Guard */
    MSG_COUNT
} msg_id_t;

/* Retrieves raw string literal pointer by message ID */
const char* strings_get_str(msg_id_t msg_id);

/* Directly prints plain message string to standard output */
void strings_print_msg(msg_id_t msg_id);

/* Formatted message printer supporting printf-style arguments */
void strings_print_msg_fmt(msg_id_t msg_id, ...);

#endif /* OCTOPUS_STRINGS_H */
