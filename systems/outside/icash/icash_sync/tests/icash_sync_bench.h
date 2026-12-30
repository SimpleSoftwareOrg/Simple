#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_TESTS_ICASH_SYNC_BENCH_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_TESTS_ICASH_SYNC_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_sync/icash_sync.h"
#include "systems/outside/sync/catalog/sync_catalog.h"

enum {
    BENCH_NOON = 1830002400,
    BENCH_EVENING = BENCH_NOON + 6 * 3600,
    BENCH_CHANGE = 3,
    BENCH_REV = 2,
    BENCH_POS_ID = 4101,
    BENCH_KEY = 1,
    BENCH_GROUP = 12,
    BENCH_CATEGORY_CHANGE = 5,
    BENCH_SYSTEM = 3,
    BENCH_FOREIGN_COUNT = 81,
    BENCH_RUN_WANTED = OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES + 1,
    BENCH_CAL_PUBLISHED = 1,
    BENCH_CAL_COMPLETED = 2,
    BENCH_CAL_CANCELLED = 3,
    BENCH_LONG = 100000,
    SCENE_CALLS_CAP = 4096
};

typedef struct scene_call {
    int64_t at_utc;
    uint16_t operation;
    uint16_t reserved;
    uint32_t call;
    icash_arg arg;
} scene_call;

typedef void (*scene_answer)(const scene_call *call, icash_ended *ended);

__attribute__((warn_unused_result)) bool icash_sync_bench_reset(void);
__attribute__((warn_unused_result)) evtest_kit *icash_sync_bench_kit(void);
__attribute__((warn_unused_result)) const icash_sync_sync *bench_sync(void);
__attribute__((warn_unused_result)) const outside_money_money *bench_money(void);
__attribute__((warn_unused_result)) const outside_venue_venue *icash_sync_bench_venue(void);
__attribute__((warn_unused_result)) bool icash_sync_bench_preset(const icash_sync_sync *image);
void icash_sync_bench_at(int64_t now_s);
__attribute__((warn_unused_result)) int64_t icash_sync_bench_now(void);
void icash_sync_bench_refusing(bool enabled);

