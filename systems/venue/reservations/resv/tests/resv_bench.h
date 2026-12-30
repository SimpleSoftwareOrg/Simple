#ifndef SYSTEMS_VENUE_RESERVATIONS_RESV_TESTS_RESV_BENCH_H
#define SYSTEMS_VENUE_RESERVATIONS_RESV_TESTS_RESV_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/resv/resv.h"

enum {
    BENCH_NOW = 1795600000,
    BENCH_PERSON = 3,
    BENCH_NO_OUTPUT = 0xFF,
    BENCH_BOOKING_BASE = 1000,
    BENCH_TEXT_MAX = 2048
};

typedef struct bench_texts {
    const char *text[RESV_TEXT_FIELDS];
} bench_texts;

__attribute__((warn_unused_result)) bool resv_bench_open(void);
__attribute__((warn_unused_result)) bool resv_bench_reset(void);
void bench_refuse_on(uint16_t kind);
__attribute__((warn_unused_result)) evtest_kit *resv_bench_kit(void);
__attribute__((warn_unused_result)) const resv_book *resv_bench_book(void);
__attribute__((warn_unused_result)) int64_t bench_time_us(int64_t seconds);

__attribute__((warn_unused_result)) evtest_rc resv_bench_step_at(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
__attribute__((warn_unused_result)) uint32_t resv_bench_send(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc bench_fold_at(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc bench_fold_stored(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc bench_wake_after(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
void resv_bench_judge(bool enabled);
__attribute__((warn_unused_result)) uint32_t resv_bench_need(void);
__attribute__((warn_unused_result)) bool resv_bench_refold(void);

__attribute__((warn_unused_result)) uint32_t resv_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t resv_bench_kind(uint32_t index);
__attribute__((warn_unused_result)) uint8_t resv_bench_reason(uint32_t index);
__attribute__((warn_unused_result)) reservations_rejected resv_bench_rejected(uint32_t index);
__attribute__((warn_unused_result)) reservations_outcome bench_outcome(uint32_t index);
__attribute__((warn_unused_result)) reservations_outside bench_outside(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_output_bytes(uint32_t index);

void bench_id(uint8_t identity[16], uint32_t number);
void bench_event_id(uint8_t identity[16], uint32_t number);
__attribute__((warn_unused_result)) reservations_core resv_bench_core(uint32_t resv, uint32_t event, const char *table, uint8_t party);
__attribute__((warn_unused_result)) uint32_t resv_bench_put(const reservations_core *core, const bench_texts *texts);
__attribute__((warn_unused_result)) uint32_t bench_put_row(const reservations_core *core, const bench_texts *texts);
__attribute__((warn_unused_result)) uint32_t bench_seed_row(uint32_t resv, uint32_t event, const char *table);
__attribute__((warn_unused_result)) evtest_rc bench_fold_set(const reservations_core *core, const bench_texts *texts);

__attribute__((warn_unused_result)) resv_request bench_update(uint32_t resv, uint8_t fields, const char *table, uint8_t party);
__attribute__((warn_unused_result)) resv_request bench_cancel(uint32_t resv);
__attribute__((warn_unused_result)) resv_request bench_reinstate(uint32_t resv);
__attribute__((warn_unused_result)) resv_request resv_bench_book_request(uint32_t event, const char *table, uint8_t party, uint8_t texts);
__attribute__((warn_unused_result)) uint32_t resv_bench_ask(const resv_request *request, const bench_texts *texts);
__attribute__((warn_unused_result)) evtest_rc bench_fold_requested(const resv_request *request, const bench_texts *texts, bool stored);
__attribute__((warn_unused_result)) reservations_outcome resv_bench_result(uint32_t change, const char *reason);
__attribute__((warn_unused_result)) uint32_t bench_apply(uint32_t change);
__attribute__((warn_unused_result)) uint32_t bench_fail(uint32_t change, const char *reason);
__attribute__((warn_unused_result)) uint32_t resv_bench_tick(void);

__attribute__((warn_unused_result)) const resv_record *bench_mirror(uint32_t resv);
__attribute__((warn_unused_result)) const resv_view_row *resv_bench_view(uint32_t resv);
__attribute__((warn_unused_result)) core_str_t resv_bench_text(uint32_t resv, uint8_t field);
__attribute__((warn_unused_result)) bool resv_bench_str_is(core_str_t text, const char *expected);
__attribute__((warn_unused_result)) const char *resv_bench_fill(size_t count, char letter);
void resv_bench_table(char table[16], const char *text);

#endif
