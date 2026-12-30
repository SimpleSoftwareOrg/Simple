#ifndef APPS_FACTORY_SAID_ROWS_SAID_ROWS_H
#define APPS_FACTORY_SAID_ROWS_SAID_ROWS_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/drv/proc/proc.h"

enum { SAID_ROWS_TEMPLATES = 3, SAID_ROWS_ENV = 1, SAID_ROWS_PATH_MAX = 256, SAID_ROWS_TEXT_BYTES = SAID_ROWS_PATH_MAX + 2 };

typedef struct said_rows_spec {
    const char *said;
    const char *key_file;
    const char *blobs;
} said_rows_spec;

typedef struct said_rows {
    char blob_prefix[SAID_ROWS_TEXT_BYTES];
    procd_template templates[SAID_ROWS_TEMPLATES];
    procd_program row;
} said_rows;

extern const char said_rows_program[];

__attribute__((warn_unused_result)) bool said_rows_beside(const char *scan, char *into, size_t cap);
__attribute__((warn_unused_result)) bool said_rows_build(const said_rows_spec *spec, said_rows *rows);

#endif