__attribute__((warn_unused_result)) evtest_rc icash_sync_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
__attribute__((warn_unused_result)) evtest_rc icash_sync_bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored);
__attribute__((warn_unused_result)) evtest_rc icash_sync_bench_step(uint16_t kind, const void *bytes, uint32_t length, bool stored);
__attribute__((warn_unused_result)) evtest_rc icash_sync_bench_kit_step(uint16_t kind, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc icash_sync_bench_start(void);

__attribute__((warn_unused_result)) uint32_t icash_sync_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t icash_sync_bench_output_kind(uint32_t index);
__attribute__((warn_unused_result)) bool icash_sync_bench_output(uint16_t kind, void *into, uint32_t length);
__attribute__((warn_unused_result)) bool bench_kinds(const uint16_t *kinds, uint32_t count);

__attribute__((warn_unused_result)) icash_arg bench_arg(int64_t now_s, uint32_t offset);
__attribute__((warn_unused_result)) icash_done bench_done(uint8_t answer, uint8_t flags, uint32_t rows);
__attribute__((warn_unused_result)) bool icash_sync_bench_started(uint32_t call, uint16_t operation, const icash_arg *arg);
__attribute__((warn_unused_result)) bool bench_in_flight(uint16_t operation, const icash_arg *arg);
__attribute__((warn_unused_result)) bool icash_sync_bench_ended(const icash_ended *ended);
__attribute__((warn_unused_result)) icash_ended icash_sync_bench_ending(uint8_t note, uint8_t outcome, const icash_done *done);
__attribute__((warn_unused_result)) bool bench_finish(const icash_done *done, uint8_t outcome);
__attribute__((warn_unused_result)) bool icash_sync_bench_limited(uint16_t retry_after_s);
__attribute__((warn_unused_result)) outcall_done icash_sync_bench_outcall_done(uint8_t outcome, const icash_done *done);
__attribute__((warn_unused_result)) evtest_rc icash_sync_bench_answer(uint8_t outcome, const icash_done *done);
__attribute__((warn_unused_result)) bool icash_sync_bench_tick(uint32_t missed);
__attribute__((warn_unused_result)) evtest_rc bench_tick_deliver(uint32_t missed);
__attribute__((warn_unused_result)) icash_listed bench_listed(uint8_t listing, const uint32_t *ids, uint8_t count, uint8_t flags);
__attribute__((warn_unused_result)) bool bench_queued(uint8_t listing, const uint32_t *ids, uint8_t count, uint8_t overflow);
__attribute__((warn_unused_result)) bool icash_sync_bench_run_wanted(uint8_t adapter);
__attribute__((warn_unused_result)) bool icash_sync_bench_pull_again(uint16_t operation, const icash_arg *arg);
__attribute__((warn_unused_result)) bool bench_refusal_text(uint32_t call, const char *reason);
__attribute__((warn_unused_result)) bool icash_sync_bench_unsure(uint32_t change, uint16_t operation);
__attribute__((warn_unused_result)) bool bench_quiet(void);
__attribute__((warn_unused_result)) icash_started icash_sync_bench_chosen(void);
__attribute__((warn_unused_result)) bool bench_backfill_wanted(int32_t from_night, int32_t to_night);

__attribute__((warn_unused_result)) bool bench_pos_group(uint32_t group, const char *name, uint8_t flags);
__attribute__((warn_unused_result)) bool bench_pos_item(uint32_t key, uint32_t pos_id);
__attribute__((warn_unused_result)) bool bench_pos_change(uint32_t change, uint32_t rev, uint32_t key, uint8_t kind);
__attribute__((warn_unused_result)) evtest_rc bench_pos_change_step(uint32_t change, uint32_t rev, uint32_t key, uint8_t kind);
__attribute__((warn_unused_result)) bool bench_pos_add_into(uint32_t change, uint32_t key, uint32_t group);
__attribute__((warn_unused_result)) bool bench_pos_change_done(uint32_t change, uint32_t key, uint32_t pos_id);
__attribute__((warn_unused_result)) bool bench_pos_change_failed(uint32_t change);
__attribute__((warn_unused_result)) bool bench_pos_category_add(uint32_t change, uint32_t rev, uint32_t key, const char *name);
__attribute__((warn_unused_result)) bool bench_pos_category_update(uint32_t change, uint32_t rev, uint32_t group, const char *name);
__attribute__((warn_unused_result)) bool bench_pos_category_failed(uint32_t change, uint32_t rev);
__attribute__((warn_unused_result)) bool bench_pos_category_done(uint32_t change, uint32_t group, uint32_t pos_group);
__attribute__((warn_unused_result)) bool bench_sales_receipt(uint32_t receipt, uint8_t status, int64_t complete_utc);
__attribute__((warn_unused_result)) bool bench_sales_taken(int64_t up_to_utc);
__attribute__((warn_unused_result)) calendar_event_set bench_cal_core(uint8_t tag, int64_t start_utc, int64_t end_utc, uint8_t status);
__attribute__((warn_unused_result)) bool bench_cal_set(const calendar_event_set *core);
__attribute__((warn_unused_result)) bool icash_sync_bench_cal_event(uint8_t tag, int64_t start_utc, int64_t end_utc, uint8_t status);

__attribute__((warn_unused_result)) bool icash_sync_scene_open(void);
__attribute__((warn_unused_result)) icash_sync_sync *icash_sync_scene_state(void);
void icash_sync_scene_fold(const ev_entry *entry, const void *payload, int64_t now_s);
void icash_sync_scene_tick(int64_t now_s, uint32_t missed, scene_answer answer);
void icash_sync_scene_run(int64_t from_s, int64_t to_s, scene_answer answer);
__attribute__((warn_unused_result)) uint32_t icash_sync_scene_count(void);
__attribute__((warn_unused_result)) const scene_call *icash_sync_scene_nth_from(int64_t from_s, uint32_t nth);
__attribute__((warn_unused_result)) uint16_t scene_op_from(int64_t from_s, uint32_t nth);
__attribute__((warn_unused_result)) uint32_t icash_sync_scene_between(uint16_t operation, int64_t from_s, int64_t to_s);
__attribute__((warn_unused_result)) uint32_t scene_most_in_window(uint16_t operation, int64_t window_s);

#endif
