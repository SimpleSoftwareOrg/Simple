#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/ds/verbook/tests/verbook_kit.h"
#include "lib/ds/verbook/verbook.h"

enum { STATES = 5, FREEZERS = 3, DAY_S = 86400, HOUR = 60, WINTER_S = 7200, SUMMER_S = 10800 };
enum { FRIDAY_BIT = 1 << 4, SATURDAY_BIT = 1 << 5, SUNDAY_BIT = 1 << 6, WEDNESDAY_BIT = 1 << 2, ALL_BITS = 127 };
enum { WEDNESDAY = 20803, FRIDAY = 20805, JULY_FRIDAY = 20637, DECEMBER_30 = 20817, JANUARY_4 = 20822 };

static const verbook_freezer g_freezers[FREEZERS] = {VERBOOK_BY_PERSON, VERBOOK_BY_FACTORY, VERBOOK_BY_UNSTEADY_TEST};
static const verbook_rc g_answers[FREEZERS] = {VERBOOK_FROZEN_BY_PERSON, VERBOOK_FROZEN_BY_FACTORY, VERBOOK_FROZEN_BY_UNSTEADY_TEST};
static const uint64_t g_senders[] = {VERBOOK_KIT_SENDER};

static verbook *g_book;
static verbook g_before;

static void refused(ctest_t *test, verbook_rc answer, verbook_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, verbook_kit_unchanged());
}

static void bring_into(uint32_t state) {
    g_book = verbook_kit_run(3);
    if (state == 1) (void)verbook_kit_take(4, 4);
    if (state == 2) (void)verbook_kit_back(0);
    if (state == 3) (void)verbook_kit_bar(3);
    if (state == 4) {
        (void)verbook_kit_back(0);
        (void)verbook_kit_take(4, 4);
    }
}

static void check_nothing_stops(ctest_t *test, uint32_t state, uint32_t index) {
    uint32_t runs;
    bring_into(state);
    runs = verbook_kit_version(VERBOOK_CURRENT);
    memcpy(&g_before, g_book, sizeof g_before);
    CHECK_EQ_U64(test, verbook_freeze(g_book, g_freezers[index], VERBOOK_KIT_PERSON), VERBOOK_DONE);
    CHECK(test, memcmp(g_before.rows, g_book->rows, sizeof g_before.rows) == 0);
    verbook_kit_remember();
    refused(test, verbook_kit_take(9, 9), g_answers[index]);
    refused(test, verbook_kit_start(), state == 1 || state == 4 ? g_answers[index] : VERBOOK_NOTHING_WAITS);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), runs);
    CHECK_EQ_U64(test, verbook_kit_back(0), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), runs - 1u);
    CHECK_EQ_U64(test, verbook_kit_bar(runs), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_thaw(g_book, g_freezers[index], VERBOOK_KIT_PERSON), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_take(9, 9), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_start(), VERBOOK_DONE);
}

static void t_a_freeze_stops_no_running_version(ctest_t *test) {
    for (uint32_t state = 0; state < STATES; state++) {
        for (uint32_t index = 0; index < FREEZERS; index++) check_nothing_stops(test, state, index);
    }
}

static void t_an_unsteady_safety_test_holds_new_versions_back(ctest_t *test) {
    g_book = verbook_kit_run(2);
    CHECK_EQ_U64(test, verbook_kit_take(3, 3), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_freeze(g_book, VERBOOK_BY_UNSTEADY_TEST, 0), VERBOOK_DONE);
    verbook_kit_remember();
    refused(test, verbook_kit_start(), VERBOOK_FROZEN_BY_UNSTEADY_TEST);
    refused(test, verbook_kit_take(4, 4), VERBOOK_FROZEN_BY_UNSTEADY_TEST);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), 2);
    CHECK_EQ_U64(test, verbook_thaw(g_book, VERBOOK_BY_UNSTEADY_TEST, 0), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_start(), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_kit_version(VERBOOK_CURRENT), 3);
}

static void t_each_freeze_ends_on_its_own(ctest_t *test) {
    g_book = verbook_kit_run(2);
    for (uint32_t index = 0; index < FREEZERS; index++) (void)verbook_freeze(g_book, g_freezers[index], VERBOOK_KIT_PERSON);
    for (uint32_t index = 0; index < FREEZERS; index++) {
        CHECK_EQ_U64(test, verbook_kit_take(3, 3), g_answers[index]);
        CHECK_EQ_U64(test, verbook_thaw(g_book, g_freezers[index], VERBOOK_KIT_PERSON), VERBOOK_DONE);
    }
    CHECK_EQ_U64(test, verbook_kit_take(3, 3), VERBOOK_DONE);
}

