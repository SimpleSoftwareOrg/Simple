#include <string.h>

#include "apps/club/clubd/system/clubd_page_system.h"
#include "apps/club/face/looks.h"
#include "ctest/ctest.h"

enum { SLOWEST_US = 900000 };

static const int64_t NOW_S = 20816 * INT64_C(86400) + 50000;
static const int64_t MICROS = 1000000;

static timesums sums;
static clubd_page_system held;

static const void *no_state(void *context, uint16_t system, const char *name, uint32_t *bytes) {
    (void)context;
    (void)system;
    (void)name;
    *bytes = 0;
    return NULL;
}

static root_page_times sums_now(void *context) {
    (void)context;
    return (root_page_times){.sums = &sums, .known = true};
}

static const root_page_ports ports = {.state = no_state, .times = sums_now};

static bool titled(timerow_kind kind, const char *name, const char *title) {
    face_day_ask ask = {.look = &club_look_system_slowest, .owner = true, .now_utc = NOW_S};
    timerow row = {.kind = (uint8_t)kind, .began_us = (NOW_S - 9) * MICROS, .whole_us = SLOWEST_US, .own_us = SLOWEST_US};
    memset(&sums, 0, sizeof sums);
    memset(&held, 0, sizeof held);
    held.plan = clubd_plan_held();
    timerow_name(&row, core_str_from_cstr(name));
    timesums_add(&sums, &row);
    clubd_page_system_told(&held, &ports, &ask);
    if (ask.system == NULL || ask.system->slowest_count != 1) return false;
    return core_str_eq(ask.system->slowest[0].name, core_str_from_cstr(name)) && core_str_eq(ask.system->slowest[0].title, core_str_from_cstr(title));
}

static void t_a_slow_request_has_the_words_of_the_menu(ctest_t *test) {
    CHECK(test, titled(TIMEROW_CALL, "money.list", "Money, list"));
    CHECK(test, titled(TIMEROW_CALL, "money.set_the_income", "Money, set the income"));
    CHECK(test, titled(TIMEROW_PAGE, "money", "Money"));
}

static void t_a_name_nobody_knows_has_no_title(ctest_t *test) {
    CHECK(test, titled(TIMEROW_CALL, "nothing.list", ""));
    CHECK(test, titled(TIMEROW_CALL, "money", ""));
    CHECK(test, titled(TIMEROW_PAGE, "nowhere", ""));
}

static void t_a_person_who_may_not_see_it_costs_nothing(ctest_t *test) {
    face_day_ask ask = {.look = &club_look_system_slowest, .owner = true, .viewer = true, .now_utc = NOW_S};
    memset(&held, 0, sizeof held);
    clubd_page_system_told(&held, &ports, &ask);
    CHECK(test, ask.system == NULL);
    CHECK_EQ_I64(test, held.taken_utc, 0);
}

CTEST_SUITE("clubd_page_system",
            {"a_slow_request_has_the_words_of_the_menu", t_a_slow_request_has_the_words_of_the_menu},
            {"a_name_nobody_knows_has_no_title", t_a_name_nobody_knows_has_no_title},
            {"a_person_who_may_not_see_it_costs_nothing", t_a_person_who_may_not_see_it_costs_nothing})
