#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

static void pageserve_a_turn_makes_one_step(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 5;
    client = pageserve_kit_look("/a");
    CHECK(test, pageserve_kit_look("/b") != NULL);
    for (uint32_t turn = 1; turn <= 10; turn++) {
        pageserve_kit_turns(1);
        CHECK_EQ_U64(test, pageserve_kit_asked.steps, turn);
        CHECK_EQ_U64(test, client->out_len > 0 ? 1 : 0, turn >= 5 ? 1 : 0);
    }
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_asked.steps, 10);
}

static void pageserve_one_page_is_made_at_a_time_in_order_of_arrival(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 2;
    CHECK(test, pageserve_kit_look("/a") != NULL);
    CHECK(test, pageserve_kit_look("/b") != NULL);
    CHECK(test, pageserve_kit_look("/c") != NULL);
    pageserve_kit_turns(6);
    CHECK_EQ_STR(test, pageserve_kit_asked.order, "aabbcc");
}

static void pageserve_the_order_is_of_the_whole_head_not_of_the_place(ctest_t *test) {
    pageserve_kit_client *first;
    static char rest[PAGESERVE_KIT_GIVEN];
    pageserve_kit_ask ask = pageserve_kit_get("/look?at=/a&wide=412&line=38");
    size_t len = pageserve_kit_write_ask(&ask, rest, sizeof rest);
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 2;
    first = pageserve_kit_connect(rest, len - 1);
    CHECK(test, pageserve_kit_look("/b") != NULL);
    CHECK(test, pageserve_kit_look("/c") != NULL);
    pageserve_kit_turns(1);
    CHECK(test, pageserve_kit_feed(first, rest + len - 1, 1));
    pageserve_kit_turns(5);
    CHECK_EQ_STR(test, pageserve_kit_asked.order, "bbccaa");
}

static void pageserve_the_lines_come_whole_and_in_order(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    client = pageserve_kit_look("/");
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_says(client, "\r\nContent-Type: application/jsonl\r\n"));
    CHECK(test, pageserve_kit_says(client, "\r\nCache-Control: no-store\r\n"));
    CHECK(test, pageserve_kit_body_is(client, "{\"at\":\"/\"}\n"));
    CHECK(test, client->closed);
}

static void pageserve_a_page_has_at_most_65536_bytes(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 2;
    pageserve_kit_asked.step_bytes = 32768;
    client = pageserve_kit_look("/");
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK_EQ_U64(test, pageserve_kit_body(client).len, 65536);
    pageserve_kit_asked.step_bytes = 32769;
    client = pageserve_kit_look("/");
    pageserve_kit_turns(3);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 503);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 0);
    pageserve_kit_asked.steps_needed = 3;
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 503);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 1);
}

static void pageserve_a_page_too_long_is_followed_by_a_good_one(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 3;
    pageserve_kit_asked.step_bytes = 32769;
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 503);
    CHECK(test, pageserve_kit_slots_clean());
    pageserve_kit_asked.steps_needed = 1;
    pageserve_kit_asked.step_bytes = 0;
    client = pageserve_kit_look("/");
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_body_is(client, "{\"at\":\"/\"}\n"));
}

static void pageserve_a_failed_step_is_told(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.ends = PAGESERVE_FAILED;
    client = pageserve_kit_look("/");
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 503);
    CHECK(test, pageserve_kit_says(client, "\r\nRetry-After: 2\r\n"));
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 0);
}

static void pageserve_a_failed_step_sends_nothing_it_wrote(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.ends = PAGESERVE_FAILED;
    pageserve_kit_asked.step_bytes = 5;
    client = pageserve_kit_look("/");
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 503);
    CHECK(test, pageserve_kit_body_is(client, "{}"));
}

static void pageserve_a_long_step_is_told_once_a_minute(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.step_ms = 20;
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 200);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "");
    pageserve_kit_asked.step_ms = 21;
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 200);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "I page tonight: a step took 21 ms\n");
    pageserve_kit_wait(59978);
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 200);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "I page tonight: a step took 21 ms\n");
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 200);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "I page tonight: a step took 21 ms\nI page tonight: a step took 21 ms\n");
}

static void pageserve_the_loop_does_not_wait_while_a_page_is_made(ctest_t *test) {
    drv port = pageserve_driver(&pageserve_kit_driver);
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 3;
    CHECK(test, pageserve_kit_look("/") != NULL);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_idle(), 0);
    CHECK(test, !port.busy(port.self));
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_idle(), 10);
}

CTEST_SUITE("pageserve_turn", {"a_turn_makes_one_step", pageserve_a_turn_makes_one_step},
            {"one_page_at_a_time_in_order_of_arrival", pageserve_one_page_is_made_at_a_time_in_order_of_arrival},
            {"the_order_is_of_the_whole_head_not_of_the_place", pageserve_the_order_is_of_the_whole_head_not_of_the_place},
            {"the_lines_come_whole_and_in_order", pageserve_the_lines_come_whole_and_in_order},
            {"a_page_has_at_most_65536_bytes", pageserve_a_page_has_at_most_65536_bytes},
            {"a_page_too_long_is_followed_by_a_good_one", pageserve_a_page_too_long_is_followed_by_a_good_one},
            {"a_failed_step_is_told", pageserve_a_failed_step_is_told},
            {"a_failed_step_sends_nothing_it_wrote", pageserve_a_failed_step_sends_nothing_it_wrote},
            {"a_long_step_is_told_once_a_minute", pageserve_a_long_step_is_told_once_a_minute},
            {"the_loop_does_not_wait_while_a_page_is_made", pageserve_the_loop_does_not_wait_while_a_page_is_made})