static void t_the_freeze_of_a_person_needs_a_person(ctest_t *test) {
    g_book = verbook_kit_run(2);
    verbook_kit_remember();
    refused(test, verbook_freeze(g_book, VERBOOK_BY_PERSON, 0), VERBOOK_NO_PERSON);
    refused(test, verbook_thaw(g_book, VERBOOK_BY_FACTORY, 0), VERBOOK_IS_SO_ALREADY);
    refused(test, verbook_freeze(g_book, 0, VERBOOK_KIT_PERSON), VERBOOK_NO_SUCH_FREEZER);
    refused(test, verbook_freeze(g_book, VERBOOK_BY_UNSTEADY_TEST + 1, VERBOOK_KIT_PERSON), VERBOOK_NO_SUCH_FREEZER);
    CHECK_EQ_U64(test, verbook_freeze(g_book, VERBOOK_BY_PERSON, VERBOOK_KIT_PERSON), VERBOOK_DONE);
    verbook_kit_remember();
    refused(test, verbook_thaw(g_book, VERBOOK_BY_PERSON, 0), VERBOOK_NO_PERSON);
    refused(test, verbook_freeze(g_book, VERBOOK_BY_PERSON, VERBOOK_KIT_PERSON), VERBOOK_IS_SO_ALREADY);
}

static uint64_t local(uint32_t day, uint32_t minute, uint32_t offset_s) {
    return UINT64_C(1) * day * DAY_S + minute * 60u - offset_s;
}

static verbook_rc take_at(const verbook_setup *setup, uint64_t now_s) {
    verbook_order order;
    g_book = verbook_kit_run(1);
    order = verbook_kit_order(2, 2);
    return verbook_take_order(g_book, setup, &order, now_s);
}

static verbook_setup weekly_setup(const verbook_weekly *weekly) {
    return (verbook_setup){.senders = g_senders, .sender_count = 1, .weekly = weekly, .weekly_count = 1, .base_offset_s = WINTER_S};
}

static void check_quiet(ctest_t *test, const verbook_setup *setup, uint64_t from_s, uint64_t until_s) {
    CHECK_EQ_U64(test, take_at(setup, from_s - 1u), VERBOOK_DONE);
    CHECK_EQ_U64(test, take_at(setup, from_s), VERBOOK_QUIET_TIME);
    CHECK_EQ_U64(test, take_at(setup, until_s - 1u), VERBOOK_QUIET_TIME);
    CHECK_EQ_U64(test, take_at(setup, until_s), VERBOOK_DONE);
}

static void t_a_quiet_night_lasts_until_the_morning_after(ctest_t *test) {
    const verbook_weekly nights = {FRIDAY_BIT | SATURDAY_BIT, 18 * HOUR, 8 * HOUR};
    const verbook_weekly sunday = {SUNDAY_BIT, 22 * HOUR, 6 * HOUR};
    verbook_setup setup = weekly_setup(&nights);
    verbook_setup over_the_week = weekly_setup(&sunday);
    check_quiet(test, &setup, local(FRIDAY, 18 * HOUR, WINTER_S), local(FRIDAY + 1, 8 * HOUR, WINTER_S));
    check_quiet(test, &setup, local(FRIDAY + 1, 18 * HOUR, WINTER_S), local(FRIDAY + 2, 8 * HOUR, WINTER_S));
    check_quiet(test, &setup, local(JULY_FRIDAY, 18 * HOUR, SUMMER_S), local(JULY_FRIDAY + 1, 8 * HOUR, SUMMER_S));
    CHECK_EQ_U64(test, take_at(&setup, local(FRIDAY, 3 * HOUR, WINTER_S)), VERBOOK_DONE);
    CHECK_EQ_U64(test, take_at(&setup, local(FRIDAY + 2, 20 * HOUR, WINTER_S)), VERBOOK_DONE);
    check_quiet(test, &over_the_week, local(FRIDAY + 2, 22 * HOUR, WINTER_S), local(FRIDAY + 3, 6 * HOUR, WINTER_S));
}

static void t_quiet_hours_of_one_day(ctest_t *test) {
    const verbook_weekly hours = {WEDNESDAY_BIT, 9 * HOUR + 30, 12 * HOUR};
    const verbook_weekly whole_day = {WEDNESDAY_BIT, 0, 24 * HOUR};
    const verbook_weekly around = {WEDNESDAY_BIT, 8 * HOUR, 8 * HOUR};
    const verbook_weekly always = {ALL_BITS, 0, UINT32_MAX};
    verbook_setup setup = weekly_setup(&hours);
    check_quiet(test, &setup, local(WEDNESDAY, 9 * HOUR + 30, WINTER_S), local(WEDNESDAY, 12 * HOUR, WINTER_S));
    setup = weekly_setup(&whole_day);
    check_quiet(test, &setup, local(WEDNESDAY, 0, WINTER_S), local(WEDNESDAY + 1, 0, WINTER_S));
    setup = weekly_setup(&around);
    check_quiet(test, &setup, local(WEDNESDAY, 8 * HOUR, WINTER_S), local(WEDNESDAY + 1, 8 * HOUR, WINTER_S));
    setup = weekly_setup(&always);
    for (uint32_t hour = 0; hour < 7 * 24; hour++) {
        CHECK_EQ_U64(test, take_at(&setup, local(WEDNESDAY, hour * HOUR, WINTER_S)), VERBOOK_QUIET_TIME);
    }
}

