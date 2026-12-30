#ifndef LIB_DS_GROWTHRULE_GROWTHRULE_H
#define LIB_DS_GROWTHRULE_GROWTHRULE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    GROWTHRULE_MEMORY = 0,
    GROWTHRULE_PROCESSOR,
    GROWTHRULE_DISK,
    GROWTHRULE_NETWORK,
    GROWTHRULE_NO_DIMENSION
} growthrule_dimension;

enum {
    GROWTHRULE_DIMENSIONS = GROWTHRULE_NO_DIMENSION,
    GROWTHRULE_DAYS = 14,
    GROWTHRULE_SLOPES = 91,
    GROWTHRULE_SOON_HOURS = 168,
    GROWTHRULE_BOOKED_MOST_MILLI = 1000000
};

static const uint32_t GROWTHRULE_UNKNOWN = UINT32_MAX;
static const uint64_t GROWTHRULE_NOT_STARTED = UINT64_MAX;
static const uint64_t GROWTHRULE_NEVER = UINT64_MAX;

typedef enum { GROWTHRULE_NO_STATEMENT = 0, GROWTHRULE_ENOUGH, GROWTHRULE_SHORT, GROWTHRULE_FULL_SOON } growthrule_verdict;

typedef struct growthrule_rule {
    uint32_t short_ms;
    uint32_t enough_ms;
    uint32_t minutes;
    uint32_t least_jobs;
} growthrule_rule;

typedef struct growthrule_job {
    uint64_t asked_ms;
    uint64_t started_ms;
    uint64_t held_ms[GROWTHRULE_DIMENSIONS];
    bool fits_empty;
} growthrule_job;

typedef struct growthrule_waits {
    uint64_t jobs;
    uint64_t wait_ms;
    uint64_t held_ms[GROWTHRULE_DIMENSIONS];
} growthrule_waits;

typedef struct growthrule_hour {
    const growthrule_waits *minutes;
    uint32_t count;
    uint32_t booked_milli;
    growthrule_waits waiting;
} growthrule_hour;

typedef struct growthrule_now {
    uint64_t jobs;
    uint64_t mean_ms;
    growthrule_verdict verdict;
    growthrule_dimension dimension;
    uint32_t booked_milli;
} growthrule_now;

typedef struct growthrule_hours {
    const uint32_t *booked_milli;
    uint32_t count;
    uint32_t full_milli;
} growthrule_hours;

typedef struct growthrule_table {
    int64_t days[GROWTHRULE_DAYS];
    int64_t sorted[GROWTHRULE_SLOPES];
    uint32_t count;
} growthrule_table;

typedef struct growthrule_ahead {
    uint64_t hours_left;
    uint64_t level_milli;
    growthrule_verdict verdict;
} growthrule_ahead;

__attribute__((warn_unused_result)) growthrule_rule growthrule_usual(void);
void growthrule_add_job(growthrule_waits *waits, const growthrule_job *job, uint64_t now_ms);
__attribute__((warn_unused_result)) growthrule_now growthrule_now_of(const growthrule_rule *rule, const growthrule_hour *hour, growthrule_verdict before);
__attribute__((warn_unused_result)) growthrule_ahead growthrule_ahead_of(growthrule_table *table, const growthrule_hours *hours);

#endif
