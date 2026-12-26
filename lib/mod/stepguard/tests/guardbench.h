#ifndef LIB_MOD_STEPGUARD_TESTS_GUARDBENCH_H
#define LIB_MOD_STEPGUARD_TESTS_GUARDBENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/stepguard/stepguard.h"
#include "lib/mod/stepguard/tests/guardbench_refuser.h"
#include "lib/rt/evtest/evtest.h"

enum { GUARDBENCH_SECOND_US = 1000000, GUARDBENCH_REFUSER = 1, GUARDBENCH_SYSTEM = 3 };

typedef struct guardbench_seen {
    uint32_t many;
    uint32_t quiet;
    stepguard_many last_many;
    stepguard_quiet last_quiet;
} guardbench_seen;

extern guardbench_seen guardbench_told;
extern evtest_kit guardbench_kit;
extern int64_t guardbench_now_us;

bool guardbench_open(uint32_t limit);
bool guardbench_begin(void);
bool guardbench_start(void);
bool guardbench_tick(uint32_t missed);
bool guardbench_minutes(uint32_t count);
bool guardbench_seconds(uint32_t count);
bool guardbench_refuse(uint16_t ask, guardbench_act act);
bool guardbench_refuse_often(uint16_t ask, uint32_t count);
bool guardbench_refuse_tick(uint32_t missed);
evtest_rc guardbench_fold(uint16_t kind, const void *payload, uint32_t bytes);
const stepguard_counts *guardbench_counts(void);
const stepguard_row *guardbench_row(uint16_t ask);
uint32_t guardbench_recent(uint16_t ask);

#endif
