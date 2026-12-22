#ifndef APPS_FACTORY_PULL_ROWS_PULL_ROWS_H
#define APPS_FACTORY_PULL_ROWS_PULL_ROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/proc/proc.h"

enum { PULL_ROWS_TEMPLATES = 9, PULL_ROWS_ENV = 7, PULL_ROWS_TEXT_BYTES = 288 };

typedef struct pull_rows_spec {
    const char *program;
    const char *home;
    const char *config;
} pull_rows_spec;

typedef struct pull_rows {
    char home[PULL_ROWS_TEXT_BYTES];
    char config[PULL_ROWS_TEXT_BYTES];
    const char *environment[PULL_ROWS_ENV];
    procd_program row;
} pull_rows;

_Static_assert(sizeof(pull_rows_spec) == 24, "a pull rows spec is 24 bytes");
_Static_assert(sizeof(pull_rows) == 704, "pull rows is 704 bytes");

extern const char pull_rows_expression[];

bool pull_rows_build(const pull_rows_spec *spec, pull_rows *rows);

#endif
