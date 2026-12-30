#ifndef LIB_DS_STEPORDER_STEPORDER_H
#define LIB_DS_STEPORDER_STEPORDER_H

#include <stdbool.h>
#include <stdint.h>

enum { STEPORDER_STEPS = 65536, STEPORDER_DIGEST_BYTES = 32 };

typedef struct steporder_digest {
    uint8_t bytes[STEPORDER_DIGEST_BYTES];
} steporder_digest;

typedef struct steporder_step {
    steporder_digest earlier;
    uint32_t expected_ms;
    uint32_t before_first;
    uint32_t before_count;
    bool changed;
    bool first;
} steporder_step;

typedef struct steporder_graph {
    const steporder_step *steps;
    const uint32_t *befores;
    uint32_t step_count;
    uint32_t before_count;
} steporder_graph;

typedef enum {
    STEPORDER_WAITING = 0,
    STEPORDER_READY,
    STEPORDER_GIVEN,
    STEPORDER_RAN,
    STEPORDER_FOUND,
    STEPORDER_SAVED,
    STEPORDER_RED,
    STEPORDER_NOT_RUN
} steporder_state;

typedef struct steporder_row {
    uint64_t chain_ms;
    uint32_t after_first;
    uint32_t after_count;
    uint32_t waits;
    steporder_state state;
    bool first;
    bool needed;
    bool same;
} steporder_row;

_Static_assert(sizeof(steporder_row) == 32, "a row is 32 bytes");

typedef struct steporder_memory {
    steporder_row *rows;
    uint32_t *afters;
    uint32_t *heap;
    uint32_t *work;
    uint32_t after_room;
} steporder_memory;

typedef struct steporder_rule {
    uint32_t places;
    bool stop_at_red;
} steporder_rule;

typedef struct steporder_counts {
    uint32_t ran;
    uint32_t stored;
    uint32_t not_run;
    uint32_t red;
} steporder_counts;

typedef struct steporder {
    steporder_graph graph;
    steporder_memory memory;
    steporder_rule rule;
    steporder_counts counts;
    uint32_t ready;
    uint32_t given;
    uint32_t ended;
    uint32_t work_count;
} steporder;

typedef enum {
    STEPORDER_SORTED = 0,
    STEPORDER_TOO_MANY,
    STEPORDER_NO_PLACE,
    STEPORDER_BAD_BEFORE,
    STEPORDER_NO_ROOM,
    STEPORDER_CIRCLE
} steporder_code;

typedef struct steporder_begun {
    steporder_code code;
    uint32_t step;
} steporder_begun;

typedef enum { STEPORDER_WAIT = 0, STEPORDER_RUN, STEPORDER_OVER } steporder_word;

__attribute__((warn_unused_result)) steporder_begun steporder_begin(steporder *order, const steporder_graph *graph, const steporder_memory *memory,
                                                                    const steporder_rule *rule);
__attribute__((warn_unused_result)) steporder_word steporder_next(steporder *order, uint32_t *step);
__attribute__((warn_unused_result)) bool steporder_ended(steporder *order, uint32_t step, const steporder_digest *result);
__attribute__((warn_unused_result)) bool steporder_found(steporder *order, uint32_t step, const steporder_digest *result);
__attribute__((warn_unused_result)) bool steporder_failed(steporder *order, uint32_t step);
__attribute__((warn_unused_result)) bool steporder_dropped(steporder *order, uint32_t step);
void steporder_stop(steporder *order);

#endif
