#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

static void pageserve_a_phone_that_goes_away_ends_its_page(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 5;
    client = pageserve_kit_look("/a");
    CHECK(test, pageserve_kit_look("/b") != NULL);
    pageserve_kit_turns(2);
    client->gone = true;
    pageserve_kit_turns(1);
    CHECK(test, client->closed);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 1);
    CHECK_EQ_STR(test, pageserve_kit_asked.order, "aab");
}

static void pageserve_a_phone_that_goes_while_it_waits_drops_nothing(ctest_t *test) {
    pageserve_kit_client *second;
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 3;
    CHECK(test, pageserve_kit_look("/a") != NULL);
    second = pageserve_kit_look("/b");
    pageserve_kit_turns(1);
    second->gone = true;
    pageserve_kit_turns(4);
    CHECK(test, second->closed);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 0);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 1);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[0]), 200);
}

static void pageserve_more_bytes_of_the_phone_are_passed_over(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 3;
    client = pageserve_kit_look("/a");
    pageserve_kit_turns(1);
    CHECK(test, pageserve_kit_feed(client, "GET / HTTP/1.1\r\n\r\n", 18));
    pageserve_kit_turns(2);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 0);
}

static void pageserve_a_page_that_is_ready_is_never_dropped(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    client = pageserve_kit_look("/a");
    client->window = 100;
    pageserve_kit_turns(1);
    client->gone = true;
    pageserve_kit_turns(1);
    CHECK(test, client->closed);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 0);
}

CTEST_SUITE("pageserve_drop", {"a_phone_that_goes_away_ends_its_page", pageserve_a_phone_that_goes_away_ends_its_page},
            {"a_phone_that_goes_while_it_waits_drops_nothing", pageserve_a_phone_that_goes_while_it_waits_drops_nothing},
            {"more_bytes_of_the_phone_are_passed_over", pageserve_more_bytes_of_the_phone_are_passed_over},
            {"a_page_that_is_ready_is_never_dropped", pageserve_a_page_that_is_ready_is_never_dropped})
