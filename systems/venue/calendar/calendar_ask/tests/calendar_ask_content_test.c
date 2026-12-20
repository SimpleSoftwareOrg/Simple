#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_ask/tests/calendar_ask_bench.h"

static void t_get_event_content_accepts_a_uuid_event_id(ctest_t *test) {
    calendar_content_answered answered = {.outcome = CALENDAR_CONTENT_OUTCOME_CONTENT};
    answered.event_id[0] = 0xE1;
    answered.event_id[15] = 0x01;
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, calendar_ask_bench_content_read_is("{\"event_id\":\"e1000000-0000-0000-0000-000000000001\"}",
                                                    &answered));
}

static void t_get_event_content_refuses_missing_unknown_and_bad_event_id(ctest_t *test) {
    CHECK(test, calendar_ask_bench_standard());
    CHECK(test, calendar_ask_bench_content_refused("{}", "event_id is required"));
    CHECK(test, calendar_ask_bench_content_refused("{\"event_id\":\"not-a-uuid\"}",
                                                   "event_id must be a UUID string"));
    CHECK(test, calendar_ask_bench_content_refused(
                    "{\"event_id\":\"e1000000-0000-0000-0000-000000000001\",\"extra\":1}",
                    "unknown argument; the argument is event_id"));
}

CTEST_SUITE("calendar_ask_content",
            {"get_event_content_accepts_a_uuid_event_id", t_get_event_content_accepts_a_uuid_event_id},
            {"get_event_content_refuses_missing_unknown_and_bad_event_id",
             t_get_event_content_refuses_missing_unknown_and_bad_event_id})
