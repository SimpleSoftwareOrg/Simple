#ifndef LIB_MOD_PASSKEYS_TESTS_PASSKEYS_BENCH_H
#define LIB_MOD_PASSKEYS_TESTS_PASSKEYS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/passkeys.h"
#include "lib/rt/evtest/evtest.h"

enum {
    PASSKEYS_BENCH_ADDED = 4096,
    PASSKEYS_BENCH_USED = 4097,
    PASSKEYS_BENCH_REFUSED = 4098,
    PASSKEYS_BENCH_REMOVED = 4099,
    PASSKEYS_BENCH_OPENED = 4100,
    PASSKEYS_BENCH_KEPT = 4101,
    PASSKEYS_BENCH_ENDED = 4102,
    PASSKEYS_BENCH_PERSON_REMOVED = 4103,
    PASSKEYS_BENCH_TICK = 4104,
    PASSKEYS_BENCH_WAKE = 4105
};

enum { PASSKEYS_BENCH_SECOND = 1000000, PASSKEYS_BENCH_DAY_S = 86400, PASSKEYS_BENCH_ID_BYTES = 16 };

extern const int64_t passkeys_bench_t0;
extern const int64_t passkeys_bench_day_us;
extern const int64_t passkeys_bench_month_us;

__attribute__((warn_unused_result)) bool passkeys_bench_open(bool judge_wakes);
__attribute__((warn_unused_result)) evtest_kit *passkeys_bench_kit(void);
__attribute__((warn_unused_result)) const passkeys_keys *passkeys_bench_keys(void);
__attribute__((warn_unused_result)) const passkeys_sessions *passkeys_bench_sessions(void);
__attribute__((warn_unused_result)) uint32_t passkeys_bench_wake_s(void);
__attribute__((warn_unused_result)) evtest_rc passkeys_bench_step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);

__attribute__((warn_unused_result)) passkeys_id passkeys_bench_id(uint32_t number);
__attribute__((warn_unused_result)) passkeys_added passkeys_bench_adding(uint32_t key, uint32_t person);
__attribute__((warn_unused_result)) evtest_rc passkeys_bench_add_with(const passkeys_added *event, passkeys_id key_id, const char *name);
__attribute__((warn_unused_result)) bool passkeys_bench_add(uint32_t key, uint32_t person);
__attribute__((warn_unused_result)) bool passkeys_bench_remove(uint32_t key, uint32_t person, uint8_t why);
__attribute__((warn_unused_result)) bool passkeys_bench_refuse(uint32_t key, uint32_t times, int64_t time_us);
__attribute__((warn_unused_result)) bool passkeys_bench_sign_in(uint32_t session, uint32_t key, int64_t time_us);
__attribute__((warn_unused_result)) bool passkeys_bench_sign_in_until(uint32_t session, uint32_t key, int64_t time_us, int64_t until_us);
__attribute__((warn_unused_result)) bool passkeys_bench_keep(uint32_t session, int64_t until_us, int64_t time_us);
__attribute__((warn_unused_result)) bool passkeys_bench_end(uint32_t session, uint8_t how);
__attribute__((warn_unused_result)) bool passkeys_bench_remove_person(uint32_t person);
__attribute__((warn_unused_result)) bool passkeys_bench_tick(int64_t time_us);
__attribute__((warn_unused_result)) bool passkeys_bench_signed_in(uint32_t session);
__attribute__((warn_unused_result)) uint32_t passkeys_bench_said(uint32_t session);
__attribute__((warn_unused_result)) uint32_t passkeys_bench_count(uint16_t kind);

#endif
