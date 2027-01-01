#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/src/pageserve_internal.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

static const char LOOK[] = "/look?at=/&wide=412&line=38";

static uint32_t pageserve_rate_filled(uint32_t number, pageserve_kind kind) {
    uint32_t count = 0;
    while (count < 1000 && pageserve_rate_take(&pageserve_kit_driver.counters, number, kind, pageserve_now(&pageserve_kit_driver))) count++;
    return count;
}

static uint32_t pageserve_rate_looks(uint32_t most) {
    uint32_t count = 0;
    while (count < most && pageserve_kit_told_target(LOOK) == 200) count++;
    return count;
}

static void pageserve_a_hundred_and_twenty_looks_a_minute_for_one_person(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_rate_looks(130), 120);
    client = pageserve_kit_look("/");
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 429);
    CHECK(test, pageserve_kit_says(client, "\r\nRetry-After: 10\r\n") && pageserve_kit_body_is(client, "{}"));
    CHECK_EQ_U64(test, pageserve_kit_told_target("/"), 200);
    CHECK_EQ_U64(test, pageserve_kit_told_target("/app/bfd2632829b8/club.js"), 200);
}

static void pageserve_a_look_counts_for_sixty_seconds(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_rate_looks(10), 10);
    pageserve_kit_wait(30000);
    CHECK_EQ_U64(test, pageserve_rate_looks(130), 110);
    pageserve_kit_wait(29999);
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 429);
    pageserve_kit_wait(1);
    CHECK_EQ_U64(test, pageserve_rate_looks(130), 10);
}

static void pageserve_nobody_eats_from_another(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get(LOOK);
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_rate_looks(130), 120);
    ask.token = pageserve_kit_token("page02");
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 200);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.person.number, 2);
}

static void pageserve_a_hundred_and_twenty_looks_leave_the_other_counters_free(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_rate_looks(130), 120);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_AHEAD), 30);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_CHANGE), 90);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_RECEIPT), 60);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_PICTURE), 200);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_LOOK), 0);
    pageserve_kit_wait(60000);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_LOOK), 120);
}

static void pageserve_a_later_change_keeps_no_look_back(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_rate_looks(130), 120);
    pageserve_kit_wait(30000);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_CHANGE), 90);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_RECEIPT), 60);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_PICTURE), 200);
    pageserve_kit_wait(30000);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_LOOK), 120);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_CHANGE), 0);
}

static void pageserve_thirty_two_persons_are_counted_at_once(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    for (uint32_t number = 1; number <= 32; number++) {
        pageserve_kit_asked.person.number = number;
        CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 200);
    }
    pageserve_kit_asked.person.number = 33;
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 429);
    pageserve_kit_asked.person.number = 32;
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 200);
    pageserve_kit_wait(60000);
    pageserve_kit_asked.person.number = 33;
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 200);
}

static void pageserve_ahead_has_a_count_of_its_own(ctest_t *test) {
    static const char AHEAD[] = "/look?at=/&wide=412&line=38&ahead=1";
    uint32_t ahead_ok = 0;
    uint32_t real_ok = 0;
    CHECK(test, pageserve_kit_start());
    while (ahead_ok <= PAGESERVE_AHEAD && pageserve_kit_told_target(AHEAD) == 200) ahead_ok++;
    CHECK_EQ_U64(test, ahead_ok, PAGESERVE_AHEAD);
    CHECK_EQ_U64(test, pageserve_kit_told_target(AHEAD), 429);
    while (real_ok < 130 && pageserve_kit_told_target(LOOK) == 200) real_ok++;
    CHECK_EQ_U64(test, real_ok, PAGESERVE_LOOKS);
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 429);
    pageserve_kit_wait(60000);
    CHECK_EQ_U64(test, pageserve_rate_looks(130), PAGESERVE_LOOKS);
    CHECK_EQ_U64(test, pageserve_kit_told_target(LOOK), 429);
    CHECK_EQ_U64(test, pageserve_rate_filled(1, PAGESERVE_KIND_AHEAD), PAGESERVE_AHEAD);
    CHECK_EQ_U64(test, pageserve_kit_told_target(AHEAD), 429);
}

CTEST_SUITE("pageserve_rate", {"a_hundred_and_twenty_looks_a_minute_for_one_person", pageserve_a_hundred_and_twenty_looks_a_minute_for_one_person},
            {"ahead_has_a_count_of_its_own", pageserve_ahead_has_a_count_of_its_own},
            {"a_look_counts_for_sixty_seconds", pageserve_a_look_counts_for_sixty_seconds},
            {"nobody_eats_from_another", pageserve_nobody_eats_from_another},
            {"a_hundred_and_twenty_looks_leave_the_other_counters_free", pageserve_a_hundred_and_twenty_looks_leave_the_other_counters_free},
            {"a_later_change_keeps_no_look_back", pageserve_a_later_change_keeps_no_look_back},
            {"thirty_two_persons_are_counted_at_once", pageserve_thirty_two_persons_are_counted_at_once})
