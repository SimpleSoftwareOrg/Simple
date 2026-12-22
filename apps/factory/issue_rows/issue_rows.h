#ifndef APPS_FACTORY_ISSUE_ROWS_ISSUE_ROWS_H
#define APPS_FACTORY_ISSUE_ROWS_ISSUE_ROWS_H

#include <stdbool.h>

#include "apps/factory/brief_rows/brief_rows.h"
#include "lib/drv/proc/proc.h"

enum { ISSUE_ROWS_TEMPLATES = 14, ISSUE_ROWS_LABEL = 7, ISSUE_ROWS_LABEL_MAX = 48 };

typedef struct issue_rows_spec {
    const char *github;
    const char *home;
    const char *config;
    const char *label;
} issue_rows_spec;

typedef struct issue_rows {
    char home[BRIEF_ROWS_TEXT_BYTES];
    char config[BRIEF_ROWS_TEXT_BYTES];
    const char *environment[BRIEF_ROWS_GH_ENV];
    procd_template templates[ISSUE_ROWS_TEMPLATES];
    procd_program row;
} issue_rows;

extern const char issue_rows_name[];
extern const char issue_rows_label[];

bool issue_rows_build(const issue_rows_spec *spec, issue_rows *rows);

#endif
