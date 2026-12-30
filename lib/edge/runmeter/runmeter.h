#ifndef LIB_EDGE_RUNMETER_RUNMETER_H
#define LIB_EDGE_RUNMETER_RUNMETER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/agentrow/agentrow.h"
#include "lib/fmt/jpull/jpull.h"

enum { RUNMETER_MODEL_MAX = 64, RUNMETER_PATH_MAX = 64, RUNMETER_VALUE_MAX = 64, RUNMETER_SCRATCH = 96, RUNMETER_LEVELS = 4 };

typedef enum { RUNMETER_FRESH = 0, RUNMETER_CACHE_READ, RUNMETER_CACHE_WRITE, RUNMETER_OUT, RUNMETER_KINDS } runmeter_kind;

typedef enum {
    RUNMETER_AT_TYPE = 0,
    RUNMETER_AT_STATE,
    RUNMETER_AT_MODEL,
    RUNMETER_AT_STEP,
    RUNMETER_AT_COST,
    RUNMETER_AT_TOTAL,
    RUNMETER_AT_FRESH,
    RUNMETER_AT_CACHE_READ,
    RUNMETER_AT_CACHE_WRITE,
    RUNMETER_AT_OUT,
    RUNMETER_AT_THINK,
    RUNMETER_PLACES
} runmeter_place;

typedef enum { RUNMETER_WORKED_OUT = 1, RUNMETER_TOLD } runmeter_basis;

typedef enum { RUNMETER_OVER = 0, RUNMETER_ANSWER, RUNMETER_WHOLE, RUNMETER_NO_WHOLE } runmeter_end;

typedef enum { RUNMETER_ABSENT = 0, RUNMETER_TEXT, RUNMETER_NUMBER, RUNMETER_OTHER } runmeter_value_kind;

typedef struct runmeter_price {
    core_str_t model;
    uint64_t above_prompt;
    uint64_t prices[RUNMETER_KINDS];
    uint32_t known;
} runmeter_price;

typedef struct runmeter_past {
    uint64_t steps;
    uint64_t told;
} runmeter_past;

typedef struct runmeter_run {
    const agentrow *row;
    core_str_t model;
    const runmeter_price *prices;
    uint32_t price_count;
    runmeter_past past;
} runmeter_run;

typedef struct runmeter_amount {
    uint64_t answer;
    uint64_t amount;
    runmeter_basis basis;
} runmeter_amount;

typedef struct runmeter_value {
    runmeter_value_kind kind;
    size_t len;
    char bytes[RUNMETER_VALUE_MAX];
} runmeter_value;

typedef struct runmeter_form runmeter_form;

typedef struct runmeter {
    jpull_t pull;
    const runmeter_form *form;
    runmeter_run run;
    uint64_t answers;
    uint64_t unknown;
    uint64_t broken;
    uint64_t told_sum;
    uint64_t total;
    uint64_t steps;
    size_t depth;
    size_t open;
    size_t level_end[RUNMETER_LEVELS];
    size_t path_len;
    size_t model_len;
    bool named;
    bool twice;
    bool begun;
    bool all_told;
    bool over;
    char path[RUNMETER_PATH_MAX];
    char model[RUNMETER_MODEL_MAX];
    char scratch[RUNMETER_SCRATCH];
    runmeter_value values[RUNMETER_PLACES];
} runmeter;

__attribute__((warn_unused_result)) bool runmeter_begin(runmeter *meter, const runmeter_run *run);
__attribute__((warn_unused_result)) bool runmeter_feed(runmeter *meter, core_str_t *rest, runmeter_amount *amount);
__attribute__((warn_unused_result)) runmeter_end runmeter_finish(runmeter *meter, runmeter_amount *amount);
__attribute__((warn_unused_result)) runmeter_past runmeter_past_of(const runmeter *meter);

#endif
