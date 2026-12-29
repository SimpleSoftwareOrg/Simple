#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_KEYS_TESTS_CHAN_KEYS_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_KEYS_TESTS_CHAN_KEYS_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/posting/channels/chan_keys/chan_keys.h"

enum {
    CHAN_KEYS_BENCH_AREA = 262144,
    CHAN_KEYS_BENCH_JOURNAL = 262144,
    CHAN_KEYS_BENCH_STEP = 65536,
    CHAN_KEYS_BENCH_TEXT = 32768,
    CHAN_KEYS_BENCH_OWNER = 1,
    CHAN_KEYS_BENCH_STAFF = 2,
    CHAN_KEYS_BENCH_SECOND_OWNER = 3
};

static const int64_t CHAN_KEYS_BENCH_DAY = 1800000000;

typedef struct chan_keys_bench {
    evtest_kit kit;
    char reply[CHAN_KEYS_BENCH_TEXT];
    uint32_t replies;
    uint32_t audits;
    channels_setup_audited audit;
    uint8_t is_error;
    uint8_t reserved[7];
} chan_keys_bench;

typedef struct chan_keys_bench_question {
    const char *args;
    uint32_t person;
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
} chan_keys_bench_question;

__attribute__((warn_unused_result)) bool chan_keys_bench_open(chan_keys_bench *bench);
void chan_keys_bench_reset(chan_keys_bench *bench);
__attribute__((warn_unused_result)) const chan_keys_state *chan_keys_bench_state(void);
__attribute__((warn_unused_result)) chan_setup_state *chan_keys_bench_owners(void);

void chan_keys_bench_add_person(uint32_t person, const char *email);
void chan_keys_bench_remove_person(uint32_t person);
void chan_keys_bench_seed_owners(const char *first, const char *second);
void chan_keys_bench_seed_people(void);

__attribute__((warn_unused_result)) channels_key_changed chan_keys_bench_change(uint8_t key, uint8_t action, uint32_t change);
__attribute__((warn_unused_result)) evtest_rc chan_keys_bench_push(chan_keys_bench *bench, const channels_key_changed *event);
__attribute__((warn_unused_result)) evtest_rc chan_keys_bench_store(chan_keys_bench *bench, const channels_store_seen *event);
__attribute__((warn_unused_result)) evtest_rc chan_keys_bench_page(chan_keys_bench *bench, const char *address);
__attribute__((warn_unused_result)) evtest_rc chan_keys_bench_ask(chan_keys_bench *bench, const chan_keys_bench_question *question);
__attribute__((warn_unused_result)) evtest_rc chan_keys_bench_ask_owner(chan_keys_bench *bench, const char *args);
__attribute__((warn_unused_result)) bool chan_keys_bench_says(const chan_keys_bench *bench, const char *words);
__attribute__((warn_unused_result)) bool chan_keys_bench_holds(const void *area, size_t area_bytes, const char *words);
__attribute__((warn_unused_result)) bool chan_keys_bench_outputs_hold(const chan_keys_bench *bench, const char *words);

#endif
