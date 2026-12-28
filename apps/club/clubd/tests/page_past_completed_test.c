#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

static const int64_t NIGHT_AFTER = 1800090000;

static bool past_mark(uint8_t number, uint8_t status) {
    venue_calendar_calendar *held = (venue_calendar_calendar *)(uintptr_t)clubd_page_state(&clubd_kit_sim.memory, "venue.calendar",
                                                                                           sizeof(venue_calendar_calendar));
    for (size_t slot = 0; held != NULL && slot < VENUE_CALENDAR_EVENTS_CAP; slot++) {
        if (held->events[slot].used == 0 || held->events[slot].core.event_id[15] != number) continue;
        held->events[slot].core.status = status;
        return true;
    }
    return false;
}

static bool past_shows(const char *target, const char *token) {
    hostsim_wall_set(&clubd_kit_sim, NIGHT_AFTER);
    if (!page_kit_wait() || !past_mark(1, VENUE_CALENDAR_STATUS_COMPLETED)) return false;
    return page_kit_get(target, token) == 200;
}

static void t_a_completed_night_stands_among_the_earlier_ones_and_opens(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    CHECK(test, past_shows("/look?at=/nights&wide=412&line=38", "page02"));
    CHECK(test, page_kit_says("\"day_short\":\"Fri 15 Jan\",\"end_words\":\"21:30\",\"title_short\":\"Masks and Mirrors\""));
    CHECK(test, !page_kit_says("\"end_words\":\"Over\""));
}

static void t_the_page_of_a_completed_night_has_money_for_the_owner_only(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n") && page_kit_club());
    CHECK(test, past_shows("/look?at=/night/2027-01-15&wide=412&line=38", "page01"));
    CHECK(test, page_kit_says("Masks and Mirrors") && page_kit_says("### Money"));
    CHECK(test, past_shows("/look?at=/night/2027-01-15&wide=412&line=38", "page02"));
    CHECK(test, page_kit_says("Masks and Mirrors") && !page_kit_says("### Money"));
}

CTEST_SUITE("page_past_completed",
            {"a_completed_night_stands_among_the_earlier_ones_and_opens", t_a_completed_night_stands_among_the_earlier_ones_and_opens},
            {"the_page_of_a_completed_night_has_money_for_the_owner_only", t_the_page_of_a_completed_night_has_money_for_the_owner_only})
