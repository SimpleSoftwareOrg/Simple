#ifndef LIB_MOD_LOOKS_TESTS_LOOKS_BENCH_H
#define LIB_MOD_LOOKS_TESTS_LOOKS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/looks/looks.h"
#include "lib/mod/looks/tests/looks_bench_modules.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/rt/evtest/evtest.h"

enum {
    LOOKS_BENCH_ASKED = 4096,
    LOOKS_BENCH_NOTED = 4097,
    LOOKS_BENCH_ADDED = 4098,
    LOOKS_BENCH_ACCEPTED = 4099,
    LOOKS_BENCH_REMOVED = 4100,
    LOOKS_BENCH_JOINED = 4101
};

enum { LOOKS_BENCH_ANNA = 1, LOOKS_BENCH_BEN = 2, LOOKS_BENCH_CARA = 3, LOOKS_BENCH_NOBODY = 9 };

enum { LOOKS_BENCH_STEP_BYTES = 32768, LOOKS_BENCH_ADDED_BYTES = sizeof(people_person_added) + 1, LOOKS_BENCH_INPUTS = 5 };

extern const int64_t looks_bench_t0;
extern const int64_t looks_bench_day_us;
extern const ev_subsystem looks_bench_subsystem;
extern const ev_kind_ref looks_bench_inputs[LOOKS_BENCH_INPUTS];

__attribute__((warn_unused_result)) bool looks_bench_open(void);
__attribute__((warn_unused_result)) bool looks_bench_open_with_people(void);
__attribute__((warn_unused_result)) evtest_kit *looks_bench_kit(void);
__attribute__((warn_unused_result)) const looks_day *looks_bench_day(void);
__attribute__((warn_unused_result)) const people_members *looks_bench_members(void);
void looks_bench_forget(void);
__attribute__((warn_unused_result)) evtest_rc looks_bench_step(const evtest_event *event);

void looks_bench_pack_person(unsigned char *payload, uint32_t person);
__attribute__((warn_unused_result)) bool looks_bench_add(uint32_t person, bool owner);
__attribute__((warn_unused_result)) bool looks_bench_remove(uint32_t person);
__attribute__((warn_unused_result)) bool looks_bench_crowd_asks(uint32_t person, uint32_t count, int64_t time_us);

__attribute__((warn_unused_result)) looks_asked looks_bench_question(uint32_t person, uint64_t event);
__attribute__((warn_unused_result)) bool looks_bench_noted(uint32_t index, looks_noted *noted);
__attribute__((warn_unused_result)) uint32_t looks_bench_answer(const looks_asked *asked, int64_t time_us);
__attribute__((warn_unused_result)) uint32_t looks_bench_open_many(uint32_t person, uint32_t count, int64_t time_us);
__attribute__((warn_unused_result)) uint32_t looks_bench_opened(uint32_t person);

#endif
