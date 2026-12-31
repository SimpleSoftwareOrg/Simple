#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "tools/dump/new/tests/dumpkit.h"
#include "tools/fill/fill.h"

enum { LINES_MAX = 256 };

static char said[LINES_MAX][CLUBD_STATUS_LINE_BYTES];
static uint32_t said_count;
static uint32_t said_errors;
static uint32_t said_room;

static const fill_list *const every_list[] = {&fill_venue, &fill_money, &fill_trade, &fill_posting, &fill_house, &fill_others};

static bool collect(void *context, core_str_t text) {
    (void)context;
    if (said_count == said_room || text.len >= CLUBD_STATUS_LINE_BYTES) return false;
    memcpy(said[said_count], text.ptr, text.len);
    said[said_count++][text.len] = '\0';
    return true;
}

static void collect_line(void *context, clubd_line *line) {
    line->lost = !collect(context, line->text);
    if (line->error && !line->lost) said_errors++;
}

static const clubd_status_sink_ops collect_sink_ops = {collect_line};

static clubd_status_sink fresh_sink(uint32_t lines) {
    said_count = 0;
    said_errors = 0;
    said_room = lines;
    return (clubd_status_sink){NULL, &collect_sink_ops};
}

static uint32_t count_lines(const char *text) {
    uint32_t found = 0;
    for (uint32_t line = 0; line < said_count; line++) found += strstr(said[line], text) != NULL ? 1u : 0u;
    return found;
}

static const fill_table *events_table(void) {
    for (size_t index = 0; index < fill_venue.count; index++) {
        if (strcmp(fill_venue.tables[index].state, "venue.calendar") == 0 && strcmp(fill_venue.tables[index].table, "events") == 0) {
            return &fill_venue.tables[index];
        }
    }
    return NULL;
}

static const evplan *invented_club(void) {
    dump_new_report report;
    if (!dumpkit_prepare_rich() || dumpkit_dump_new(&report) != DUMP_NEW_OK || dumpkit_replay() == NULL) return NULL;
    return &dumpkit_replay()->plan;
}

static void t_an_entry_counts_when_one_byte_of_it_is_set(ctest_t *test) {
    static venue_calendar_calendar calendar;
    const fill_table *table = events_table();
    if (table == NULL) {
        CHECK(test, false);
        return;
    }
    memset(&calendar, 0, sizeof calendar);
    CHECK_EQ_U64(test, fill_places(table), VENUE_CALENDAR_EVENTS_CAP);
    CHECK_EQ_U64(test, fill_used(table, &calendar), 0);
    ((unsigned char *)&calendar.events[0])[sizeof calendar.events[0] - 1u] = 1;
    memset(&calendar.events[VENUE_CALENDAR_EVENTS_CAP - 1], 1, sizeof calendar.events[0]);
    calendar.n_series = 1;
    CHECK_EQ_U64(test, fill_used(table, &calendar), 2);
}

static void t_an_event_that_is_over_has_no_part_in_the_coming_ones(ctest_t *test) {
    static drafting_state book;
    const fill_table *table = NULL;
    for (size_t index = 0; index < fill_posting.count; index++) {
        if (fill_posting.tables[index].kind == FILL_COUNTED) table = &fill_posting.tables[index];
    }
    if (table == NULL) {
        CHECK(test, false);
        return;
    }
    memset(&book, 0, sizeof book);
    book.last_now_utc = 1000;
    CHECK_EQ_U64(test, fill_places(table), DRAFTING_EVENTS_CAP);
    CHECK_EQ_U64(test, fill_used(table, &book), 0);
    book.events[0].has_core = 1;
    book.events[0].core.end_utc = 999;
    book.events[1].has_core = 1;
    book.events[1].core.end_utc = 1000;
    book.events[2].core.end_utc = 2000;
    CHECK_EQ_U64(test, fill_used(table, &book), 1);
    book.events[DRAFTING_EVENTS_CAP - 1].has_core = 1;
    book.events[DRAFTING_EVENTS_CAP - 1].core.end_utc = 2000;
    CHECK_EQ_U64(test, fill_used(table, &book), 2);
}

static void t_percents_of_the_places(ctest_t *test) {
    const fill_table places = {.entry_bytes = 2, .room = 128, .kind = FILL_PLACES};
    const fill_table most = {.room = UINT32_MAX, .kind = FILL_NUMBER};
    const fill_table lost = {.room = 0, .kind = FILL_LOST};
    CHECK_EQ_U64(test, fill_percent(&places, 0), 0);
    CHECK_EQ_U64(test, fill_percent(&places, 51), 79);
    CHECK_EQ_U64(test, fill_percent(&places, 52), 81);
    CHECK_EQ_U64(test, fill_percent(&places, 64), 100);
    CHECK_EQ_U64(test, fill_percent(&most, UINT32_MAX), 100);
    CHECK_EQ_U64(test, fill_percent(&lost, 0), 0);
    CHECK_EQ_U64(test, fill_percent(&lost, 1), 0);
}

static void t_one_byte_makes_a_place_used(ctest_t *test) {
    static const uint32_t widths[] = {1, 2, 24};
    unsigned char state[48];
    for (size_t width = 0; width < sizeof widths / sizeof widths[0]; width++) {
        const fill_table places = {.entry_bytes = widths[width], .room = sizeof state, .kind = FILL_PLACES};
        memset(state, 0, sizeof state);
        CHECK_EQ_U64(test, fill_used(&places, state), 0);
        for (uint32_t at_byte = 0; at_byte < sizeof state; at_byte++) {
            state[at_byte] = 1;
            CHECK_EQ_U64(test, fill_used(&places, state), 1);
            state[at_byte] = 0;
        }
        memset(state, 1, sizeof state);
        CHECK_EQ_U64(test, fill_used(&places, state), fill_places(&places));
    }
}

