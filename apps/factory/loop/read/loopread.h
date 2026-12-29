#ifndef APPS_FACTORY_LOOP_READ_LOOPREAD_H
#define APPS_FACTORY_LOOP_READ_LOOPREAD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { LOOPREAD_ROWS = 256, LOOPREAD_HASH_BYTES = 8, LOOPREAD_FIRST_PROJECT = 1 };

typedef struct loopread_row {
    uint64_t run;
    uint64_t issue;
    uint64_t project;
    uint64_t pull;
    core_str_t pull_state;
    bool conflict;
    bool works;
} loopread_row;

typedef struct loopread_rows {
    loopread_row row[LOOPREAD_ROWS];
    uint32_t count;
} loopread_rows;

typedef struct loopread_view {
    core_str_t state;
    core_str_t cause;
    core_str_t outcome;
    core_str_t base;
    core_str_t unfinished;
    core_str_t patch;
    core_str_t tokens;
    core_str_t hash;
    uint64_t bytes;
    uint64_t pull;
    uint64_t seconds;
    bool can_discard;
    bool pull_open;
    bool not_ready;
    bool untold;
    bool agent;
} loopread_view;

__attribute__((warn_unused_result)) bool loopread_working(core_str_t word);
__attribute__((warn_unused_result)) uint32_t loopread_count_working(core_str_t text);
__attribute__((warn_unused_result)) bool loopread_runs(core_str_t text, uint64_t project, loopread_rows *rows);
void loopread_run(core_str_t text, loopread_view *view);

#endif
