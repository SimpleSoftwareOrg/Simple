#ifndef APPS_FACTORY_PUBLISH_ROWS_PUBLISH_ROWS_H
#define APPS_FACTORY_PUBLISH_ROWS_PUBLISH_ROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/proc/proc.h"

enum {
    PUBLISH_ROWS_COUNT = 9,
    PUBLISH_ROWS_TEMPLATES = 21,
    PUBLISH_ROWS_TEXT_BYTES = 320,
    PUBLISH_ROWS_PUSH_ENV = 8,
    PUBLISH_ROWS_GH_ENV = 7,
    PUBLISH_ROWS_DIFF_ENV = 6
};

typedef enum publish_rows_index {
    PUBLISH_ROWS_REF = 0,
    PUBLISH_ROWS_APPLY = 1,
    PUBLISH_ROWS_COMMIT = 2,
    PUBLISH_ROWS_PUSH = 3,
    PUBLISH_ROWS_FIND = 4,
    PUBLISH_ROWS_MAKE = 5,
    PUBLISH_ROWS_DIFF = 6,
    PUBLISH_ROWS_FETCH = 7,
    PUBLISH_ROWS_FETCHED = 8
} publish_rows_index;

typedef struct publish_rows_spec {
    const char *git;
    const char *hub;
    const char *blobs;
    const char *home;
    const char *config;
    const char *bare;
    const char *repository;
} publish_rows_spec;

typedef struct publish_rows {
    char blobs[PUBLISH_ROWS_TEXT_BYTES];
    char helper[PUBLISH_ROWS_TEXT_BYTES];
    char home[PUBLISH_ROWS_TEXT_BYTES];
    char config[PUBLISH_ROWS_TEXT_BYTES];
    char url[PUBLISH_ROWS_TEXT_BYTES];
    char pulls[PUBLISH_ROWS_TEXT_BYTES];
    char branch[PUBLISH_ROWS_TEXT_BYTES];
    const char *push_environment[PUBLISH_ROWS_PUSH_ENV];
    const char *hub_environment[PUBLISH_ROWS_GH_ENV];
    const char *diff_environment[PUBLISH_ROWS_DIFF_ENV];
    procd_template templates[PUBLISH_ROWS_COUNT][PUBLISH_ROWS_TEMPLATES];
    procd_program rows[PUBLISH_ROWS_COUNT];
} publish_rows;

extern const char *const publish_rows_programs[PUBLISH_ROWS_COUNT];

__attribute__((warn_unused_result)) bool publish_rows_build(const publish_rows_spec *spec, publish_rows *rows);

#endif
