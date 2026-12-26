#ifndef TOOLS_LAKE_PLACEREPLAY_PLACEREPLAY_PLAY_H
#define TOOLS_LAKE_PLACEREPLAY_PLACEREPLAY_PLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/costbook/costbook.h"
#include "lib/sim/placesim/placesim.h"
#include "tools/lake/placereplay/placereplay_read.h"

enum { PLACEREPLAY_ROWS = 4096, PLACEREPLAY_RESULTS = 13, PLACEREPLAY_LINE_BYTES = 1024, PLACEREPLAY_MOST = 1000 };

typedef enum { PLACEREPLAY_FIXED = 0, PLACEREPLAY_STATISTICS, PLACEREPLAY_TRUE_SPACE, PLACEREPLAY_ALL_TRUE, PLACEREPLAY_GUESSES } placereplay_guess;

typedef enum { PLACEREPLAY_FIRST_FIT = 0, PLACEREPLAY_LEAST_LOADED, PLACEREPLAY_RULES } placereplay_rule;

typedef struct placereplay_input {
    const placereplay_machines *machines;
    const placereplay_classes *classes;
    const placereplay_jobs *jobs;
    uint32_t copies;
    uint32_t seeds;
} placereplay_input;

typedef struct placereplay_out {
    void *context;
    bool (*write)(void *context, const char *text, size_t length);
} placereplay_out;

typedef struct placereplay_laid {
    uint64_t asked_ms;
    uint64_t kind;
    uint32_t number;
    uint32_t row;
} placereplay_laid;

typedef struct placereplay_answer {
    demand value;
    costbook_source source;
    uint32_t allowed_memory_kib;
    uint32_t allowed_space_kib;
    bool guessed;
} placereplay_answer;

typedef struct placereplay_total {
    uint64_t figures[PLACEREPLAY_RESULTS];
} placereplay_total;

typedef struct placereplay_goal {
    int64_t faster_percent;
    int64_t more_stopped;
    bool reached;
} placereplay_goal;

typedef struct placereplay {
    const placereplay_input *input;
    const placereplay_out *decisions;
    placereplay_guess guess;
    uint32_t count;
    uint32_t left_out;
    uint32_t ends;
    uint64_t pushed_out;
    bool written;
    demand_claim largest;
    placesim_machine machines[PLACEREPLAY_MACHINES];
    placesim_job jobs[PLACEREPLAY_JOBS];
    placereplay_laid laid[PLACEREPLAY_JOBS];
    placereplay_answer answers[PLACEREPLAY_JOBS];
    costbook_row rows[PLACEREPLAY_ROWS];
    placesim sim;
    placereplay_total totals[PLACEREPLAY_GUESSES][PLACEREPLAY_RULES];
    uint32_t slower[PLACEREPLAY_GUESSES];
    char line[PLACEREPLAY_LINE_BYTES];
} placereplay;

typedef struct placereplay_request {
    const char *machines;
    const char *classes;
    const char *jobs;
    const char *decisions;
    uint32_t copies;
    uint32_t seeds;
} placereplay_request;

typedef enum { PLACEREPLAY_OK = 0, PLACEREPLAY_E_LIMIT, PLACEREPLAY_E_WRITE } placereplay_rc;

bool placereplay_request_of(int count, char *const *arguments, placereplay_request *request);
bool placereplay_lay(placereplay *work, const placereplay_input *input, uint32_t seed);
placereplay_rc placereplay_run(placereplay *work, placereplay_guess guess, placereplay_rule rule, placereplay_total *total);
placereplay_goal placereplay_goal_of(const placereplay_total *old, const placereplay_total *new_rule);
placereplay_rc placereplay_play(placereplay *work, const placereplay_input *input, const placereplay_out *table,
                                const placereplay_out *decisions);

#endif
