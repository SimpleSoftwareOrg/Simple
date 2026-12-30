#ifndef SYSTEMS_VENUE_STAFF_VIEW_REPORT_TESTS_VIEW_REPORT_BENCH_H
#define SYSTEMS_VENUE_STAFF_VIEW_REPORT_TESTS_VIEW_REPORT_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/view_report/view_report.h"

enum {
    VR_ANA = 1,
    VR_BAR_A = 2,
    VR_CAI = 3,
    VR_BAR = 1,
    VR_DOOR = 2,
    VR_BOOTH = 3,
    VR_HOUR_2300 = 11,
    VR_HOUR_0000 = 12,
    VR_HOUR_0100 = 13,
    VR_TEXT_MAX = 4096,
    VR_BUSY_NIGHTS = 120,
    VR_DIRECT_BYTES = 70000,
    VR_DIRECT_NO_SCRATCH = 1,
    VR_DIRECT_NO_MONEY = 2,
    VR_DIRECT_NO_PEOPLE = 4,
    VR_DIRECT_RAW = 8
};

typedef struct vr_when {
    int32_t hour;
    int32_t minutes;
} vr_when;

typedef struct vr_who {
    uint8_t position;
    uint32_t person;
} vr_who;

typedef struct vr_cell {
    uint8_t lane;
    uint32_t hour;
} vr_cell;

typedef struct vr_shift_spec {
    uint32_t event;
    const char *night;
    int32_t hour;
    int32_t minute;
    int32_t minutes;
    uint8_t position;
    uint32_t person;
    bool fixed;
} vr_shift_spec;

typedef struct vr_direct_run {
    unsigned char bytes[VR_DIRECT_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
} vr_direct_run;

__attribute__((warn_unused_result)) bool vr_fresh(void);
__attribute__((warn_unused_result)) bool vr_scene(int64_t now_utc);
__attribute__((warn_unused_result)) evtest_kit *vr_kit(void);
__attribute__((warn_unused_result)) const evtest *vr_get(void);
__attribute__((warn_unused_result)) int64_t vr_local(const char *date, int32_t hour, int32_t minute);
__attribute__((warn_unused_result)) int32_t vr_day(const char *date);
__attribute__((warn_unused_result)) int32_t vr_month(const char *text);
void vr_set_now(int64_t now_utc);
__attribute__((warn_unused_result)) int64_t vr_now(void);

__attribute__((warn_unused_result)) bool vr_person(uint32_t number, const char *name);
__attribute__((warn_unused_result)) bool vr_people_up_to(uint32_t last);
__attribute__((warn_unused_result)) bool vr_position(uint8_t number, const char *name);
__attribute__((warn_unused_result)) bool vr_role(uint8_t position, uint8_t role);
__attribute__((warn_unused_result)) staff_contract vr_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes);
__attribute__((warn_unused_result)) bool vr_put(const staff_contract *contract);
__attribute__((warn_unused_result)) bool vr_shift(const vr_shift_spec *spec);
__attribute__((warn_unused_result)) bool vr_figures(int32_t night, vr_cell cell, uint32_t receipts, int32_t cents);
__attribute__((warn_unused_result)) bool vr_device(uint8_t register_kind, int32_t from_day, const char *label);
__attribute__((warn_unused_result)) bool vr_approve(int32_t month_day, uint32_t person, uint8_t late);
__attribute__((warn_unused_result)) bool vr_approve_stale(int32_t month_day, uint32_t person);
__attribute__((warn_unused_result)) bool vr_publish(void);
__attribute__((warn_unused_result)) contracts_world vr_world(void);
__attribute__((warn_unused_result)) contracts_book *vr_book(void);
__attribute__((warn_unused_result)) shifts_roster *vr_roster(void);
__attribute__((warn_unused_result)) venue_people_people *vr_people(void);
__attribute__((warn_unused_result)) venue_calendar_calendar *vr_calendar(void);
__attribute__((warn_unused_result)) venue_money_money *vr_money(void);
__attribute__((warn_unused_result)) bool vr_fold(uint16_t kind, const void *payload, uint32_t bytes);

__attribute__((warn_unused_result)) staff_answered_report vr_report(const char *month, const char *to_month, uint32_t person);
__attribute__((warn_unused_result)) staff_answered_report vr_coverage_night(const char *date);
__attribute__((warn_unused_result)) staff_answered_report vr_coverage_range(const char *from, const char *last);
__attribute__((warn_unused_result)) staff_answered_report vr_coverage_default(void);
__attribute__((warn_unused_result)) evtest_rc vr_deliver(const staff_answered_report *answered, const char *tail);
__attribute__((warn_unused_result)) evtest_rc vr_deliver_bytes(const staff_answered_report *answered, const unsigned char *tail, uint32_t length);
__attribute__((warn_unused_result)) bool vr_rendered(core_str_t *text, bool *is_error);
__attribute__((warn_unused_result)) const char *vr_say(const staff_answered_report *answered, bool *is_error);
__attribute__((warn_unused_result)) const char *vr_text(const staff_answered_report *answered);
__attribute__((warn_unused_result)) const char *vr_row(const char *text, size_t row);
__attribute__((warn_unused_result)) size_t vr_rows(const char *text);
__attribute__((warn_unused_result)) bool vr_busy_world(void);
__attribute__((warn_unused_result)) size_t vr_number_after(const char *text, const char *marker);
__attribute__((warn_unused_result)) const vr_direct_run *vr_direct(const staff_answered_report *answered, const char *tail, uint32_t flags);
__attribute__((warn_unused_result)) const vr_direct_run *vr_direct_bytes(const staff_answered_report *answered, const unsigned char *tail, uint32_t tail_bytes,
                                                                         uint32_t flags);
__attribute__((warn_unused_result)) bool vr_direct_text(const vr_direct_run *run, core_str_t *text, bool *is_error);

#endif
