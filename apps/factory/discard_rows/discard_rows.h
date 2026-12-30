#ifndef APPS_FACTORY_DISCARD_ROWS_DISCARD_ROWS_H
#define APPS_FACTORY_DISCARD_ROWS_DISCARD_ROWS_H

#include <stdbool.h>

#include "lib/drv/proc/proc.h"

enum { DISCARD_ROWS_COUNT = 4, DISCARD_ROWS_TEMPLATES = 4, DISCARD_ROWS_ENV = 2, DISCARD_ROWS_TEXT_BYTES = 288 };

typedef struct discard_rows_spec {
    const char *remove;
    const char *work;
} discard_rows_spec;

typedef struct discard_rows {
    char prefixes[DISCARD_ROWS_COUNT][DISCARD_ROWS_TEXT_BYTES];
    procd_template templates[DISCARD_ROWS_COUNT][DISCARD_ROWS_TEMPLATES];
    procd_program rows[DISCARD_ROWS_COUNT];
} discard_rows;

extern const char *const discard_rows_environment[DISCARD_ROWS_ENV];

__attribute__((warn_unused_result)) bool discard_rows_build(const discard_rows_spec *spec, discard_rows *rows);

#endif
