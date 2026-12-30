#ifndef SYSTEMS_VENUE_RESERVATIONS_RESV_CHANGE_TESTS_RESV_CHANGE_BENCH_H
#define SYSTEMS_VENUE_RESERVATIONS_RESV_CHANGE_TESTS_RESV_CHANGE_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/reservations/resv_change/resv_change.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum {
    BENCH_NOW = 1795600000,
    BENCH_PERSON = 3,
    BENCH_SYSTEM = 1,
    BENCH_SLOT = 2,
    BENCH_EVENT_START = 1795610000,
    BENCH_EVENT_END = 1795650000,
    BENCH_TEXT_MAX = 2048,
    BENCH_NO_OUTPUT = 0xFF
};

typedef struct bench_booking {
    unsigned event;
    const char *table;
    uint8_t party;
    uint16_t arrival;
    const char *lang;
    const char *name;
    const char *phone;
    const char *email;
    const char *notes;
} bench_booking;

typedef struct bench_update {
    unsigned reservation;
    uint8_t fields;
    const char *table;
    uint8_t party;
    uint16_t arrival;
    const char *notes;
} bench_update;

__attribute__((warn_unused_result)) bool resv_change_bench_open(void);
__attribute__((warn_unused_result)) bool bench_open_night(void);
__attribute__((warn_unused_result)) evtest_kit *resv_change_bench_kit(void);
__attribute__((warn_unused_result)) const resv_book *resv_change_bench_book(void);
__attribute__((warn_unused_result)) const venue_calendar_calendar *resv_change_bench_calendar(void);
void resv_change_bench_refusing(bool value);
void resv_change_bench_set_time(int64_t time_us);
__attribute__((warn_unused_result)) int64_t resv_change_bench_seconds(int64_t seconds);

void resv_change_bench_id(uint8_t identity[16], uint32_t number);
void resv_change_bench_event_id(uint8_t identity[16], uint32_t number);
void bench_table(char table[16], const char *text);
__attribute__((warn_unused_result)) bool bench_add_event(unsigned number, int64_t start, int64_t end);
__attribute__((warn_unused_result)) bool bench_add_draft_event(unsigned number);
__attribute__((warn_unused_result)) bool resv_change_bench_fold_stored(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) bool resv_change_bench_seed_row(uint32_t reservation, uint32_t event, const char *table);
__attribute__((warn_unused_result)) bool bench_seed_cancelled(unsigned reservation, unsigned event, const char *table);
__attribute__((warn_unused_result)) bool bench_seed_with_status(unsigned reservation, unsigned event, uint8_t status);
__attribute__((warn_unused_result)) bool bench_seed_many(unsigned first, unsigned last);

__attribute__((warn_unused_result)) evtest_rc bench_book_request(const bench_booking *booking);
__attribute__((warn_unused_result)) evtest_rc bench_update_request(const bench_update *update);
__attribute__((warn_unused_result)) evtest_rc bench_cancel_request(unsigned reservation, const char *reason);
__attribute__((warn_unused_result)) evtest_rc bench_cancel_identity(const uint8_t identity[16], const char *reason);
__attribute__((warn_unused_result)) evtest_rc bench_reinstate_request(unsigned reservation);
__attribute__((warn_unused_result)) evtest_rc bench_send_payload(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail);
__attribute__((warn_unused_result)) call_request resv_change_bench_call(uint16_t tool);

__attribute__((warn_unused_result)) evtest_rc resv_change_bench_apply(uint32_t change);
__attribute__((warn_unused_result)) evtest_rc resv_change_bench_fail(uint32_t change, const char *reason);
__attribute__((warn_unused_result)) const resv_record *resv_change_bench_mirror(uint32_t reservation);
__attribute__((warn_unused_result)) const resv_record *bench_mirror_identity(const uint8_t identity[16]);

__attribute__((warn_unused_result)) uint32_t resv_change_bench_outputs(void);
__attribute__((warn_unused_result)) uint32_t resv_change_bench_wakes(void);
__attribute__((warn_unused_result)) uint16_t resv_change_bench_kind(uint32_t index);
__attribute__((warn_unused_result)) reservations_requested bench_requested(uint32_t index);
__attribute__((warn_unused_result)) reservations_answered bench_answered(uint32_t index);
__attribute__((warn_unused_result)) reservations_rejected resv_change_bench_rejected(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_forgotten(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_tail_bytes(uint32_t index);
__attribute__((warn_unused_result)) const unsigned char *bench_tail(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bench_last_change(void);
__attribute__((warn_unused_result)) uint8_t resv_change_bench_reason(void);

#endif
