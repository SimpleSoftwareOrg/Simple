#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

static void pageserve_a_restart_closes_every_connection(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 5;
    CHECK(test, pageserve_kit_look("/a") != NULL);
    CHECK(test, pageserve_kit_look("/b") != NULL);
    CHECK(test, pageserve_kit_connect("GET / HT", 8) != NULL);
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_open_slots(), 3);
    CHECK(test, pageserve_kit_restart());
    pageserve_kit_turns(1);
    CHECK(test, pageserve_kit_slots_clean());
    for (uint32_t index = 0; index < 3; index++) {
        CHECK(test, pageserve_kit_clients[index].closed);
        CHECK_EQ_U64(test, pageserve_kit_clients[index].out_len, 0);
    }
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 1);
}

static void pageserve_after_a_restart_looks_go_on_with_the_new_number(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 200);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.starts, 1);
    CHECK(test, pageserve_kit_restart());
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 200);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.starts, 2);
    CHECK_EQ_U64(test, pageserve_kit_asked.ask.counter, 2);
}

static uint32_t pageserve_restart_look_with(bool accept, bool low_space) {
    pageserve_kit_client *client = pageserve_kit_look("/");
    drv port = pageserve_driver(&pageserve_kit_driver);
    drv_turn turn = {.starts = 1, .accept = accept, .low_space = low_space, .away_ms = 0};
    port.ops->turn(port.self, &turn);
    return pageserve_kit_status(client);
}

static void pageserve_low_space_and_a_full_inbox_stop_no_look(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_restart_look_with(true, false), 200);
    CHECK_EQ_U64(test, pageserve_restart_look_with(true, true), 200);
    CHECK_EQ_U64(test, pageserve_restart_look_with(false, false), 200);
}

static void pageserve_nothing_is_served_before_the_log_is_open(ctest_t *test) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    drv_turn turn = {.starts = 0, .accept = true, .low_space = false, .away_ms = 0};
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    client = pageserve_kit_look("/");
    port.ops->turn(port.self, &turn);
    CHECK(test, !client->accepted);
}

CTEST_SUITE("pageserve_restart", {"a_restart_closes_every_connection", pageserve_a_restart_closes_every_connection},
            {"after_a_restart_looks_go_on_with_the_new_number", pageserve_after_a_restart_looks_go_on_with_the_new_number},
            {"low_space_and_a_full_inbox_stop_no_look", pageserve_low_space_and_a_full_inbox_stop_no_look},
            {"nothing_is_served_before_the_log_is_open", pageserve_nothing_is_served_before_the_log_is_open})
