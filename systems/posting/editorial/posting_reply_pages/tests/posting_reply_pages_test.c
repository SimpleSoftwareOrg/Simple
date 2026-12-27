#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_reply_pages/posting_reply_pages.h"

static void t_watch_answer_routes_only_ok_alerts_and_where(ctest_t *test) {
    editorial_posting_answered event;
    uint32_t watch_ok = 0;
    uint32_t other = 0;
    CHECK(test, !posting_reply_pages_is_watch_answer(NULL));
    for (uint8_t action = 0; action <= 30u; action++) {
        for (uint8_t outcome = 0; outcome <= 5u; outcome++) {
            bool expected;
            memset(&event, 0, sizeof event);
            event.action = action;
            event.outcome = outcome;
            expected = outcome == POSTING_OUTCOME_OK &&
                       (action == POSTING_TOOL_ALERTS || action == POSTING_TOOL_WHERE);
            CHECK_EQ_I64(test, posting_reply_pages_is_watch_answer(&event) ? 1 : 0, expected ? 1 : 0);
            if (expected) watch_ok += 1u;
            else other += 1u;
        }
    }
    CHECK_EQ_U64(test, watch_ok, 2u);
    CHECK_EQ_U64(test, other, 31u * 6u - 2u);
}

CTEST_SUITE("posting_reply_pages",
            {"watch_answer_routes_only_ok_alerts_and_where", t_watch_answer_routes_only_ok_alerts_and_where})
