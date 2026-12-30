#ifndef LIB_MOD_ACTS_TESTS_ACTS_BENCH_H
#define LIB_MOD_ACTS_TESTS_ACTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/acts.h"
#include "lib/mod/acts/tests/acts_people.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"
#include "lib/rt/evtest/evtest.h"

enum {
    ACTS_BENCH_ASKED = 4096,
    ACTS_BENCH_AGREED = 4097,
    ACTS_BENCH_ENDED = 4098,
    ACTS_BENCH_PERSON_ADDED = 4099,
    ACTS_BENCH_OWNER_ACCEPTED = 4100,
    ACTS_BENCH_PERSON_REMOVED = 4101,
    ACTS_BENCH_TEAM_JOINED = 4102,
    ACTS_BENCH_TEAM_LEFT = 4103,
    ACTS_BENCH_KEY_ADDED = 4104,
    ACTS_BENCH_KEY_REMOVED = 4107,
    ACTS_BENCH_TICK = 4111,
    ACTS_BENCH_WAKE = 4112,
    ACTS_BENCH_ACCEPTED = 4113,
    ACTS_BENCH_NOT_COUNTED = 4114
};

enum { ACTS_BENCH_SECOND = 1000000, ACTS_BENCH_MINUTE_S = 60, ACTS_BENCH_HOUR_S = 3600, ACTS_BENCH_DAY_S = 86400 };

enum {
    ACTS_BENCH_ANNA = 1,
    ACTS_BENCH_BEN = 2,
    ACTS_BENCH_CARA = 3,
    ACTS_BENCH_DORA = 4,
    ACTS_BENCH_EMIL = 5,
    ACTS_BENCH_NOBODY = 9,
    ACTS_BENCH_TEAM = 70,
    ACTS_BENCH_OTHER_TEAM = 80
};

extern const int64_t acts_bench_t0;
extern const int64_t acts_bench_minute_us;
extern const int64_t acts_bench_week_us;

__attribute__((warn_unused_result)) bool acts_bench_open(bool judge_wakes);
__attribute__((warn_unused_result)) bool acts_bench_open_with_people(void);
__attribute__((warn_unused_result)) evtest_kit *acts_bench_kit(void);
__attribute__((warn_unused_result)) const acts_waiting *acts_bench_waiting(void);
__attribute__((warn_unused_result)) const acts_open *acts_bench_row(uint64_t act);
__attribute__((warn_unused_result)) acts_rights acts_bench_rights(void);
__attribute__((warn_unused_result)) uint32_t acts_bench_wake_s(void);
__attribute__((warn_unused_result)) evtest_rc acts_bench_step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);

__attribute__((warn_unused_result)) uint32_t acts_bench_key_of(uint32_t person);
__attribute__((warn_unused_result)) bool acts_bench_add_key(uint32_t key, uint32_t person);
__attribute__((warn_unused_result)) bool acts_bench_remove_key(uint32_t key, uint32_t person);
__attribute__((warn_unused_result)) bool acts_bench_add_person(uint32_t person, bool owner, uint32_t keys);
__attribute__((warn_unused_result)) bool acts_bench_remove_person(uint32_t person);
__attribute__((warn_unused_result)) bool acts_bench_add_member(uint32_t person, bool owner);
__attribute__((warn_unused_result)) bool acts_bench_join(uint32_t person, uint32_t project);
__attribute__((warn_unused_result)) bool acts_bench_leave(uint32_t person, uint32_t project);

__attribute__((warn_unused_result)) acts_asked acts_bench_question(uint16_t kind, uint8_t asking_part, uint64_t reference);
__attribute__((warn_unused_result)) uint64_t acts_bench_ask_with(const acts_asked *event, const char *text, const char *scope, int64_t time_us);
__attribute__((warn_unused_result)) uint64_t acts_bench_ask(const acts_asked *event);
__attribute__((warn_unused_result)) acts_agreed acts_bench_yes(uint64_t act, uint32_t person);
__attribute__((warn_unused_result)) bool acts_bench_agree_with(const acts_agreed *event, int64_t time_us);
__attribute__((warn_unused_result)) bool acts_bench_agree(uint64_t act, uint32_t person, int64_t time_us);
__attribute__((warn_unused_result)) bool acts_bench_agreed(uint64_t act);
__attribute__((warn_unused_result)) bool acts_bench_end_with(const acts_ended *event, int64_t time_us);
__attribute__((warn_unused_result)) bool acts_bench_end(uint64_t act, uint8_t how, int64_t time_us);
__attribute__((warn_unused_result)) bool acts_bench_tick(int64_t time_us);
__attribute__((warn_unused_result)) bool acts_bench_heard(uint64_t act, acts_ended *ended);
__attribute__((warn_unused_result)) uint32_t acts_bench_said(uint64_t act);
__attribute__((warn_unused_result)) bool acts_bench_yes_heard(uint64_t act, acts_accepted *accepted);
__attribute__((warn_unused_result)) bool acts_bench_no_heard(uint64_t act, acts_not_counted *refused);
__attribute__((warn_unused_result)) uint32_t acts_bench_why(uint64_t act);
__attribute__((warn_unused_result)) uint32_t acts_bench_count(uint16_t kind);

#endif
