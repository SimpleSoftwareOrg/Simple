#ifndef SYSTEMS_OUTSIDE_D1_D1_SYNC_TESTS_D1_SYNC_BENCH_H
#define SYSTEMS_OUTSIDE_D1_D1_SYNC_TESTS_D1_SYNC_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/d1_sync/d1_sync.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum {
    BENCH_NOW = 1830002400,
    BENCH_LATER = BENCH_NOW + 4,
    BENCH_FAR = 100000,
    BENCH_SYSTEM = 3,
    BENCH_FOREIGN_COUNT = 81,
    BENCH_RUN_WANTED = OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES + 1,
    BENCH_CHANGE = 5,
    BENCH_EVENT_TAG = 200,
    BENCH_SERIES_TAG = 210,
    BENCH_ARRIVAL = 1290,
    BENCH_PARTY = 2,
    HTTP_OK = 200
};

__attribute__((warn_unused_result)) bool d1_sync_bench_reset(void);
__attribute__((warn_unused_result)) evtest_kit *d1_sync_bench_kit(void);
__attribute__((warn_unused_result)) const d1_sync_sync *d1_sync_bench_sync(void);
__attribute__((warn_unused_result)) const outside_venue_venue *bench_venue(void);
__attribute__((warn_unused_result)) bool d1_sync_bench_preset(const d1_sync_sync *image);
void d1_sync_bench_at(int64_t now_s);
__attribute__((warn_unused_result)) int64_t d1_sync_bench_now(void);
void d1_sync_bench_refusing(bool enabled);

