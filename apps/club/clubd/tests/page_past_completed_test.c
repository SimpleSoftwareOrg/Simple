#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/plan/clubd_page_ways.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

static const int64_t NIGHT_AFTER = 1800090000;
static const int64_t NIGHT_LOOK_AT = 1800050000;

static venue_calendar_calendar *past_cal(void) {
    return (venue_calendar_calendar *)(uintptr_t)clubd_page_state(&clubd_kit_sim.memory.pages.ports, "venue.calendar",
                                                                   sizeof(venue_calendar_calendar));
}

static bool past_mark(uint8_t number, uint8_t status) {
    venue_calendar_calendar *held = past_cal();
    for (size_t slot = 0; held != NULL && slot < VENUE_CALENDAR_EVENTS_CAP; slot++) {
        if (held->events[slot].used == 0 || held->events[slot].core.event_id[15] != number) continue;
        held->events[slot].core.status = status;
        return true;
    }
    return false;
}

typedef struct past_event_spec {
    int64_t start;
    int64_t end;
    const char *name;
    uint8_t number;
    uint8_t status;
    uint8_t reserved[6];
} past_event_spec;

static bool past_add_event(past_event_spec spec) {
    venue_calendar_calendar *held = past_cal();
    if (held == NULL || held->n_events >= VENUE_CALENDAR_EVENTS_CAP) return false;
    venue_calendar_entry *entry = &held->events[held->n_events++];
    memset(entry, 0, sizeof *entry);
    entry->used = 1;
    entry->core.event_id[0] = 0xE1;
    entry->core.event_id[15] = spec.number;
    entry->core.start_utc = spec.start;
    entry->core.end_utc = spec.end;
    entry->core.brand = 1;
    entry->core.kind = 1;
    entry->core.status = spec.status;
    size_t length = strlen(spec.name);
    if (length > sizeof entry->name - 1u) length = sizeof entry->name - 1u;
    memcpy(entry->name, spec.name, length);
    return true;
}

static bool past_shows(const char *target, const char *token) {
    hostsim_wall_set(&clubd_kit_sim, NIGHT_AFTER);
    if (!page_kit_wait() || !past_mark(1, VENUE_CALENDAR_STATUS_COMPLETED)) return false;
    return page_kit_get(target, token) == 200;
}

static void t_a_completed_night_stands_among_the_earlier_ones_and_opens(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    CHECK(test, past_shows("/look?at=/nights&wide=412&line=38", "page02"));
    CHECK(test, page_kit_says("\"title_short\":\"Masks and Mirrors\",\"night_day\":\"2027-01-15\",\"other_year\":false,\"start_at\":\"2027-01-15T21:30\""));
}

static void t_the_page_of_a_completed_night_has_money_for_the_owner_only(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    CHECK(test, past_shows("/look?at=/night/2027-01-15&wide=412&line=38", "page01"));
    CHECK(test, page_kit_says("Masks and Mirrors") && page_kit_says("### Money"));
    CHECK(test, past_shows("/look?at=/night/2027-01-15&wide=412&line=38", "page02"));
    CHECK(test, page_kit_says("Masks and Mirrors") && !page_kit_says("### Money"));
}

static bool past_clear_night(const char *date) {
    venue_calendar_calendar *held = past_cal();
    if (held == NULL) return false;
    held->n_events = 0;
    memset(held->events, 0, sizeof held->events);
    (void)date;
    return true;
}

static uint16_t past_open_night(const char *date, const char *token) {
    char target[96];
    (void)snprintf(target, sizeof target, "/look?at=/night/%s&wide=412&line=38", date);
    clubd_kit_sim.client_count = 0;
    return page_kit_get(target, token);
}

static bool past_follows(const char *title) {
    char wanted[96];
    (void)snprintf(wanted, sizeof wanted, "\"title\":\"%s\"", title);
    const char *event = strstr(page_kit_reply, wanted);
    const char *first = event == NULL ? NULL : strstr(event, "\"first\":");
    return first != NULL && strncmp(first, "\"first\":false", 13) == 0;
}

