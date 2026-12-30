#ifndef SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_TESTS_PUBLICATIONS_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_PUBLICATIONS_TESTS_PUBLICATIONS_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/publications/publications.h"

enum {
    BENCH_AREA_BYTES = 8192,
    BENCH_STEP_BYTES = 4096,
    BENCH_JOURNAL_BYTES = 33554432,
    BENCH_SINK_BYTES = 2048,
    BENCH_SYSTEM = 7
};

__attribute__((warn_unused_result)) bool publications_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *publications_bench_kit(void);
__attribute__((warn_unused_result)) const publications_book *publications_bench_book(void);
void publications_bench_set_time(int64_t time_us);
void bench_post_id(uint8_t out_id[16], uint32_t number);
__attribute__((warn_unused_result)) editorial_pub_due bench_make_due(uint32_t post_num, uint32_t revision, uint8_t channel, uint8_t mode);
__attribute__((warn_unused_result)) bool bench_fold_event(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool bench_fold_due(const editorial_pub_due *event);
__attribute__((warn_unused_result)) bool bench_fold_in_flight(const editorial_pub_in_flight *event);
__attribute__((warn_unused_result)) bool bench_fold_live(const editorial_pub_live *event, const char *remote_id, const char *url);
__attribute__((warn_unused_result)) bool bench_fold_failed(const editorial_pub_failed *event, const char *error_text);
__attribute__((warn_unused_result)) bool bench_fold_unknown(const editorial_pub_unknown *event);
__attribute__((warn_unused_result)) bool bench_fold_wait(const editorial_pub_waits_person *event, const char *note_text);
__attribute__((warn_unused_result)) bool publications_bench_preset(const publications_book *book);
__attribute__((warn_unused_result)) bool bench_seed_to_state(const editorial_pub_due *due, uint8_t target_state, uint8_t retryable);

#endif
