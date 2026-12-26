#ifndef SYSTEMS_POSTING_EDITORIAL_SCHEDULE_TESTS_SCHEDULE_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_SCHEDULE_TESTS_SCHEDULE_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "lib/sim/simclock/simclock.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/schedule/schedule.h"

enum {
    SCHED_BENCH_AREA_BYTES = 8192,
    SCHED_BENCH_STEP_BYTES = 4096,
    SCHED_BENCH_JOURNAL_BYTES = 4194304,
    SCHED_BENCH_SYSTEM = 7,
    SCHED_BENCH_LOG_CAP = 512,
    SCHED_BENCH_START_UTC = 1797000000
};

typedef struct sched_log_entry {
    ev_head head;
    uint8_t payload[128];
} sched_log_entry;

bool sched_bench_open(void);
evtest_kit *sched_bench_kit(void);
posting_content_state *sched_bench_content(void);
schedule_state *sched_bench_state(void);
rules_state *sched_bench_rules(void);
posts_entry *sched_bench_post(uint32_t number);
simclock_t *sched_bench_clock(void);
void sched_bench_post_id(uint8_t out_id[EDITORIAL_ID_BYTES], uint32_t number);
void sched_bench_advance_s(uint64_t seconds);
int64_t sched_bench_now_utc(void);
ev_head sched_bench_tick_head(uint32_t at_s, clock_tick *out_tick);

bool sched_bench_record_event(uint16_t kind, const void *payload, uint32_t len, int64_t time_us);
bool sched_bench_approve(uint32_t post_num, uint32_t revision, uint32_t person);
bool sched_bench_schedule(uint32_t post_num, uint32_t revision, uint8_t channel, int64_t due_utc);
bool sched_bench_stale(uint32_t post_num, uint32_t revision, uint8_t reason);
bool sched_bench_withdraw(uint32_t post_num, uint32_t revision, uint8_t actor, uint8_t reason);
bool sched_bench_reject(uint32_t post_num, uint32_t revision, uint8_t actor, uint8_t reason);
bool sched_bench_fold_pub_due(const editorial_pub_due *event);
bool sched_bench_channel_set(uint8_t channel, uint8_t mode, uint8_t enabled);
bool sched_bench_channel_desc(uint8_t channel, uint8_t mode, uint8_t enabled);

void sched_bench_log_clear(void);
bool sched_bench_log_replay(schedule_state *target);
bool sched_bench_preset(const schedule_state *image);

#endif