__attribute__((warn_unused_result)) evtest_rc d1_sync_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
__attribute__((warn_unused_result)) evtest_rc d1_sync_bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored);
__attribute__((warn_unused_result)) evtest_rc d1_sync_bench_step(uint16_t kind, const void *bytes, uint32_t length, bool stored);
__attribute__((warn_unused_result)) evtest_rc d1_sync_bench_kit_step(uint16_t kind, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc d1_sync_bench_start(void);

__attribute__((warn_unused_result)) uint32_t d1_sync_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t d1_sync_bench_output_kind(uint32_t index);
__attribute__((warn_unused_result)) bool d1_sync_bench_output(uint16_t kind, void *into, uint32_t length);
__attribute__((warn_unused_result)) bool d1_sync_bench_kinds(const uint16_t *kinds, uint32_t count);
__attribute__((warn_unused_result)) uint64_t bench_output_seq(uint16_t kind);

void d1_sync_bench_id(uint8_t tag, uint8_t identity[D1_ID_BYTES]);
__attribute__((warn_unused_result)) d1_arg_page bench_page_arg(uint16_t page, uint8_t flags);
__attribute__((warn_unused_result)) d1_arg_changed bench_changed_arg(int64_t from_ms, uint16_t page);
__attribute__((warn_unused_result)) d1_arg_change bench_change_arg(uint32_t change, uint8_t rounds);
__attribute__((warn_unused_result)) d1_done_page bench_page_done(uint8_t verdict, uint16_t rows, uint8_t tag);
__attribute__((warn_unused_result)) d1_done_changed bench_changed_done(uint16_t rows, int64_t last_ms, uint8_t tag);
__attribute__((warn_unused_result)) d1_done_change bench_change_done(uint8_t verdict, uint32_t change);

__attribute__((warn_unused_result)) bool d1_sync_bench_started(uint32_t call, uint16_t operation, const void *arg);
__attribute__((warn_unused_result)) bool bench_open_call(uint16_t operation, const void *arg);
__attribute__((warn_unused_result)) d1_ended d1_sync_bench_ending(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, const void *done);
__attribute__((warn_unused_result)) bool bench_end(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, const void *done);
__attribute__((warn_unused_result)) outcall_done d1_sync_bench_outcall_done(uint8_t outcome, const void *done);
__attribute__((warn_unused_result)) evtest_rc d1_sync_bench_answer(uint8_t outcome, const void *done);
__attribute__((warn_unused_result)) bool d1_sync_bench_tick(uint32_t missed);
__attribute__((warn_unused_result)) evtest_rc d1_sync_bench_tick_deliver(uint32_t missed);
__attribute__((warn_unused_result)) bool d1_sync_bench_run_wanted(uint8_t adapter);
__attribute__((warn_unused_result)) bool d1_sync_bench_pull_again(uint16_t operation, const void *arg);
__attribute__((warn_unused_result)) bool bench_unsure(uint32_t change);
__attribute__((warn_unused_result)) bool d1_sync_bench_quiet(void);
__attribute__((warn_unused_result)) d1_started d1_sync_bench_chosen(void);
__attribute__((warn_unused_result)) uint16_t bench_next_operation(void);

__attribute__((warn_unused_result)) bool d1_sync_bench_mirror(uint8_t tag, int64_t updated_utc, uint8_t party);
__attribute__((warn_unused_result)) bool bench_mirror_core(const reservations_core *core);
__attribute__((warn_unused_result)) bool d1_sync_bench_dropped(uint8_t tag);
__attribute__((warn_unused_result)) bool bench_request_party(uint8_t tag, uint32_t change, uint8_t party);
__attribute__((warn_unused_result)) bool bench_request_notes(uint8_t tag, uint32_t change, const char *notes);
__attribute__((warn_unused_result)) evtest_rc bench_request_step(uint8_t tag, uint32_t change);
__attribute__((warn_unused_result)) evtest_rc bench_mirror_step(uint8_t tag);
__attribute__((warn_unused_result)) bool bench_settled(uint16_t kind, uint32_t change, const char *reason);
__attribute__((warn_unused_result)) bool d1_sync_bench_event(uint8_t tag);
__attribute__((warn_unused_result)) bool d1_sync_bench_series(uint8_t tag);
__attribute__((warn_unused_result)) uint8_t bench_mirror_party(uint8_t tag);

enum { SCENE_CALLS_CAP = 2048, SCENE_ROWS = 30, SCENE_ROWS_MAX = 64 };

typedef struct scene_call {
    int64_t at_utc;
    uint32_t call;
    uint16_t operation;
    uint8_t reserved[2];
    uint8_t arg[D1_ARG_BYTES];
} scene_call;

typedef void (*scene_answer)(const scene_call *call, d1_ended *ended);

typedef struct scene_site {
    int64_t row_ms[SCENE_ROWS_MAX + 1];
    uint32_t rows;
    uint32_t calendar;
    uint32_t applied_change;
    uint32_t timeouts_that_land;
    uint32_t timeouts_that_fail;
    uint32_t unsure_writes;
} scene_site;

__attribute__((warn_unused_result)) bool d1_sync_scene_open(void);
__attribute__((warn_unused_result)) d1_sync_sync *scene_state(void);
__attribute__((warn_unused_result)) scene_site *scene_world(void);
__attribute__((warn_unused_result)) int64_t scene_row_ms(uint8_t tag);
void scene_fold(const ev_entry *entry, const void *payload, int64_t now_s);
void d1_sync_scene_tick(int64_t now_s, uint32_t missed, scene_answer answer);
void scene_run(int64_t from_s, int64_t to_s, scene_answer answer);
void scene_site_answer(const scene_call *call, d1_ended *ended);
void d1_sync_scene_settle(const scene_call *call, const d1_ended *ended);
__attribute__((warn_unused_result)) uint32_t scene_count(void);
__attribute__((warn_unused_result)) const scene_call *scene_nth_from(int64_t from_s, uint32_t nth);
__attribute__((warn_unused_result)) uint16_t d1_sync_scene_op_from(int64_t from_s, uint32_t nth);
__attribute__((warn_unused_result)) uint32_t scene_between(uint16_t operation, int64_t from_s, int64_t to_s);
__attribute__((warn_unused_result)) uint32_t d1_sync_scene_most_in_window(uint16_t operation, int64_t window_s);

#endif