static void t_a_counter_is_a_number_of_four_bytes(ctest_t *test) {
    uint32_t counters = 0;
    for (size_t list = 0; list < sizeof every_list / sizeof every_list[0]; list++) {
        for (size_t index = 0; index < every_list[list]->count; index++) {
            const fill_table *table = &every_list[list]->tables[index];
            if (table->kind != FILL_NUMBER && table->kind != FILL_LOST) continue;
            CHECK_EQ_U64(test, table->entry_bytes, sizeof(uint32_t));
            counters++;
        }
    }
    CHECK(test, counters > 0);
}

static void t_every_table_is_found_in_a_club_and_one_line_each(ctest_t *test) {
    const evplan *plan = invented_club();
    uint32_t tables = 0;
    char total[64];
    for (size_t list = 0; list < sizeof every_list / sizeof every_list[0]; list++) tables += (uint32_t)every_list[list]->count;
    if (plan == NULL) {
        CHECK(test, false);
        return;
    }
    CHECK_EQ_I64(test, fill_say(plan, fresh_sink(LINES_MAX)), FILL_OK);
    CHECK_EQ_U64(test, said_errors, 0);
    CHECK_EQ_U64(test, said_count, tables + 1u);
    (void)snprintf(total, sizeof total, "tables total=%u over=0", (unsigned)tables);
    CHECK_EQ_STR(test, said[tables], total);
    CHECK_EQ_U64(test, count_lines(" venue venue.calendar events"), 1);
    CHECK_EQ_U64(test, count_lines("used=0 of=512 venue venue.calendar events"), 0);
    CHECK_EQ_I64(test, fill_say(plan, fresh_sink(tables)), FILL_FAILED);
}

static void t_a_table_over_the_mark_is_named_and_counted(ctest_t *test) {
    const evplan *plan = invented_club();
    const fill_table *table = events_table();
    uint32_t bytes = 0;
    uint16_t selector;
    unsigned char *state;
    if (table == NULL || plan == NULL) {
        CHECK(test, false);
        return;
    }
    selector = evplan_selector_named(plan, 0, table->state);
    state = (unsigned char *)(uintptr_t)evplan_state(plan, 0, selector, &bytes);
    CHECK_EQ_U64(test, bytes, sizeof(venue_calendar_calendar));
    memset(state + table->start, 1, table->room);
    CHECK_EQ_I64(test, fill_say(plan, fresh_sink(LINES_MAX)), FILL_OVER);
    CHECK_EQ_U64(test, count_lines("OVER 100% used=512 of=512 venue venue.calendar events"), 1);
    CHECK_EQ_U64(test, count_lines("OVER"), 1);
    CHECK_EQ_U64(test, count_lines(" over=1"), 1);
}

static uint16_t system_of(const evplan *plan, const char *name) {
    for (uint16_t system = 0; system < evplan_system_count(plan); system++) {
        if (strcmp(plan->application->systems[system]->name, name) == 0) return system;
    }
    return EVPLAN_NONE;
}

static void t_a_loss_is_said_and_is_not_a_full_table(ctest_t *test) {
    const evplan *plan = invented_club();
    uint16_t system = plan == NULL ? EVPLAN_NONE : system_of(plan, "house");
    uint32_t bytes = 0;
    cases_text *state;
    if (system == EVPLAN_NONE) {
        CHECK(test, false);
        return;
    }
    state = (cases_text *)(uintptr_t)evplan_state(plan, system, evplan_selector_named(plan, system, "cases.text"), &bytes);
    CHECK_EQ_U64(test, bytes, sizeof *state);
    state->dropped = 3;
    CHECK_EQ_I64(test, fill_say(plan, fresh_sink(LINES_MAX)), FILL_OK);
    CHECK_EQ_U64(test, count_lines("lost 3 house cases.text dropped"), 1);
    CHECK_EQ_U64(test, count_lines(" over=0"), 1);
}

static void t_without_files_or_a_plan_nothing_is_said(ctest_t *test) {
    evreplay_report report;
    CHECK_EQ_I64(test, fill_say(NULL, fresh_sink(LINES_MAX)), FILL_FAILED);
    CHECK_EQ_I64(test, fill_print((ports_kfs_t){0}, fresh_sink(LINES_MAX), &report), FILL_FAILED);
    CHECK_EQ_U64(test, said_count, 0);
}

CTEST_SUITE("fill", {"an_entry_counts_when_one_byte_of_it_is_set", t_an_entry_counts_when_one_byte_of_it_is_set},
            {"an_event_that_is_over_has_no_part_in_the_coming_ones", t_an_event_that_is_over_has_no_part_in_the_coming_ones},
            {"percents_of_the_places", t_percents_of_the_places},
            {"one_byte_makes_a_place_used", t_one_byte_makes_a_place_used},
            {"a_counter_is_a_number_of_four_bytes", t_a_counter_is_a_number_of_four_bytes},
            {"every_table_is_found_in_a_club_and_one_line_each", t_every_table_is_found_in_a_club_and_one_line_each},
            {"a_table_over_the_mark_is_named_and_counted", t_a_table_over_the_mark_is_named_and_counted},
            {"a_loss_is_said_and_is_not_a_full_table", t_a_loss_is_said_and_is_not_a_full_table},
            {"without_files_or_a_plan_nothing_is_said", t_without_files_or_a_plan_nothing_is_said})
