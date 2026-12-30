#ifndef TOOLS_LAKE_PLACEGROW_PLACEGROW_H
#define TOOLS_LAKE_PLACEGROW_PLACEGROW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "tools/lake/placereplay/placereplay_play.h"
#include "tools/lake/placereplay/placereplay_read.h"

enum {
    PLACEGROW_LOADS = 5,
    PLACEGROW_RECORDED_LOAD = 0,
    PLACEGROW_CHOICES = 16,
    PLACEGROW_CHANGES = 64,
    PLACEGROW_LINE_BYTES = 1024,
    PLACEGROW_MACHINE_LINE_BYTES = 384,
    PLACEGROW_SMALL_PERCENT = 5,
    PLACEGROW_BIG_PERCENT = 20
};

typedef enum {
    PLACEGROW_MEAN = 0,
    PLACEGROW_NINETY,
    PLACEGROW_SHORT_MEAN,
    PLACEGROW_SHORT_NINETY,
    PLACEGROW_LONGEST_WAIT,
    PLACEGROW_STOPPED,
    PLACEGROW_NOT_ENDED,
    PLACEGROW_ENDED,
    PLACEGROW_BEFORE,
    PLACEGROW_AFTER,
    PLACEGROW_FIGURES
} placegrow_figure;

typedef struct placegrow_sum {
    uint64_t whole[PLACEGROW_FIGURES];
    uint64_t rest[PLACEGROW_FIGURES];
} placegrow_sum;

typedef enum {
    PLACEGROW_ADD = 0,
    PLACEGROW_MEMORY,
    PLACEGROW_PROCESSORS,
    PLACEGROW_DISK,
    PLACEGROW_KINDS
} placegrow_kind;

typedef enum {
    PLACEGROW_REFUSE_NONE = 0,
    PLACEGROW_REFUSE_SYNTAX,
    PLACEGROW_REFUSE_NAME,
    PLACEGROW_REFUSE_RESERVED,
    PLACEGROW_REFUSE_CHANGE,
    PLACEGROW_REFUSE_UNKNOWN_MACHINE,
    PLACEGROW_REFUSE_DUPLICATE_MACHINE,
    PLACEGROW_REFUSE_TOO_MANY_MACHINES,
    PLACEGROW_REFUSE_TOO_MANY_CHOICES,
    PLACEGROW_REFUSE_TOO_MANY_CHANGES,
    PLACEGROW_REFUSE_FACTOR,
    PLACEGROW_REFUSE_OVERFLOW
} placegrow_refuse;

typedef struct placegrow_change {
    uint32_t choice_index;
    placegrow_kind kind;
    uint32_t machine_index;
    uint32_t factor;
    placereplay_machine added;
} placegrow_change;

typedef struct placegrow_choices {
    uint32_t choice_count;
    uint32_t change_count;
    core_str_t names[PLACEGROW_CHOICES];
    placegrow_change changes[PLACEGROW_CHANGES];
    placereplay_machines built[PLACEGROW_CHOICES];
    placereplay_machines scratch;
    placegrow_refuse refuse;
    char machine_text[PLACEGROW_MACHINE_LINE_BYTES];
} placegrow_choices;

typedef struct placegrow_row {
    uint64_t mean_ms;
    uint64_t ninety_ms;
    uint64_t short_mean_ms;
    uint64_t short_ninety_ms;
    uint64_t longest_wait_ms;
    uint64_t stopped;
    uint64_t not_ended;
    uint64_t ended_sum;
    uint64_t before_sum_ms;
    uint64_t after_sum_ms;
} placegrow_row;

typedef struct placegrow_verdict {
    int64_t gain_percent;
    int64_t more_ended;
    bool brings_nothing;
    uint32_t first_twenty_load;
} placegrow_verdict;

typedef struct placegrow_request {
    const char *machines;
    const char *classes;
    const char *jobs;
    const char *choices;
    uint32_t seeds;
} placegrow_request;

typedef struct placegrow {
    placereplay replay;
    placegrow_row today[PLACEGROW_LOADS];
    placegrow_row rows[PLACEGROW_CHOICES][PLACEGROW_LOADS];
    placegrow_verdict verdicts[PLACEGROW_CHOICES];
    placegrow_sum sums[PLACEGROW_CHOICES + 1];
    uint64_t today_answers[PLACEREPLAY_JOBS];
    uint32_t left_out;
    char line[PLACEGROW_LINE_BYTES];
} placegrow;

typedef enum { PLACEGROW_OK = 0, PLACEGROW_E_LIMIT, PLACEGROW_E_WRITE } placegrow_rc;

bool placegrow_request_of(int count, char *const *arguments, placegrow_request *request);
uint32_t placegrow_read_choices(core_str_t text, const placereplay_machines *base, placegrow_choices *choices);
const char *placegrow_refuse_text(placegrow_refuse reason);
int64_t placegrow_percent_of(uint64_t base_ms, uint64_t choice_ms);
placegrow_verdict placegrow_judge_of(const placegrow_row *today, const placegrow_row *choice);
placegrow_rc placegrow_run(placegrow *work, const placereplay_input *base, const placegrow_choices *choices,
                           const placereplay_out *out);

#endif
