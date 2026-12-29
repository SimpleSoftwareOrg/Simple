#ifndef LIB_DS_RULESTEPS_RULESTEPS_H
#define LIB_DS_RULESTEPS_RULESTEPS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/buildgraph/buildgraph.h"

enum {
    RULESTEPS_CTEST = BUILDGRAPH_TARGETS,
    RULESTEPS_MBEDTLS,
    RULESTEPS_NODES
};

enum {
    RULESTEPS_STEPS = 32768,
    RULESTEPS_BEFORES = 524288,
    RULESTEPS_WORDS = 2048,
    RULESTEPS_OUTPUTS = 4,
    RULESTEPS_TEXT_BYTES = 262144,
    RULESTEPS_RUNS = 200000
};

typedef enum rulesteps_kind {
    RULESTEPS_MAKE = 1,
    RULESTEPS_COMPILE,
    RULESTEPS_PACK,
    RULESTEPS_LINK,
    RULESTEPS_TEST,
    RULESTEPS_FUZZ
} rulesteps_kind;

typedef enum rulesteps_reason {
    RULESTEPS_FINE = 0,
    RULESTEPS_OTHER_KIND,
    RULESTEPS_OTHER_ARGUMENT,
    RULESTEPS_OUTSIDE,
    RULESTEPS_FAULTY,
    RULESTEPS_BELOW
} rulesteps_reason;

typedef struct rulesteps_why {
    core_str_t word;
    uint32_t below;
    rulesteps_reason reason;
} rulesteps_why;

typedef struct rulesteps_step {
    uint32_t kind;
    uint32_t target;
    uint32_t file;
    uint32_t first_before;
    uint32_t before_count;
} rulesteps_step;

typedef struct rulesteps_ask {
    const buildgraph *graph;
    const buildgraph_set *set;
    buildgraph_mode mode;
    uint32_t runs;
} rulesteps_ask;

typedef struct rulesteps {
    rulesteps_ask ask;
    uint32_t step_count;
    uint32_t before_count;
    rulesteps_step steps[RULESTEPS_STEPS];
    uint32_t befores[RULESTEPS_BEFORES];
    uint32_t first[RULESTEPS_NODES];
    uint32_t last[RULESTEPS_NODES];
    rulesteps_why why[BUILDGRAPH_TARGETS];
} rulesteps;

typedef struct rulesteps_work {
    uint32_t stamp;
    uint32_t node_stamp[RULESTEPS_NODES];
    uint32_t file_stamp[BUILDGRAPH_FILES];
    uint32_t public_stamp[BUILDGRAPH_FILES];
    uint32_t stack[RULESTEPS_NODES];
    uint32_t nodes[RULESTEPS_NODES];
    uint32_t files[BUILDGRAPH_FILES];
    uint32_t made[RULESTEPS_NODES];
    uint32_t hidden[BUILDGRAPH_FILES];
    uint32_t node_count;
    uint32_t file_count;
    uint32_t made_count;
    uint32_t hidden_count;
} rulesteps_work;

typedef struct rulesteps_words {
    core_str_t arguments[RULESTEPS_WORDS];
    core_str_t inputs[RULESTEPS_WORDS];
    core_str_t outputs[RULESTEPS_OUTPUTS];
    uint32_t argument_count;
    uint32_t input_count;
    uint32_t output_count;
    uint32_t text_bytes;
    bool full;
    char texts[RULESTEPS_TEXT_BYTES];
} rulesteps_words;

typedef enum rulesteps_code {
    RULESTEPS_MADE = 0,
    RULESTEPS_BAD_ASK,
    RULESTEPS_NOT_CLOSED,
    RULESTEPS_FULL
} rulesteps_code;

__attribute__((warn_unused_result)) rulesteps_code rulesteps_make(rulesteps *steps, const rulesteps_ask *ask, rulesteps_work *work);
__attribute__((warn_unused_result)) bool rulesteps_spell(const rulesteps *steps, uint32_t step, rulesteps_work *work, rulesteps_words *words);
__attribute__((warn_unused_result)) uint32_t rulesteps_hidden(const rulesteps *steps, uint32_t step, rulesteps_work *work);

#endif
