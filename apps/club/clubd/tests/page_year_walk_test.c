#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/staff/shifts/shifts.h"

enum { WALK_EVE_EVENT = 1, WALK_NEXT_EVENT = 2 };

static const int64_t EVE_22_00 = 1798747200;
static const int64_t NEW_YEAR_11_00 = 1798794000;
static const int64_t NEW_YEAR_22_00 = 1798833600;
static const int64_t NEXT_04_00 = 1798855200;
static const int64_t walk_running[] = {1798752600, 1798756200, 1798779540, 1798779600, 1798793940};

static const char WALK_SHIFT[] = "\"start_at\":\"2026-12-31T22:00\",\"end_at\":\"2027-01-01T11:00\"";
static const char WALK_CHOSEN[] = "\"chosen_day\":\"2026-12-31\"";
static const char WALK_COMING[] = "\"day\":\"2026-12-31\"";
static const char WALK_EARLIER[] = "\"title_short\":\"Masks and Mirrors\",\"night_day\":\"2026-12-31\",\"other_year\":true,\"start_at\":\"2026-12-31T22:00\"";

static bool walk_second;

static venue_calendar_entry *walk_entry(uint8_t number) {
    venue_calendar_calendar *held = (venue_calendar_calendar *)(uintptr_t)clubd_page_state(&clubd_kit_sim.memory.pages.ports, "venue.calendar",
                                                                                           sizeof(venue_calendar_calendar));
    for (size_t slot = 0; held != NULL && slot < VENUE_CALENDAR_EVENTS_CAP; slot++) {
        if (held->events[slot].used != 0 && held->events[slot].core.event_id[15] == number) return &held->events[slot];
    }
    return NULL;
}

static bool walk_move(uint8_t number, int64_t start, int64_t end) {
    shifts_roster *roster = (shifts_roster *)(uintptr_t)clubd_page_state(&clubd_kit_sim.memory.pages.ports, "staff.roster", sizeof(shifts_roster));
    venue_calendar_entry *entry = walk_entry(number);
    if (entry == NULL || roster == NULL) return false;
    entry->core.start_utc = start;
    entry->core.end_utc = end;
    for (uint32_t index = 0; index < roster->n_events; index++) {
        if (memcmp(roster->event[index].identity, entry->core.event_id, sizeof entry->core.event_id) != 0) continue;
        roster->event[index].start_utc = start;
        roster->event[index].end_utc = end;
    }
    return true;
}

static bool walk_shows(int64_t moment, const char *target) {
    hostsim_wall_set(&clubd_kit_sim, moment);
    if (!page_kit_wait() || !walk_move(WALK_EVE_EVENT, EVE_22_00, NEW_YEAR_11_00)) return false;
    if (walk_second && !walk_move(WALK_NEXT_EVENT, NEW_YEAR_22_00, NEXT_04_00)) return false;
    return page_kit_get(target, "page02") == 200;
}

static bool walk_start(void) {
    return page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club();
}

static void walk_while_it_runs(ctest_t *test, int64_t moment) {
    CHECK(test, walk_shows(moment, page_kit_first) && page_kit_says("\"what\":\"event\",\"title\":\"Masks and Mirrors\""));
    CHECK(test, page_kit_says("\"my_position\":\"Bar\"") && page_kit_says("\"my_end_at\":\"2027-01-01T11:00\""));
}

static void walk_the_nights_while_it_runs(ctest_t *test, int64_t moment) {
    CHECK(test, walk_shows(moment, "/look?at=/nights&wide=412&line=38") && page_kit_says(WALK_COMING));
    CHECK(test, page_kit_says(WALK_CHOSEN) && !page_kit_says("\"coming\":0") && !page_kit_says(WALK_EARLIER));
}

static void walk_the_other_pages_while_it_runs(ctest_t *test, int64_t moment) {
    CHECK(test, walk_shows(moment, "/look?at=/night/2026-12-31&wide=412&line=38") && page_kit_says("Masks and Mirrors"));
    CHECK(test, page_kit_says("\"position_name\":\"Bar\"") && page_kit_says("\"end_at\":\"2027-01-01T11:00\""));
    CHECK(test, walk_shows(moment, "/look?at=/shifts&wide=412&line=38") && page_kit_says(WALK_SHIFT));
}

static void walk_when_it_is_over(ctest_t *test) {
    CHECK(test, walk_shows(NEW_YEAR_11_00, "/look?at=/nights&wide=412&line=38") && page_kit_says(WALK_EARLIER));
    CHECK(test, !page_kit_says(WALK_CHOSEN));
    CHECK(test, walk_shows(NEW_YEAR_11_00, "/look?at=/shifts&wide=412&line=38") && !page_kit_says(WALK_SHIFT));
}

static void walk_past_the_end(ctest_t *test) {
    CHECK(test, walk_shows(NEW_YEAR_11_00 + 1, page_kit_first) && !page_kit_says("Masks and Mirrors"));
    CHECK(test, !page_kit_says("\"begun\":true"));
    CHECK(test, walk_second != page_kit_says("\"what\":\"next\""));
    CHECK(test, walk_shows(NEW_YEAR_11_00, "/look?at=/night/2026-12-31&wide=412&line=38"));
    CHECK(test, page_kit_says("\"what\":\"over\""));
    CHECK(test, page_kit_says("\"end_at\":\"2027-01-01T11:00\""));
}

static void walk_the_night(ctest_t *test) {
    for (size_t index = 0; index < sizeof walk_running / sizeof walk_running[0]; index++) {
        walk_while_it_runs(test, walk_running[index]);
        walk_the_nights_while_it_runs(test, walk_running[index]);
        walk_the_other_pages_while_it_runs(test, walk_running[index]);
    }
    walk_when_it_is_over(test);
    walk_past_the_end(test);
}

static void t_a_night_of_new_year_s_eve_until_late_morning(ctest_t *test) {
    walk_second = false;
    CHECK(test, walk_start());
    walk_the_night(test);
}

static void t_with_a_second_event_on_the_evening_after(ctest_t *test) {
    walk_second = true;
    CHECK(test, walk_start());
    walk_the_night(test);
    CHECK(test, walk_shows(walk_running[4], "/look?at=/nights&wide=412&line=38") && page_kit_says("Velvet Saturday"));
}

CTEST_SUITE("page_year_walk",
            {"a_night_of_new_year_s_eve_until_late_morning", t_a_night_of_new_year_s_eve_until_late_morning},
            {"with_a_second_event_on_the_evening_after", t_with_a_second_event_on_the_evening_after})
