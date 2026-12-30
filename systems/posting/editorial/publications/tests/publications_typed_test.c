#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

typedef struct typed_report {
    const char *number;
    uint8_t actor;
    uint8_t confirmed;
} typed_report;

static const publications_record *typed_record(void) {
    return publications_at(publications_bench_book(), 0u);
}

static bool typed_tell(const typed_report *report) {
    editorial_pub_live live = {.live_utc = 1797000500, .channel = 1u, .actor = report->actor, .confirmed = report->confirmed};
    size_t bytes = report->number == NULL ? 0u : strlen(report->number);
    if (bytes > EDITORIAL_REMOTE_ID_MAX) return false;
    live.remote_id_bytes = (uint16_t)bytes;
    memcpy(live.pub_id, typed_record()->pub_id, sizeof live.pub_id);
    return bench_fold_live(&live, report->number, NULL);
}

static bool typed_person(const char *number) {
    return typed_tell(&(typed_report){number, EDITORIAL_PUB_ACTOR_PERSON, 0u});
}

static bool typed_look(const char *number) {
    return typed_tell(&(typed_report){number, EDITORIAL_PUB_ACTOR_SYSTEM, 1u});
}

static bool typed_open(uint8_t state) {
    editorial_pub_due due = bench_make_due(1u, 1u, 1u, EDITORIAL_MODE_API);
    return publications_bench_open() && bench_seed_to_state(&due, state, 0u);
}

static bool typed_is(uint8_t mark, const char *number) {
    core_str_t stored = publications_remote_id(publications_bench_book(), typed_record());
    return typed_record()->is_number_typed == mark && stored.len == strlen(number) && memcmp(stored.ptr, number, stored.len) == 0;
}

static void t_typed_a_look_never_clears_the_mark(ctest_t *test) {
    CHECK(test, typed_open(EDITORIAL_PUB_UNKNOWN_STATE));
    CHECK(test, typed_person("live3") && typed_is(1u, "live3"));
    CHECK(test, typed_look("live3") && typed_is(1u, "live3"));
    CHECK(test, typed_look(NULL) && typed_is(1u, "live3"));
    CHECK_EQ_U64(test, typed_record()->actor, EDITORIAL_PUB_ACTOR_SYSTEM);
    CHECK_EQ_U64(test, typed_record()->confirmed, 1u);
    CHECK(test, typed_look("place/live3") && typed_is(1u, "place/live3"));
}

static void t_typed_a_person_who_keeps_the_number_keeps_the_mark(ctest_t *test) {
    CHECK(test, typed_open(EDITORIAL_PUB_UNKNOWN_STATE));
    CHECK(test, typed_person("live3") && typed_look(NULL));
    CHECK(test, typed_person("live3") && typed_is(1u, "live3"));
    CHECK(test, typed_person(NULL) && typed_is(1u, "live3"));
    CHECK(test, typed_person("live4") && typed_is(1u, "live4"));
}

static void t_typed_a_number_simple_got_itself_has_no_mark(ctest_t *test) {
    CHECK(test, typed_open(EDITORIAL_PUB_IN_FLIGHT_STATE));
    CHECK(test, typed_tell(&(typed_report){"live1", EDITORIAL_PUB_ACTOR_SYSTEM, 0u}) && typed_is(0u, "live1"));
    CHECK(test, typed_person("live1") && typed_is(0u, "live1"));
    CHECK(test, typed_person(NULL) && typed_is(0u, "live1"));
    CHECK(test, typed_person("live2") && typed_is(1u, "live2"));
}

static void t_typed_online_without_a_number_types_nothing(ctest_t *test) {
    CHECK(test, typed_open(EDITORIAL_PUB_UNKNOWN_STATE));
    CHECK(test, typed_person(NULL) && typed_is(0u, ""));
    CHECK(test, typed_look("live1") && typed_is(0u, "live1"));
    CHECK(test, typed_open(EDITORIAL_PUB_UNKNOWN_STATE));
    CHECK(test, typed_person(NULL) && typed_person("live3") && typed_is(1u, "live3"));
}

CTEST_SUITE("publications_typed",
            {"a_look_never_clears_the_mark", t_typed_a_look_never_clears_the_mark},
            {"a_person_who_keeps_the_number_keeps_the_mark", t_typed_a_person_who_keeps_the_number_keeps_the_mark},
            {"a_number_simple_got_itself_has_no_mark", t_typed_a_number_simple_got_itself_has_no_mark},
            {"online_without_a_number_types_nothing", t_typed_online_without_a_number_types_nothing})
