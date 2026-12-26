#ifndef TOOLS_OUTSIDEMARK_OUTSIDEMARK_H
#define TOOLS_OUTSIDEMARK_OUTSIDEMARK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/resilience/catalog/resilience_catalog.h"

enum {
    OUTSIDEMARK_MAX_SETS = 32,
    OUTSIDEMARK_MAX_LINE_BYTES = 256,
    OUTSIDEMARK_FIELD_COUNT = 8,
    OUTSIDEMARK_MICROS_PER_S = 1000000
};

typedef enum outsidemark_rc {
    OUTSIDEMARK_OK = 0,
    OUTSIDEMARK_ARG,
    OUTSIDEMARK_EMPTY,
    OUTSIDEMARK_TOO_LONG,
    OUTSIDEMARK_BAD_MAGIC,
    OUTSIDEMARK_BAD_FIELDS,
    OUTSIDEMARK_BAD_SET,
    OUTSIDEMARK_UNKNOWN_SET,
    OUTSIDEMARK_BAD_OUTCOME,
    OUTSIDEMARK_BAD_NUMBER,
    OUTSIDEMARK_BAD_EQUAL,
    OUTSIDEMARK_UNSOUND
} outsidemark_rc;

typedef struct outsidemark_sets {
    char names[OUTSIDEMARK_MAX_SETS][RESILIENCE_SET_BYTES];
    uint32_t count;
} outsidemark_sets;

typedef struct outsidemark_result {
    resilience_outside_seen seen;
    char bad_set[RESILIENCE_SET_BYTES + 1];
    outsidemark_rc code;
} outsidemark_result;

void outsidemark_sets_init(outsidemark_sets *sets);
bool outsidemark_sets_add(outsidemark_sets *sets, const char *name);
bool outsidemark_sets_has(const outsidemark_sets *sets, const char set[RESILIENCE_SET_BYTES]);
outsidemark_rc outsidemark_read(const outsidemark_sets *sets, const char *line, size_t length,
                                outsidemark_result *result);
const char *outsidemark_rc_name(outsidemark_rc code);
size_t outsidemark_explain(const outsidemark_result *result, char *buffer, size_t room);

#endif
