#ifndef APPS_FACTORY_BRIEF_ROWS_BRIEF_ROWS_H
#define APPS_FACTORY_BRIEF_ROWS_BRIEF_ROWS_H

#include <stdbool.h>

#include "lib/drv/proc/proc.h"

enum {
    BRIEF_ROWS_ISSUE = 0,
    BRIEF_ROWS_HEAD = 1,
    BRIEF_ROWS_RULES = 2,
    BRIEF_ROWS_PUT = 3,
    BRIEF_ROWS_GUARD = 4,
    BRIEF_ROWS_COUNT = 5,
    BRIEF_ROWS_TEXT_BYTES = 288,
    BRIEF_ROWS_QUESTION_BYTES = 2048,
    BRIEF_ROWS_PEOPLE = 8,
    BRIEF_ROWS_LOGIN_BYTES = 39,
    BRIEF_ROWS_QUESTION = 5,
    BRIEF_ROWS_CARD = 7,
    BRIEF_ROWS_GH_FIXED = 5,
    BRIEF_ROWS_GH_ENV = 7,
    BRIEF_ROWS_INSTALL_ENV = 2,
    BRIEF_ROWS_ISSUE_TEMPLATES = 8,
    BRIEF_ROWS_HEAD_TEMPLATES = 3,
    BRIEF_ROWS_RULES_TEMPLATES = 5,
    BRIEF_ROWS_PUT_TEMPLATES = 4,
    BRIEF_ROWS_GUARD_TEMPLATES = 3,
    BRIEF_ROWS_PUT_SOURCE = 2
};

typedef struct brief_rows_spec {
    const char *github;
    const char *git;
    const char *install;
    const char *home;
    const char *config;
    const char *blobs;
    const char *repository;
    const char *people;
} brief_rows_spec;

typedef struct brief_rows {
    char home[BRIEF_ROWS_TEXT_BYTES];
    char config[BRIEF_ROWS_TEXT_BYTES];
    char blob_prefix[BRIEF_ROWS_TEXT_BYTES];
    char question[BRIEF_ROWS_QUESTION_BYTES];
    char card[BRIEF_ROWS_QUESTION_BYTES];
    const char *environment[BRIEF_ROWS_GH_ENV];
    procd_template issue[BRIEF_ROWS_ISSUE_TEMPLATES];
    procd_template put[BRIEF_ROWS_PUT_TEMPLATES];
    procd_program rows[BRIEF_ROWS_COUNT];
} brief_rows;

_Static_assert(BRIEF_ROWS_GH_ENV == BRIEF_ROWS_GH_FIXED + 2, "gh gets HOME and GH_CONFIG_DIR besides the fixed five");
_Static_assert(BRIEF_ROWS_GH_ENV <= PROCD_ENV_MAX, "the driver takes the gh environment");

extern const char *const brief_rows_names[BRIEF_ROWS_COUNT];
extern const char *const brief_rows_gh_environment[BRIEF_ROWS_GH_FIXED];
extern const char *const brief_rows_install_environment[BRIEF_ROWS_INSTALL_ENV];

__attribute__((warn_unused_result)) bool brief_rows_people_ok(const char *people);
__attribute__((warn_unused_result)) bool brief_rows_spec_ok(const brief_rows_spec *spec);
__attribute__((warn_unused_result)) bool brief_rows_build(const brief_rows_spec *spec, brief_rows *rows);

#endif
