#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { WAIT_SECOND_STEPS = 100, WAIT_TURNS = 400, WAIT_CLIENTS = 4 };

typedef struct wait_run {
    uint64_t millis;
    uint32_t turns;
    uint32_t reserved;
} wait_run;

static bool wait_open(uint32_t places) {
    if (!pageserve_kit_start()) return false;
    if (places > 1) pageserve_kit_open_places(places);
    pageserve_kit_asked.slow_steps = WAIT_SECOND_STEPS;
    pageserve_kit_asked.steps_needed = 5;
    return true;
}

static wait_run wait_until(uint32_t client) {
    wait_run run = {0};
    while (pageserve_kit_status(&pageserve_kit_clients[client]) == 0 && run.turns < WAIT_TURNS) {
        uint32_t idle = run.turns == 0 ? 0 : pageserve_kit_idle();
        pageserve_kit_wait(idle);
        run.millis += idle;
        pageserve_kit_turns(1);
        run.turns++;
    }
    return run;
}

static void wait_ask(ctest_t *test, const char *const *pages, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) CHECK(test, pageserve_kit_look(pages[index]) != NULL);
}

static void pageserve_one_slow_and_three_quick_people(ctest_t *test) {
    static const char *const pages[WAIT_CLIENTS] = {"/slow", "/a", "/b", "/c"};
    CHECK(test, wait_open(2));
    wait_ask(test, pages, WAIT_CLIENTS);
    wait_run quick = wait_until(3);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[1]), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[2]), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[3]), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[0]), 0);
    CHECK_EQ_U64(test, quick.millis, 0);
    CHECK_EQ_U64(test, quick.turns, 1 + 3 * 5);
    wait_run slow = wait_until(0);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[0]), 200);
    CHECK_EQ_U64(test, slow.millis, 1000);
    CHECK(test, slow.turns < WAIT_SECOND_STEPS + 10);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 0);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 4);
}

static void pageserve_a_loop_with_only_slow_looks_does_not_spin(ctest_t *test) {
    static const char *const pages[2] = {"/slow", "/a"};
    CHECK(test, wait_open(1));
    wait_ask(test, pages, 2);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_idle(), 10);
    pageserve_kit_turns(50);
    CHECK_EQ_U64(test, pageserve_kit_asked.steps, 1);
    pageserve_kit_wait(9);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_asked.steps, 1);
    pageserve_kit_wait(1);
    CHECK_EQ_U64(test, pageserve_kit_idle(), 0);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_asked.steps, 2);
    (void)wait_until(1);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[0]), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[1]), 200);
}

static void pageserve_when_all_places_wait_the_next_person_waits_for_a_place(ctest_t *test) {
    static const char *const pages[3] = {"/slow", "/s", "/a"};
    CHECK(test, wait_open(2));
    wait_ask(test, pages, 3);
    pageserve_kit_turns(4);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 2);
    wait_run run = wait_until(2);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[2]), 200);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 3);
    CHECK(test, run.millis >= 1000 && run.millis < 1100);
}

static void pageserve_a_look_is_dropped_in_its_own_place(ctest_t *test) {
    static const char *const pages[2] = {"/slow", "/a"};
    CHECK(test, wait_open(2));
    pageserve_kit_asked.steps_needed = 50;
    wait_ask(test, pages, 2);
    pageserve_kit_turns(4);
    CHECK_EQ_U64(test, pageserve_kit_asked.place, 1);
    pageserve_kit_clients[0].gone = true;
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 1);
    CHECK_EQ_U64(test, pageserve_kit_asked.dropped, 0);
    pageserve_kit_turns(50);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[1]), 200);
}

static void pageserve_a_look_that_only_waits_ends_after_five_seconds(ctest_t *test) {
    static const char *const pages[1] = {"/slow"};
    CHECK(test, wait_open(2));
    pageserve_kit_asked.slow_steps = UINT32_MAX;
    wait_ask(test, pages, 1);
    pageserve_kit_turns(1);
    pageserve_kit_wait(4999);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[0]), 0);
    pageserve_kit_wait(1);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[0]), 503);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 1);
}

static void pageserve_a_look_that_is_late_is_dropped_in_its_own_place(ctest_t *test) {
    static const char *const pages[2] = {"/slow", "/a"};
    CHECK(test, wait_open(2));
    pageserve_kit_asked.slow_steps = UINT32_MAX;
    pageserve_kit_asked.steps_needed = 50;
    wait_ask(test, pages, 1);
    pageserve_kit_turns(1);
    pageserve_kit_wait(4000);
    wait_ask(test, pages + 1, 1);
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_asked.place, 1);
    pageserve_kit_wait(1000);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 1);
    CHECK_EQ_U64(test, pageserve_kit_asked.dropped, 0);
    pageserve_kit_turns(50);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[1]), 200);
}

static void pageserve_a_page_with_work_ends_before_the_next_begins(ctest_t *test) {
    static const char *const pages[2] = {"/a", "/b"};
    CHECK(test, wait_open(2));
    wait_ask(test, pages, 2);
    pageserve_kit_turns(12);
    CHECK_EQ_STR(test, pageserve_kit_asked.order, "aaaaabbbbb");
}

static void pageserve_places_need_somebody_who_turns_to_them(ctest_t *test) {
    static pageserve driver;
    pageserve_config config;
    CHECK(test, pageserve_kit_start());
    pageserve_kit_open_places(8);
    config = pageserve_kit_driver.config;
    CHECK(test, pageserve_init(&driver, &config));
    config.asks.places = 9;
    CHECK(test, !pageserve_init(&driver, &config));
    config.asks.places = 0;
    CHECK(test, !pageserve_init(&driver, &config));
    config.asks.places = 2;
    config.asks.ops = pageserve_kit_asks().ops;
    CHECK(test, !pageserve_init(&driver, &config));
    config.asks.places = 1;
    CHECK(test, pageserve_init(&driver, &config));
}

CTEST_SUITE("pageserve_wait", {"one_slow_and_three_quick_people", pageserve_one_slow_and_three_quick_people},
            {"a_loop_with_only_slow_looks_does_not_spin", pageserve_a_loop_with_only_slow_looks_does_not_spin},
            {"when_all_places_wait_the_next_person_waits_for_a_place", pageserve_when_all_places_wait_the_next_person_waits_for_a_place},
            {"a_look_is_dropped_in_its_own_place", pageserve_a_look_is_dropped_in_its_own_place},
            {"a_look_that_only_waits_ends_after_5_s", pageserve_a_look_that_only_waits_ends_after_five_seconds},
            {"a_look_that_is_late_is_dropped_in_its_own_place", pageserve_a_look_that_is_late_is_dropped_in_its_own_place},
            {"a_page_with_work_ends_before_the_next_begins", pageserve_a_page_with_work_ends_before_the_next_begins},
            {"places_need_somebody_who_turns_to_them", pageserve_places_need_somebody_who_turns_to_them})
