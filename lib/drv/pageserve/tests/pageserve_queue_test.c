#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

static const char *const QUEUE_PAGES[] = {"/a", "/b", "/c", "/d", "/e", "/f", "/g", "/h", "/i"};

static void pageserve_queue_fill(ctest_t *test, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) CHECK(test, pageserve_kit_look(QUEUE_PAGES[index]) != NULL);
}

static void pageserve_eight_looks_at_once_are_served_in_order(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_queue_fill(test, 8);
    pageserve_kit_turns(8);
    CHECK_EQ_STR(test, pageserve_kit_asked.order, "abcdefgh");
    for (uint32_t index = 0; index < 8; index++) {
        CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[index]), 200);
        CHECK(test, pageserve_kit_clients[index].closed);
    }
}

static void pageserve_the_ninth_waits_in_the_listener(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 2;
    pageserve_queue_fill(test, 9);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_open_slots(), 8);
    CHECK(test, pageserve_kit_clients[7].accepted);
    CHECK(test, !pageserve_kit_clients[8].accepted);
    pageserve_kit_turns(2);
    CHECK(test, pageserve_kit_clients[8].accepted);
    pageserve_kit_turns(16);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[8]), 200);
    CHECK_EQ_U64(test, pageserve_kit_open_slots(), 0);
}

static void pageserve_a_look_that_waits_five_seconds_is_let_go(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 1000;
    pageserve_queue_fill(test, 2);
    pageserve_kit_turns(1);
    pageserve_kit_wait(4999);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_clients[0].out_len + pageserve_kit_clients[1].out_len, 0);
    pageserve_kit_wait(1);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[0]), 503);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[1]), 503);
    CHECK_EQ_U64(test, pageserve_kit_asked.drops, 1);
    CHECK_EQ_U64(test, pageserve_kit_asked.begins, 1);
}

static void pageserve_a_refused_page_does_not_stop_the_next(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.refuses = true;
    pageserve_queue_fill(test, 2);
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[0]), 400);
    pageserve_kit_asked.refuses = false;
    pageserve_kit_turns(1);
    CHECK_EQ_U64(test, pageserve_kit_status(&pageserve_kit_clients[1]), 200);
}

CTEST_SUITE("pageserve_queue", {"eight_looks_at_once_are_served_in_order", pageserve_eight_looks_at_once_are_served_in_order},
            {"the_ninth_waits_in_the_listener", pageserve_the_ninth_waits_in_the_listener},
            {"a_look_that_waits_five_seconds_is_let_go", pageserve_a_look_that_waits_five_seconds_is_let_go},
            {"a_refused_page_does_not_stop_the_next", pageserve_a_refused_page_does_not_stop_the_next})
