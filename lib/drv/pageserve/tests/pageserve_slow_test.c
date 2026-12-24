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

CTEST_SUITE("pageserve_slow", {"a_reader_of_one_byte_a_second_holds_up_nobody", pageserve_a_reader_of_one_byte_a_second_holds_up_nobody},
            {"an_answer_ends_after_thirty_seconds", pageserve_an_answer_ends_after_thirty_seconds},
            {"a_reader_that_takes_nothing_is_cut_after_10_s", pageserve_a_reader_that_takes_nothing_is_cut_after_ten_seconds},
            {"a_head_that_never_ends_is_cut_after_10_s", pageserve_a_head_that_never_ends_is_cut_after_ten_seconds},
            {"time_the_server_was_away_is_not_the_readers", pageserve_time_the_server_was_away_is_not_the_readers},
            {"the_wait_between_turns_follows_the_work", pageserve_the_wait_between_turns_follows_the_work})