static void past_check_first_cases(ctest_t *test) {
    CHECK(test, past_add_event((past_event_spec){1800127800, 1800142200, "Solo Show", 1, VENUE_CALENDAR_STATUS_PUBLISHED, {0}}));
    CHECK_EQ_U64(test, past_open_night("2027-01-16", "page02"), 200);
    CHECK(test, page_kit_says("\"title\":\"# Solo Show\"") && page_kit_says("\"start_at\":\"2027-01-16T21:30\",\"end_at\":\"2027-01-17T01:30\""));
    CHECK(test, past_add_event((past_event_spec){1800133200, 1800147600, "Second Show", 2, VENUE_CALENDAR_STATUS_PUBLISHED, {0}}));
    CHECK_EQ_U64(test, past_open_night("2027-01-16", "page02"), 200);
    CHECK(test, page_kit_says("\"title\":\"# Solo Show\"") && past_follows("Second Show"));
}

static void past_check_cancelled_and_draft(ctest_t *test) {
    CHECK(test, past_mark(1, 3));
    CHECK_EQ_U64(test, past_open_night("2027-01-16", "page02"), 200);
    CHECK(test, page_kit_says("\"title\":\"# Solo Show\"") && page_kit_says("\"state\":\"cancelled\""));
    CHECK(test, past_clear_night("2027-01-16"));
    CHECK(test, past_add_event((past_event_spec){1800120600, 1800124200, "Draft Early", 3, 0, {0}}));
    CHECK(test, past_add_event((past_event_spec){1800127800, 1800142200, "Public Late", 4, VENUE_CALENDAR_STATUS_PUBLISHED, {0}}));
    CHECK_EQ_U64(test, past_open_night("2027-01-16", "page02"), 200);
    CHECK(test, page_kit_says("\"title\":\"# Public Late\"") && past_follows("Draft Early"));
}

static void t_the_title_is_the_first_event_of_the_list(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    hostsim_wall_set(&clubd_kit_sim, NIGHT_LOOK_AT);
    CHECK(test, past_clear_night("2027-01-16"));
    past_check_first_cases(test);
    past_check_cancelled_and_draft(test);
}

static void past_check_forty_one(ctest_t *test) {
    CHECK(test, past_clear_night("2027-01-16"));
    for (uint8_t num = 1; num <= 41; num++) {
        char label[24];
        (void)snprintf(label, sizeof label, "Many %02u", num);
        CHECK(test, past_add_event((past_event_spec){1800127800 + (int64_t)num * 60, 1800131400 + (int64_t)num * 60,
                                                     label, num, VENUE_CALENDAR_STATUS_PUBLISHED, {0}}));
    }
    CHECK_EQ_U64(test, past_open_night("2027-01-16", "page02"), 200);
    CHECK(test, page_kit_says("\"title\":\"# Many 01\"") && past_follows("Many 02"));
}

static void t_the_title_over_on_and_forty_one(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    hostsim_wall_set(&clubd_kit_sim, 1800125000);
    CHECK(test, past_clear_night("2027-01-16"));
    CHECK(test, past_add_event((past_event_spec){1800110000, 1800120000, "Already Over", 1, VENUE_CALENDAR_STATUS_PUBLISHED, {0}}));
    CHECK(test, past_add_event((past_event_spec){1800127800, 1800142200, "Still Coming", 2, VENUE_CALENDAR_STATUS_PUBLISHED, {0}}));
    CHECK_EQ_U64(test, past_open_night("2027-01-16", "page02"), 200);
    CHECK(test, page_kit_says("\"title\":\"# Already Over\"") && page_kit_says("\"what\":\"over\""));
    CHECK(test, page_kit_says("\"title\":\"Still Coming\"") && page_kit_says("\"first\":false"));
    past_check_forty_one(test);
}

static void t_no_event_keeps_the_day_as_title(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    CHECK_EQ_U64(test, past_open_night("2027-01-13", "page02"), 200);
    CHECK(test, page_kit_says("\"title\":\"Wednesday 13 January\"") && page_kit_says("\"# Wednesday 13 January\""));
    CHECK(test, page_kit_says("\"events_count\":0"));
}

static void t_a_second_event_has_its_title_and_its_cards(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    CHECK(test, past_add_event((past_event_spec){1800133200, 1800147600, "Late Room", 8, VENUE_CALENDAR_STATUS_PUBLISHED, {0}}));
    CHECK_EQ_U64(test, past_open_night("2027-01-16", "page02"), 200);
    CHECK(test, page_kit_says("\"title\":\"# Velvet Saturday\""));
    CHECK(test, past_follows("Late Room"));
    CHECK(test, page_kit_says("\"juiSize\":\"title\""));
}

