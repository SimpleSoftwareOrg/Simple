#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum { VIEW_STATE_CHANNEL = 2 };

static posting_view_bench view_state_bench;

static void view_state_open(ctest_t *test, uint8_t post_state, uint8_t pub_state) {
    posting_view_bench_post_spec post = {.num = 1, .channel = VIEW_STATE_CHANNEL, .state = post_state, .text = "x",
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_bench_pub_spec pub = {.num = 1, .channel = VIEW_STATE_CHANNEL, .state = pub_state,
                                       .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    const posts_entry *entry = &posting_view_bench_posts()->entries[0];
    publications_record *record = &posting_view_bench_pubs()->records[0];
    CHECK(test, posting_view_bench_open(&view_state_bench));
    posting_view_bench_seed_post(&post);
    if (pub_state == 0u) return;
    posting_view_bench_seed_pub(&pub);
    memcpy(record->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    record->revision = entry->revision;
    CHECK(test, publications_key(entry->post_id, entry->revision, VIEW_STATE_CHANNEL, record->pub_id));
}

static void view_state_says(ctest_t *test, uint8_t post_state, uint8_t pub_state, const char *line) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 1, .outcome = 1, .has_blob = 1};
    view_state_open(test, post_state, pub_state);
    posting_view_bench_id(ans.post_id, 0x10u, 1u);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_state_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_state_bench.rendered, line) != NULL);
}

static void t_view_state_follows_what_was_sent(ctest_t *test) {
    view_state_says(test, EDITORIAL_POST_SCHEDULED_STATE, 0u, "\nstate: scheduled\n");
    view_state_says(test, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_LIVE_STATE, "\nstate: live\n");
    view_state_says(test, EDITORIAL_POST_APPROVED_STATE, EDITORIAL_PUB_LIVE_STATE, "\nstate: live\n");
    view_state_says(test, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE, "\nstate: failed\n");
    view_state_says(test, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_UNKNOWN_STATE, "\nstate: unknown\n");
}

static void t_view_state_of_a_closed_post_stays_its_own(ctest_t *test) {
    view_state_says(test, EDITORIAL_POST_DRAFT, EDITORIAL_PUB_LIVE_STATE, "\nstate: draft\n");
    view_state_says(test, EDITORIAL_POST_WITHDRAWN_STATE, 0u, "\nstate: withdrawn\n");
    view_state_says(test, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_PUB_FAILED_STATE, "\nstate: withdrawn\n");
    view_state_says(test, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_PUB_LIVE_STATE,
                    "\nstate: withdrawn, the message is still on the channel\n");
}

CTEST_SUITE("posting_view_state",
            {"follows_what_was_sent", t_view_state_follows_what_was_sent},
            {"of_a_closed_post_stays_its_own", t_view_state_of_a_closed_post_stays_its_own})
