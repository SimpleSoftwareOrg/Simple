#ifndef SYSTEMS_VENUE_STAFF_LABOURWATCH_TESTS_LABOURWATCH_BENCH_H
#define SYSTEMS_VENUE_STAFF_LABOURWATCH_TESTS_LABOURWATCH_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/contracts/contracts.h"
#include "systems/venue/staff/labourwatch/labourwatch.h"
#include "systems/venue/staff/shifts/shifts.h"

enum {
    BENCH_SYSTEM = 1,
    BENCH_OTHER_SYSTEM = 5,
    BENCH_BAR = 1,
    BENCH_DOOR = 2,
    BENCH_BOOTH = 3,
    BENCH_ANA = 1,
    BENCH_BEN = 2,
    BENCH_CAI = 3,
    BENCH_DIA = 4,
    BENCH_HOUR = 3600,
    BENCH_DAY = 86400,
    BENCH_PART_DAILY = 240,
    BENCH_BREAK = 30,
    BENCH_NIGHT_MINUTES = 480,
    BENCH_H_2300 = 11
};

typedef struct bench_shift_spec {
    uint32_t event;
    const char *night;
    int32_t start_hour;
    int32_t start_minute;
    int32_t minutes;
    uint8_t position;
    uint32_t person;
} bench_shift_spec;

typedef struct bench_sales {
    uint8_t lane;
    uint8_t hour;
    uint16_t receipts;
    int32_t cents_each;
} bench_sales;

__attribute__((warn_unused_result)) bool labourwatch_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *labourwatch_bench_kit(void);
void labourwatch_bench_refusing(bool value);
__attribute__((warn_unused_result)) const labourwatch_raises *bench_raises(void);
__attribute__((warn_unused_result)) const contracts_book *labourwatch_bench_book(void);
__attribute__((warn_unused_result)) venue_money_money *labourwatch_bench_money(void);
__attribute__((warn_unused_result)) bool bench_commit_money(void);

__attribute__((warn_unused_result)) int64_t labourwatch_bench_us(int64_t seconds);
__attribute__((warn_unused_result)) int32_t labourwatch_bench_day(const char *text);
__attribute__((warn_unused_result)) int32_t labourwatch_bench_month(const char *text);
__attribute__((warn_unused_result)) int64_t labourwatch_bench_at(const char *day, int32_t hour, int32_t minute);
__attribute__((warn_unused_result)) int64_t bench_noon(const char *day);

__attribute__((warn_unused_result)) evtest_rc labourwatch_bench_fold(uint16_t kind, const void *payload, uint32_t bytes, bool stored);
__attribute__((warn_unused_result)) bool labourwatch_bench_scene(void);
__attribute__((warn_unused_result)) bool labourwatch_bench_shift(const bench_shift_spec *spec);
__attribute__((warn_unused_result)) bool labourwatch_bench_put(const staff_contract *contract);
__attribute__((warn_unused_result)) bool bench_role(uint8_t position, uint8_t role);
__attribute__((warn_unused_result)) bool bench_approve(int32_t month_day, const staff_schedule_row *row);
__attribute__((warn_unused_result)) staff_contract labourwatch_bench_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes);
__attribute__((warn_unused_result)) staff_contract labourwatch_bench_summarised(uint32_t person, const char *start_day, const char *period_month);
__attribute__((warn_unused_result)) bool labourwatch_bench_receipts(int32_t night, const bench_sales *sales);
__attribute__((warn_unused_result)) bool bench_final(int32_t night);

__attribute__((warn_unused_result)) bool bench_short_rest(void);
__attribute__((warn_unused_result)) bool bench_unstaffed_final_night(void);

__attribute__((warn_unused_result)) evtest_rc labourwatch_bench_tick(int64_t now_s);
__attribute__((warn_unused_result)) evtest_rc labourwatch_bench_step(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
__attribute__((warn_unused_result)) uint16_t labourwatch_bench_lift_count(void);
__attribute__((warn_unused_result)) evtest_rc labourwatch_bench_lift(uint16_t index, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc labourwatch_bench_start(int64_t time_us);
__attribute__((warn_unused_result)) uint16_t labourwatch_bench_event_set_kind(void);
__attribute__((warn_unused_result)) clockwake_need labourwatch_bench_need(int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc labourwatch_bench_tick_us(int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc labourwatch_bench_opened(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) evtest_rc labourwatch_bench_rejected(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) evtest_rc bench_fold_raise(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) evtest_rc bench_fold_refused(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) evtest_rc labourwatch_bench_refusal(uint64_t origin_seq, uint16_t origin_system);
__attribute__((warn_unused_result)) evtest_rc bench_open_what_was_raised(void);

__attribute__((warn_unused_result)) uint32_t labourwatch_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t labourwatch_bench_total(void);
__attribute__((warn_unused_result)) bool bench_book_same(const labourwatch_raises *kept);
__attribute__((warn_unused_result)) bool labourwatch_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) uint64_t bench_seq_of(uint16_t kind);
__attribute__((warn_unused_result)) bool labourwatch_bench_raised(notify_raise *raise, core_str_t *title);
__attribute__((warn_unused_result)) bool labourwatch_bench_raised_about(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) bool bench_titled(const char *expected);
__attribute__((warn_unused_result)) bool labourwatch_bench_is(core_str_t value, const char *expected);
void bench_finding(uint32_t person, const char *night, uint8_t rule, uint8_t subject[NOTIFY_SUBJECT_BYTES]);
void bench_day_of(const char *day, uint8_t subject[NOTIFY_SUBJECT_BYTES]);
void bench_month_of(const char *month, uint8_t subject[NOTIFY_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) uint32_t bench_word(const uint8_t subject[NOTIFY_SUBJECT_BYTES], uint32_t offset);

#endif
