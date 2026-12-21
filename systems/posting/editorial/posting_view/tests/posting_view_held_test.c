#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

static posting_view_bench held_bench;

static void held_open(ctest_t *test, editorial_posting_answered *answer, uint8_t action) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    posting_view_bench_post_spec first = {.num = 1u, .channel = 1u, .state = EDITORIAL_POST_APPROVED_STATE,
                                          .text = "Approved post", .stamp_us = POSTING_VIEW_BENCH_BASE_US,
                                          .event_start_utc = 1781524800};
    posting_view_bench_post_spec second = {.num = 2u, .channel = 1u, .state = EDITORIAL_POST_DRAFT,
                                           .text = "Draft post", .stamp_us = POSTING_VIEW_BENCH_BASE_US,
                                           .event_start_utc = 1781524800};
    memset(answer, 0, sizeof *answer);
    answer->call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    answer->call.address = (call_address){.system = 1u, .slot = 1u};
    answer->action = action;
    answer->outcome = 1u;
    posting_view_bench_id(answer->event_id, 0x20u, 1u);
    CHECK(test, posting_view_bench_open(&held_bench));
    CHECK_EQ_U64(test, rules_apply_zone(posting_view_bench_rules(), &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_week_batch(posting_view_bench_rules(), 1u, 1u), RULES_OK);
    posting_view_bench_seed_post(&first);
    posting_view_bench_seed_post(&second);
    memcpy(posting_view_bench_posts()->entries[0].event_id, answer->event_id, EDITORIAL_ID_BYTES);
    memcpy(posting_view_bench_posts()->entries[1].event_id, answer->event_id, EDITORIAL_ID_BYTES);
}

static void t_where_shows_held_publication_with_counts(ctest_t *test) {
    editorial_posting_answered answer;
    held_open(test, &answer, POSTING_TOOL_WHERE);
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, "state=held reason=held for the week's batch: 1 of 2 approved") != NULL);
}

static void t_waiting_shows_held_publication_with_counts(ctest_t *test) {
    editorial_posting_answered answer;
    held_open(test, &answer, POSTING_TOOL_WAITING);
    CHECK_EQ_I64(test, posting_view_bench_render(&held_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(held_bench.rendered, "state=held action=approve reason=held for the week's batch: 1 of 2 approved")
                  != NULL);
    CHECK(test, strstr(held_bench.rendered, "waiting: 2") != NULL);
}

CTEST_SUITE("posting_view_held",
            {"where_shows_held_publication_with_counts", t_where_shows_held_publication_with_counts},
            {"waiting_shows_held_publication_with_counts", t_waiting_shows_held_publication_with_counts})
