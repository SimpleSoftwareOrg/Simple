#ifndef SYSTEMS_POSTING_EDITORIAL_WEEK_BATCH_TESTS_WEEK_BATCH_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_WEEK_BATCH_TESTS_WEEK_BATCH_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/week_batch/week_batch.h"

enum {
    WEEK_BATCH_BENCH_STEP_BYTES = 131072,
    WEEK_BATCH_BENCH_MONDAY_UTC = 1781481600,
    WEEK_BATCH_BENCH_DAY_S = 86400
};

bool week_batch_bench_open(void);
posts_state *week_batch_bench_posts(void);
void week_batch_bench_post_id(uint8_t out[EDITORIAL_ID_BYTES], uint32_t num);
evtest_rc week_batch_bench_zone(const editorial_rule_zone_set *zone);
evtest_rc week_batch_bench_cadence(const editorial_rule_cadence_set *cadence);
evtest_rc week_batch_bench_rule(uint8_t channel, uint8_t enabled, int64_t time_us);
evtest_rc week_batch_bench_draft(uint32_t num, uint8_t channel, int64_t event_start_utc, const char *text);
evtest_rc week_batch_bench_approve(uint32_t num, int64_t time_us);
evtest_rc week_batch_bench_withdraw(uint32_t num, int64_t time_us);
evtest_rc week_batch_bench_found(uint32_t num, uint8_t channel);
evtest_rc week_batch_bench_tick(int64_t time_us, uint32_t at_s);
uint32_t week_batch_bench_output_count(uint16_t kind);
bool week_batch_bench_kind_output(uint16_t kind, uint32_t index, ev_head *head, const unsigned char **payload);

#endif
