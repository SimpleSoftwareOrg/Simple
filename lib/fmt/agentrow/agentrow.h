#ifndef LIB_FMT_AGENTROW_AGENTROW_H
#define LIB_FMT_AGENTROW_AGENTROW_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { AGENTROW_VALUE_MAX = 200, AGENTROW_LIST_MAX = 1280 };

typedef struct agentrow {
    const char *name;
    const char *program;
    const char *const *start;
    const char *const *go_on;
    const char *const *environment;
} agentrow;

typedef struct agentrow_job {
    core_str_t brief;
    core_str_t model;
    core_str_t settings;
    core_str_t session;
    bool go_on;
} agentrow_job;

const agentrow *agentrow_at(uint32_t place);
bool agentrow_words(core_buf_t *into, const agentrow *row, const agentrow_job *job);
bool agentrow_environment(core_buf_t *into, const agentrow *row, const agentrow_job *job);

#endif
