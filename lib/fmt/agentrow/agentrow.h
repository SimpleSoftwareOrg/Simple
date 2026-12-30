#ifndef LIB_FMT_AGENTROW_AGENTROW_H
#define LIB_FMT_AGENTROW_AGENTROW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"

enum { AGENTROW_VALUE_MAX = 200, AGENTROW_LIST_MAX = 1280 };

enum {
    AGENTROW_MARKS_MAX = 12,
    AGENTROW_WHENS = 3,
    AGENTROW_LEVELS = 4,
    AGENTROW_PATH_MAX = 64,
    AGENTROW_SESSION_MAX = 64,
    AGENTROW_TEXT_MAX = 4096
};

typedef enum agentrow_sign {
    AGENTROW_NO_SIGN = 0,
    AGENTROW_WORK,
    AGENTROW_ANSWER,
    AGENTROW_LIMIT,
    AGENTROW_LOGIN,
    AGENTROW_FAILED,
    AGENTROW_DONE
} agentrow_sign;

typedef enum agentrow_how { AGENTROW_IS = 0, AGENTROW_HOLDS } agentrow_how;

typedef struct agentrow_when {
    const char *path;
    const char *text;
    agentrow_how how;
} agentrow_when;

typedef struct agentrow_mark {
    agentrow_sign sign;
    agentrow_when when[AGENTROW_WHENS];
    const char *take;
} agentrow_mark;

typedef struct agentrow {
    const char *name;
    const char *program;
    const char *const *start;
    const char *const *go_on;
    const char *const *environment;
    const char *session;
    const agentrow_mark *marks;
    uint32_t mark_count;
} agentrow;

typedef struct agentrow_job {
    core_str_t brief;
    core_str_t model;
    core_str_t settings;
    core_str_t session;
    bool go_on;
} agentrow_job;

typedef struct agentrow_line {
    agentrow_sign sign;
    core_str_t session;
    core_str_t taken;
} agentrow_line;

typedef struct agentrow_scan {
    jpull_t pull;
    const agentrow *row;
    const char *take;
    uint64_t broken;
    uint64_t met;
    size_t depth;
    size_t open;
    size_t level_end[AGENTROW_LEVELS];
    size_t path_len;
    size_t session_len;
    size_t taken_len;
    bool named;
    bool begun;
    char path[AGENTROW_PATH_MAX];
    char session[AGENTROW_SESSION_MAX];
    char taken[AGENTROW_TEXT_MAX];
    char scratch[AGENTROW_TEXT_MAX];
} agentrow_scan;

__attribute__((warn_unused_result)) const agentrow *agentrow_at(uint32_t place);
__attribute__((warn_unused_result)) bool agentrow_words(core_buf_t *into, const agentrow *row, const agentrow_job *job);
__attribute__((warn_unused_result)) bool agentrow_environment(core_buf_t *into, const agentrow *row, const agentrow_job *job);

__attribute__((warn_unused_result)) bool agentrow_begin(agentrow_scan *scan, const agentrow *row);
__attribute__((warn_unused_result)) bool agentrow_feed(agentrow_scan *scan, core_str_t *rest, agentrow_line *line);
__attribute__((warn_unused_result)) bool agentrow_finish(agentrow_scan *scan, agentrow_line *line);

#endif
