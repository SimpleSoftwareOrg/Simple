#ifndef APPS_FACTORY_LIST_ROWS_LIST_ROWS_H
#define APPS_FACTORY_LIST_ROWS_LIST_ROWS_H

#include <stdbool.h>

#include "apps/factory/brief_rows/brief_rows.h"
#include "lib/drv/proc/proc.h"

enum { LIST_ROWS_TEMPLATES = 14, LIST_ROWS_REPOSITORY = 3, LIST_ROWS_LABEL = 7, LIST_ROWS_LABEL_MAX = 48 };

typedef struct list_rows_spec {
    const char *github;
    const char *home;
    const char *config;
    const char *label;
    const char *repository;
} list_rows_spec;

typedef struct list_rows {
    char home[BRIEF_ROWS_TEXT_BYTES];
    char config[BRIEF_ROWS_TEXT_BYTES];
    const char *environment[BRIEF_ROWS_GH_ENV];
    procd_template templates[LIST_ROWS_TEMPLATES];
    procd_program row;
} list_rows;

extern const char list_rows_name[];
extern const char list_rows_label[];

__attribute__((warn_unused_result)) bool list_rows_label_ok(const char *label);
__attribute__((warn_unused_result)) bool list_rows_build(const list_rows_spec *spec, list_rows *rows);

#endif
