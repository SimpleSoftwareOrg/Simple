#ifndef LIB_DS_PLACERULE_PLACERULE_H
#define LIB_DS_PLACERULE_PLACERULE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/demand/demand.h"

enum { PLACERULE_AGING_MS = 120000, PLACERULE_GUESS_MS = 120000, PLACERULE_WAIT_MOST_MS = 1073741824, PLACERULE_SPEED_MILLI = 1000 };

static const uint32_t PLACERULE_NO_MACHINE = UINT32_MAX;

typedef struct placerule_job {
    uint32_t number;
    uint32_t processor_ms;
    uint32_t wait_ms;
    uint32_t burst_kib;
    demand_claim claim;
    bool guessed;
} placerule_job;

typedef struct placerule_machine {
    demand_claim size;
    demand_claim booked;
    uint32_t held_space_kib;
    uint32_t burst_kib[2];
    uint32_t running;
    uint32_t speed_milli;
    bool open;
} placerule_machine;

typedef enum {
    PLACERULE_FITS = 0,
    PLACERULE_NOT_OPEN,
    PLACERULE_MEMORY,
    PLACERULE_SPACE,
    PLACERULE_PROCESSOR,
    PLACERULE_DISK,
    PLACERULE_NETWORK
} placerule_reason;

typedef struct placerule_question {
    const placerule_machine *machines;
    uint32_t count;
    placerule_job job;
} placerule_question;

typedef struct placerule_answer {
    uint32_t machine;
    placerule_reason reason;
} placerule_answer;

__attribute__((warn_unused_result)) bool placerule_before(const placerule_job *left, const placerule_job *right);
__attribute__((warn_unused_result)) placerule_reason placerule_fits(const placerule_machine *machine, const placerule_job *job);
__attribute__((warn_unused_result)) placerule_answer placerule_least_loaded(const placerule_question *question);

#endif