static void t_quiet_dates_begin_and_end_at_their_minute(ctest_t *test) {
    const verbook_dates dates[] = {{WEDNESDAY, 0, WEDNESDAY, HOUR}, {DECEMBER_30, 12 * HOUR, JANUARY_4, 10 * HOUR + 1}};
    verbook_setup setup = {.senders = g_senders, .sender_count = 1, .dates = dates, .dates_count = 2, .base_offset_s = WINTER_S};
    check_quiet(test, &setup, local(DECEMBER_30, 12 * HOUR, WINTER_S), local(JANUARY_4, 10 * HOUR + 1, WINTER_S));
    CHECK_EQ_U64(test, take_at(&setup, local(DECEMBER_30 + 2, 3 * HOUR, WINTER_S)), VERBOOK_QUIET_TIME);
}

static verbook_rc take_in_spite_of(const verbook_setup *setup) {
    verbook_order order = verbook_kit_order(3, 3);
    order.in_spite_of_person = VERBOOK_KIT_PERSON;
    order.in_spite_of_reason = core_str_from_cstr("payments fail");
    return verbook_take_order(g_book, setup, &order, verbook_kit_now());
}

static void t_in_spite_of_passes_a_quiet_time_and_nothing_else(ctest_t *test) {
    const verbook_weekly always = {ALL_BITS, 0, 24 * HOUR};
    verbook_setup setup = weekly_setup(&always);
    g_book = verbook_kit_run(2);
    CHECK_EQ_U64(test, verbook_kit_take(3, 3), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_make_current(g_book, &setup, verbook_kit_now()), VERBOOK_QUIET_TIME);
    g_book = verbook_kit_run(2);
    for (uint32_t index = 0; index < FREEZERS; index++) {
        (void)verbook_freeze(g_book, g_freezers[index], VERBOOK_KIT_PERSON);
        CHECK_EQ_U64(test, take_in_spite_of(&setup), g_answers[index]);
        (void)verbook_thaw(g_book, g_freezers[index], VERBOOK_KIT_PERSON);
    }
    CHECK_EQ_U64(test, take_in_spite_of(&setup), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_make_current(g_book, &setup, verbook_kit_now()), VERBOOK_DONE);
    CHECK_EQ_U64(test, verbook_first(g_book, VERBOOK_CURRENT)->in_spite_of_person, VERBOOK_KIT_PERSON);
    CHECK_EQ_STR(test, verbook_first(g_book, VERBOOK_CURRENT)->in_spite_of_reason, "payments fail");
}

static void t_a_machine_without_a_clock_takes_nothing_new(ctest_t *test) {
    CHECK_EQ_U64(test, take_at(&verbook_kit_setup, 0), VERBOOK_NO_SUCH_TIME);
    CHECK_EQ_U64(test, take_at(&verbook_kit_setup, UINT64_C(10958) * DAY_S - 1u), VERBOOK_NO_SUCH_TIME);
    CHECK_EQ_U64(test, take_at(&verbook_kit_setup, UINT64_C(10958) * DAY_S), VERBOOK_DONE);
    CHECK_EQ_U64(test, take_at(&verbook_kit_setup, UINT64_C(47481) * DAY_S - 1u), VERBOOK_DONE);
    CHECK_EQ_U64(test, take_at(&verbook_kit_setup, UINT64_C(47481) * DAY_S), VERBOOK_NO_SUCH_TIME);
    CHECK_EQ_U64(test, take_at(&verbook_kit_setup, UINT64_MAX), VERBOOK_NO_SUCH_TIME);
    g_book = verbook_kit_run(2);
    CHECK_EQ_U64(test, verbook_go_back(g_book, NULL, 0), VERBOOK_DONE);
}

CTEST_SUITE("verbook_freeze",
            {"a_freeze_stops_no_running_version", t_a_freeze_stops_no_running_version},
            {"an_unsteady_safety_test_holds_new_versions_back", t_an_unsteady_safety_test_holds_new_versions_back},
            {"each_freeze_ends_on_its_own", t_each_freeze_ends_on_its_own},
            {"the_freeze_of_a_person_needs_a_person", t_the_freeze_of_a_person_needs_a_person},
            {"a_quiet_night_lasts_until_the_morning_after", t_a_quiet_night_lasts_until_the_morning_after},
            {"quiet_hours_of_one_day", t_quiet_hours_of_one_day},
            {"quiet_dates_begin_and_end_at_their_minute", t_quiet_dates_begin_and_end_at_their_minute},
            {"in_spite_of_passes_a_quiet_time_and_nothing_else", t_in_spite_of_passes_a_quiet_time_and_nothing_else},
            {"a_machine_without_a_clock_takes_nothing_new", t_a_machine_without_a_clock_takes_nothing_new})
