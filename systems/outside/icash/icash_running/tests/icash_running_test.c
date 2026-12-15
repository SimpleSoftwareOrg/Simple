#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_running/icash_running.h"

enum { START_S = 1800036000, LENGTH_S = 14400, HORIZON_S = 4095, CANCELLED = 3 };

static outside_venue_venue venue;

static void placed(uint8_t index, int64_t start_utc, uint8_t status) {
    outside_venue_event *entry = &venue.calendar.events[index];
    entry->core.start_utc = start_utc;
    entry->core.end_utc = start_utc + LENGTH_S;
    entry->core.brand = 1;
    entry->core.status = status;
    entry->core.event_id[15] = index;
    entry->used = 1;
    venue.calendar.n_events = index + 1u;
}

static void t_an_event_runs_from_its_lead_to_its_tail(ctest_t *test) {
    memset(&venue, 0, sizeof venue);
    placed(0, START_S, 1);
    CHECK(test, !icash_running_open(&venue, START_S - ICASH_RUNNING_LEAD_S - 1));
    CHECK(test, icash_running_open(&venue, START_S - ICASH_RUNNING_LEAD_S));
    CHECK(test, icash_running_open(&venue, START_S + LENGTH_S + ICASH_RUNNING_TAIL_S - 1));
    CHECK(test, !icash_running_open(&venue, START_S + LENGTH_S + ICASH_RUNNING_TAIL_S));
    CHECK(test, !icash_running_open(NULL, START_S));
    CHECK(test, !icash_running_open(&venue, INT64_MAX));
    venue.calendar.events[0].core.status = CANCELLED;
    CHECK(test, !icash_running_open(&venue, START_S));
}

static void t_the_next_opening_is_the_earliest_lead_within_the_horizon(ctest_t *test) {
    int64_t now_utc = START_S - ICASH_RUNNING_LEAD_S - 600;
    memset(&venue, 0, sizeof venue);
    placed(0, START_S + 300, 1);
    placed(1, START_S, 2);
    placed(2, START_S - 60, CANCELLED);
    CHECK_EQ_I64(test, icash_running_next_open(&venue, now_utc, HORIZON_S), START_S - ICASH_RUNNING_LEAD_S);
    CHECK_EQ_I64(test, icash_running_next_open(&venue, START_S - ICASH_RUNNING_LEAD_S, HORIZON_S), START_S + 300 - ICASH_RUNNING_LEAD_S);
    CHECK_EQ_I64(test, icash_running_next_open(&venue, START_S + 300, HORIZON_S), INT64_MAX);
    CHECK_EQ_I64(test, icash_running_next_open(NULL, now_utc, HORIZON_S), INT64_MAX);
    CHECK_EQ_I64(test, icash_running_next_open(&venue, INT64_MAX - ICASH_RUNNING_LEAD_S - HORIZON_S - 1, HORIZON_S), INT64_MAX);
}

CTEST_SUITE("icash_running",
            {"an_event_runs_from_its_lead_to_its_tail", t_an_event_runs_from_its_lead_to_its_tail},
            {"the_next_opening_is_the_earliest_lead_within_the_horizon",
             t_the_next_opening_is_the_earliest_lead_within_the_horizon})
