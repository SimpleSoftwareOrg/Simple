#ifndef LIB_MOD_KEYRING_TESTS_KEYRING_BENCH_H
#define LIB_MOD_KEYRING_TESTS_KEYRING_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/keyring/keyring.h"
#include "lib/rt/evtest/evtest.h"

enum {
    KEYRING_BENCH_KEY_CHANGED = 4096,
    KEYRING_BENCH_KEY_USED = 4097,
    KEYRING_BENCH_KEY_STALE = 4098,
    KEYRING_BENCH_OPENER_ASKED = 4099,
    KEYRING_BENCH_OPENER_ADDED = 4100,
    KEYRING_BENCH_OPENER_REMOVED = 4101,
    KEYRING_BENCH_LOCK_WANTED = 4102,
    KEYRING_BENCH_LOCKED = 4103,
    KEYRING_BENCH_NOT_LOCKED = 4104,
    KEYRING_BENCH_COPIED = 4105,
    KEYRING_BENCH_ACT_ASKED = 4106,
    KEYRING_BENCH_ACT_ENDED = 4107,
    KEYRING_BENCH_ACT_ACCEPTED = 4108,
    KEYRING_BENCH_TICK = 4109,
    KEYRING_BENCH_WAKE = 4110
};

enum { KEYRING_BENCH_SECOND = 1000000, KEYRING_BENCH_OWNER = 1, KEYRING_BENCH_PUBLIC = 40, KEYRING_BENCH_NAME = 5 };

extern const int64_t keyring_bench_t0;

__attribute__((warn_unused_result)) bool keyring_bench_open(bool judge_wakes);
__attribute__((warn_unused_result)) bool keyring_bench_open_alone(void);
__attribute__((warn_unused_result)) bool keyring_bench_open_ready(void);
__attribute__((warn_unused_result)) evtest_kit *keyring_bench_kit(void);
__attribute__((warn_unused_result)) const keyring_state *keyring_bench_state(void);
__attribute__((warn_unused_result)) int64_t keyring_bench_now(void);
void keyring_bench_at(int64_t time_us);
__attribute__((warn_unused_result)) bool keyring_bench_step(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) bool keyring_bench_start(uint64_t starts);
__attribute__((warn_unused_result)) bool keyring_bench_tick(void);

__attribute__((warn_unused_result)) keyring_opener_asked keyring_bench_asking(uint8_t kind, uint16_t machine, uint16_t replaces);
void keyring_bench_public(uint32_t seed, char public_part[KEYRING_BENCH_PUBLIC]);
__attribute__((warn_unused_result)) bool keyring_bench_ask(const keyring_opener_asked *event, uint32_t seed);
__attribute__((warn_unused_result)) bool keyring_bench_yes(acts_accepted *yes);
__attribute__((warn_unused_result)) acts_accepted keyring_bench_yes_out(uint16_t opener, uint8_t why);
__attribute__((warn_unused_result)) bool keyring_bench_accept(const acts_accepted *yes);
__attribute__((warn_unused_result)) uint32_t keyring_bench_agree(const acts_accepted *yes);
__attribute__((warn_unused_result)) uint32_t keyring_bench_let_in(const keyring_opener_asked *event, uint32_t seed);
__attribute__((warn_unused_result)) uint32_t keyring_bench_take_out(uint16_t opener, uint8_t why);

__attribute__((warn_unused_result)) keyring_key_changed keyring_bench_changing(uint16_t key, uint32_t version, uint8_t action);
__attribute__((warn_unused_result)) bool keyring_bench_change_named(const keyring_key_changed *event, const char *name);
__attribute__((warn_unused_result)) bool keyring_bench_change_with(const keyring_key_changed *event);
__attribute__((warn_unused_result)) bool keyring_bench_change(uint16_t key, uint32_t version, uint8_t action);
__attribute__((warn_unused_result)) bool keyring_bench_use(uint16_t key, uint16_t place, uint32_t version, int64_t last_us);
__attribute__((warn_unused_result)) bool keyring_bench_lock(uint64_t number, uint32_t openers);
__attribute__((warn_unused_result)) bool keyring_bench_copy(uint64_t number, uint16_t machine);
__attribute__((warn_unused_result)) bool keyring_bench_not_locked(uint64_t number, uint8_t reason);
__attribute__((warn_unused_result)) const keyring_key *keyring_bench_key(uint16_t key);
__attribute__((warn_unused_result)) const keyring_opener *keyring_bench_opener(uint16_t opener);

__attribute__((warn_unused_result)) uint32_t keyring_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) bool keyring_bench_said(uint16_t kind, uint32_t which, void *event, uint32_t bytes);
__attribute__((warn_unused_result)) const char *keyring_bench_text(uint32_t *length);

#endif
