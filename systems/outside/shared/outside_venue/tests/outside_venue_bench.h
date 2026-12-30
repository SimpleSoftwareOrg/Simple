#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_TESTS_OUTSIDE_VENUE_BENCH_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_VENUE_TESTS_OUTSIDE_VENUE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"

enum {
    BENCH_HOUR = 3600,
    BENCH_DAY = 86400,
    BENCH_SAMPLE_COUNT = 17,
    BENCH_SAMPLE_BYTES = 256,
    BENCH_FACT_COUNT = 13,
    BENCH_PAYLOAD_BYTES = 2048
};

static const int64_t BENCH_NOW = 1830000000;

typedef struct outside_venue_bench_sample {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[BENCH_SAMPLE_BYTES];
} outside_venue_bench_sample;

typedef struct outside_venue_bench_texts {
    const char *text[OUTSIDE_VENUE_TEXT_FIELDS];
} outside_venue_bench_texts;

__attribute__((warn_unused_result)) bool outside_venue_bench_open(void);
__attribute__((warn_unused_result)) bool outside_venue_bench_reset(void);
__attribute__((warn_unused_result)) evtest_kit *outside_venue_bench_kit(void);
__attribute__((warn_unused_result)) const outside_venue_venue *outside_venue_bench_state(void);
__attribute__((warn_unused_result)) evtest_rc outside_venue_bench_preset_state(const outside_venue_venue *image);
void outside_venue_bench_refusing(bool value);
__attribute__((warn_unused_result)) evtest_rc outside_venue_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
__attribute__((warn_unused_result)) evtest_rc outside_venue_bench_fold_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us);
void outside_venue_bench_fold_direct_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc outside_venue_bench_step(uint16_t kind, const void *bytes, uint32_t length);
void outside_venue_bench_sample_of(uint32_t index, outside_venue_bench_sample *sample);

void outside_venue_bench_id(uint8_t identity[16], uint32_t number);
void outside_venue_bench_series_id(uint8_t identity[16], uint32_t number);
void outside_venue_bench_resv_id(uint8_t identity[16], uint32_t number);
__attribute__((warn_unused_result)) int64_t outside_venue_bench_start(uint32_t night);
__attribute__((warn_unused_result)) bool outside_venue_bench_is(core_str_t value, const char *expected);

__attribute__((warn_unused_result)) calendar_event_set outside_venue_bench_core(uint32_t number, int64_t start, int64_t end, uint8_t brand);
__attribute__((warn_unused_result)) bool outside_venue_bench_event_set(const calendar_event_set *core);
__attribute__((warn_unused_result)) bool outside_venue_bench_event(uint32_t number, int64_t start, int64_t end);
__attribute__((warn_unused_result)) bool outside_venue_bench_text(uint16_t kind, uint32_t number, const char *text);
__attribute__((warn_unused_result)) bool outside_venue_bench_remove_event(uint32_t number);
__attribute__((warn_unused_result)) bool outside_venue_bench_link(uint32_t event, uint32_t series);
__attribute__((warn_unused_result)) bool outside_venue_bench_series(uint32_t number, const char *name);
__attribute__((warn_unused_result)) bool outside_venue_bench_drop_series(uint32_t number);
__attribute__((warn_unused_result)) const outside_venue_event *outside_venue_bench_entry(uint32_t number);

__attribute__((warn_unused_result)) reservations_core outside_venue_bench_record(uint32_t number, uint32_t event, const char *table);
__attribute__((warn_unused_result)) bool outside_venue_bench_set(const reservations_core *core);
__attribute__((warn_unused_result)) bool outside_venue_bench_seed(uint32_t number, const char *table);
__attribute__((warn_unused_result)) bool outside_venue_bench_removed(uint32_t number);
__attribute__((warn_unused_result)) reservations_requested outside_venue_bench_request(uint32_t resv, uint32_t change, uint8_t kind, uint8_t fields);
__attribute__((warn_unused_result)) uint32_t outside_venue_bench_pack_request(reservations_requested *fixed, const outside_venue_bench_texts *texts,
                                                                              unsigned char *payload);
__attribute__((warn_unused_result)) bool outside_venue_bench_requested(reservations_requested *fixed, const outside_venue_bench_texts *texts);
__attribute__((warn_unused_result)) bool outside_venue_bench_outcome(uint16_t kind, uint32_t change, uint8_t applies, const char *reason);
__attribute__((warn_unused_result)) bool outside_venue_bench_forgotten(uint32_t change);
__attribute__((warn_unused_result)) const outside_venue_record *outside_venue_bench_mirror(uint32_t number);

#endif
