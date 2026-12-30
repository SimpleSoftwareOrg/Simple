#include <string.h>

#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { SLOW_SECOND_MS = 1000 };

static pageserve_kit_client *pageserve_slow_reader(size_t window) {
    pageserve_kit_ask ask = pageserve_kit_get("/");
    pageserve_kit_client *client = pageserve_kit_send(&ask);
    if (client != NULL) client->window = window;
    return client;
}

static void pageserve_a_reader_of_one_byte_a_second_holds_up_nobody(ctest_t *test) {
    pageserve_kit_client *slow;
    CHECK(test, pageserve_kit_start());
    slow = pageserve_slow_reader(1);
    for (uint32_t second = 0; second < 20; second++) {
        CHECK_EQ_U64(test, pageserve_kit_told_target("/nights"), 200);
        pageserve_kit_wait(SLOW_SECOND_MS);
        slow->window++;
        pageserve_kit_turns(1);
        CHECK_EQ_U64(test, slow->out_len, slow->window);
        CHECK(test, !slow->closed);
    }
}

static void pageserve_an_answer_ends_after_thirty_seconds(ctest_t *test) {
    pageserve_kit_client *slow;
    CHECK(test, pageserve_kit_start());
    slow = pageserve_slow_reader(1);
    pageserve_kit_turns(1);
    for (uint32_t second = 0; second < 29; second++) {
        pageserve_kit_wait(SLOW_SECOND_MS);
        slow->window++;
        pageserve_kit_turns(1);
    }
    pageserve_kit_wait(SLOW_SECOND_MS - 1);
    pageserve_kit_turns(1);
    CHECK(test, !slow->closed);
    pageserve_kit_wait(1);
    pageserve_kit_turns(1);
    CHECK(test, slow->closed);
}

static void pageserve_a_reader_that_takes_nothing_is_cut_after_ten_seconds(ctest_t *test) {
    pageserve_kit_client *stuck;
    CHECK(test, pageserve_kit_start());
    stuck = pageserve_slow_reader(0);
    pageserve_kit_turns(1);
    pageserve_kit_wait(9999);
    pageserve_kit_turns(1);
    CHECK(test, !stuck->closed);
    pageserve_kit_wait(1);
    pageserve_kit_turns(1);
    CHECK(test, stuck->closed);
}

static void pageserve_a_head_that_never_ends_is_cut_after_ten_seconds(ctest_t *test) {
    pageserve_kit_client *silent;
    CHECK(test, pageserve_kit_start());
    silent = pageserve_kit_connect("GET / HTTP/1.1\r\n", 16);
    pageserve_kit_turns(1);
    pageserve_kit_wait(9999);
    pageserve_kit_turns(1);
    CHECK(test, !silent->closed);
    pageserve_kit_wait(1);
    pageserve_kit_turns(1);
    CHECK(test, silent->closed);
    CHECK_EQ_U64(test, silent->out_len, 0);
}

static void pageserve_time_the_server_was_away_is_not_the_readers(ctest_t *test) {
    pageserve_kit_client *stuck;
    CHECK(test, pageserve_kit_start());
    stuck = pageserve_slow_reader(0);
    pageserve_kit_turns(1);
    pageserve_kit_wait(12000);
    pageserve_kit_turn_away(3051);
    CHECK(test, !stuck->closed);
    pageserve_kit_wait(1001);
    pageserve_kit_turns(1);
    CHECK(test, stuck->closed);
}

static void pageserve_the_wait_between_turns_follows_the_work(ctest_t *test) {
    pageserve_kit_client *reader;
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_kit_idle(), 50);
    reader = pageserve_slow_reader(0);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_idle(), 10);
    reader->window = sizeof reader->output;
    pageserve_kit_turns(1);
    CHECK(test, reader->closed);
    pageserve_kit_wait(29999);
    CHECK_EQ_U64(test, pageserve_kit_idle(), 10);
    pageserve_kit_wait(1);
    CHECK_EQ_U64(test, pageserve_kit_idle(), 50);
}

static const char slow_line[] = "I slow answer: page tonight 150 ms, outside calls 150 ms, own work 0 ms\n";

static bool pageserve_slow_answers(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        pageserve_kit_client *client;
        pageserve_kit_asked.person.number = 1 + index;
        client = pageserve_kit_look("/");
        if (client == NULL) return false;
        pageserve_kit_turn_outside(150);
        pageserve_kit_turns(1);
        if (pageserve_kit_status(client) != 200) return false;
    }
    return true;
}

static uint32_t pageserve_slow_lines(void) {
    uint32_t count = 0;
    for (const char *place = strstr(pageserve_kit_lines(), slow_line); place != NULL; place = strstr(place + 1, slow_line)) count++;
    return count;
}

static void pageserve_twenty_slow_answers_a_minute_are_told(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK(test, pageserve_slow_answers(20));
    CHECK_EQ_U64(test, pageserve_slow_lines(), 20);
    pageserve_kit_wait(60000);
    pageserve_kit_turns(1);
    CHECK(test, strstr(pageserve_kit_lines(), "left out") == NULL);
}

static void pageserve_the_rest_of_a_slow_minute_is_one_number(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK(test, pageserve_slow_answers(27));
    CHECK_EQ_U64(test, pageserve_slow_lines(), 20);
    pageserve_kit_lines_reset();
    pageserve_kit_wait(59999);
    pageserve_kit_turns(1);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "");
    pageserve_kit_wait(1);
    pageserve_kit_turns(1);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "I slow answers: 7 more in a minute, left out here\n");
    pageserve_kit_turns(3);
    pageserve_kit_wait(60000);
    pageserve_kit_turns(1);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "I slow answers: 7 more in a minute, left out here\n");
}

static void pageserve_the_next_minute_has_its_twenty_lines(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK(test, pageserve_slow_answers(21));
    pageserve_kit_wait(60000);
    pageserve_kit_lines_reset();
    CHECK(test, pageserve_slow_answers(20));
    CHECK_EQ_U64(test, pageserve_slow_lines(), 20);
    CHECK(test, strstr(pageserve_kit_lines(), "I slow answers: 1 more in a minute, left out here\n") == pageserve_kit_lines());
}

CTEST_SUITE("pageserve_slow", {"a_reader_of_one_byte_a_second_holds_up_nobody", pageserve_a_reader_of_one_byte_a_second_holds_up_nobody},
            {"an_answer_ends_after_thirty_seconds", pageserve_an_answer_ends_after_thirty_seconds},
            {"a_reader_that_takes_nothing_is_cut_after_10_s", pageserve_a_reader_that_takes_nothing_is_cut_after_ten_seconds},
            {"a_head_that_never_ends_is_cut_after_10_s", pageserve_a_head_that_never_ends_is_cut_after_ten_seconds},
            {"time_the_server_was_away_is_not_the_readers", pageserve_time_the_server_was_away_is_not_the_readers},
            {"the_wait_between_turns_follows_the_work", pageserve_the_wait_between_turns_follows_the_work},
            {"twenty_slow_answers_a_minute_are_told", pageserve_twenty_slow_answers_a_minute_are_told},
            {"the_rest_of_a_slow_minute_is_one_number", pageserve_the_rest_of_a_slow_minute_is_one_number},
            {"the_next_minute_has_its_twenty_lines", pageserve_the_next_minute_has_its_twenty_lines})