static void past_check_no_others(ctest_t *test, const char *token, bool may_see_bar) {
    CHECK_EQ_U64(test, past_open_night("2027-01-16", token), 200);
    CHECK(test, !page_kit_says("Owner Example") && !page_kit_says("Door Example") && !page_kit_says("Coat Example"));
    if (!may_see_bar) CHECK(test, !page_kit_says("Bar Example"));
}

static void t_nobody_else_at_work_is_ever_named(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n") && page_kit_club());
    past_check_no_others(test, "page01", false);
    past_check_no_others(test, "page02", true);
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    past_check_no_others(test, "service_reader", false);
}

static void t_no_shift_no_card(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    CHECK(test, past_clear_night("2027-01-16"));
    CHECK(test, past_add_event((past_event_spec){1800127800, 1800142200, "No Shift Event", 9, VENUE_CALENDAR_STATUS_PUBLISHED, {0}}));
    CHECK_EQ_U64(test, past_open_night("2027-01-16", "page02"), 200);
    CHECK(test, page_kit_says("\"mine\":[]"));
}

static void t_a_line_up_not_known_has_no_card_and_no_word(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    CHECK(test, past_clear_night("2027-01-16"));
    CHECK(test, past_add_event((past_event_spec){1800127800, 1800142200, "No Line Up", 9, VENUE_CALENDAR_STATUS_PUBLISHED, {0}}));
    CHECK_EQ_U64(test, past_open_night("2027-01-16", "page02"), 200);
    CHECK(test, page_kit_says("\"line_up\":null,\"line_up_more_count\":null,\"about\":null"));
    CHECK(test, !page_kit_says("Line-up missing") && !page_kit_says("Not in the calendar yet"));
}

static void t_an_event_with_nothing_but_times_has_no_card(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    CHECK(test, past_clear_night("2027-01-16"));
    CHECK(test, past_add_event((past_event_spec){1800127800, 1800142200, "Bare Event", 9, VENUE_CALENDAR_STATUS_PUBLISHED, {0}}));
    CHECK_EQ_U64(test, past_open_night("2027-01-16", "page02"), 200);
    CHECK(test, page_kit_says("\"mine\":[]") && page_kit_says("\"line_up\":null,\"line_up_more_count\":null,\"about\":null"));
    CHECK(test, page_kit_says("\"dress\":null") && page_kit_says("\"tickets\":[]"));
}

static void t_a_failed_calendar_keeps_day_and_sentence(ctest_t *test) {
    static pageblocks_plan plan;
    static clubd_page_night_fill room;
    memset(&plan, 0, sizeof plan);
    memset(&room, 0, sizeof room);
    plan.page.title = core_str_from_cstr("Saturday 16 January");
    clubd_page_night_ask asked = {.calendar = NULL, .scratch = NULL,
                                  .night_text = core_str_from_cstr("2027-01-16"), .now_utc = NIGHT_LOOK_AT};
    clubd_page_night_around(&asked, &plan, &room);
    CHECK_EQ_MEM(test, plan.page.title.ptr, plan.page.title.len, "Saturday 16 January", 19);
    CHECK_EQ_U64(test, plan.page.earlier.address.len, 0);
    CHECK_EQ_U64(test, plan.page.later.address.len, 0);
}

CTEST_SUITE("page_past_completed",
            {"a_completed_night_stands_among_the_earlier_ones_and_opens", t_a_completed_night_stands_among_the_earlier_ones_and_opens},
            {"the_page_of_a_completed_night_has_money_for_the_owner_only", t_the_page_of_a_completed_night_has_money_for_the_owner_only},
            {"the_title_is_the_first_event_of_the_list", t_the_title_is_the_first_event_of_the_list},
            {"the_title_over_on_and_forty_one", t_the_title_over_on_and_forty_one},
            {"no_event_keeps_the_day_as_title", t_no_event_keeps_the_day_as_title},
            {"a_second_event_has_its_title_and_its_cards", t_a_second_event_has_its_title_and_its_cards},
            {"nobody_else_at_work_is_ever_named", t_nobody_else_at_work_is_ever_named},
            {"no_shift_no_card", t_no_shift_no_card},
            {"a_line_up_not_known_has_no_card_and_no_word", t_a_line_up_not_known_has_no_card_and_no_word},
            {"an_event_with_nothing_but_times_has_no_card", t_an_event_with_nothing_but_times_has_no_card},
            {"a_failed_calendar_keeps_day_and_sentence", t_a_failed_calendar_keeps_day_and_sentence})
