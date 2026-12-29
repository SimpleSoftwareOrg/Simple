#ifndef APPS_FACTORY_PULL_ROWS_PULL_ROWS_H
#define APPS_FACTORY_PULL_ROWS_PULL_ROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/proc/proc.h"

enum { PULL_ROWS_TEMPLATES = 9, PULL_ROWS_REPOSITORY = 4, PULL_ROWS_ENV = 7, PULL_ROWS_TEXT_BYTES = 288 };

typedef struct pull_rows_spec {
    const char *program;
    const char *home;
    const char *config;
    const char *repository;
} pull_rows_spec;

typedef struct pull_rows {
    char home[PULL_ROWS_TEXT_BYTES];
    char config[PULL_ROWS_TEXT_BYTES];
    const char *environment[PULL_ROWS_ENV];
    procd_template templates[PULL_ROWS_TEMPLATES];
    procd_program row;
} pull_rows;

_Static_assert(sizeof(pull_rows_spec) == 32, "a pull rows spec is 32 bytes");
_Static_assert(sizeof(pull_rows) == 920, "pull rows is 920 bytes");

extern const char pull_rows_expression[];

__attribute__((warn_unused_result)) bool pull_rows_build(const pull_rows_spec *spec, pull_rows *rows);

#endif
