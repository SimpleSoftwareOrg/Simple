#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

static posting_view_bench view_ren_bench;
static char view_ren_big_tail[17 * 38];

static void posting_view_ren_open(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&view_ren_bench));
}

static void posting_view_ren_post(uint32_t num, uint8_t channel, uint8_t state, int64_t delta_us) {
    posting_view_bench_post_spec spec = {.num = num, .channel = channel, .state = state,
                                         .text = "Post", .stamp_us = POSTING_VIEW_BENCH_BASE_US + delta_us};
    posting_view_bench_seed_post(&spec);
}

static void posting_view_ren_pub(uint32_t num, uint8_t channel, uint8_t state, int64_t delta_us) {
    posting_view_bench_pub_spec spec = {.num = num, .channel = channel, .state = state,
                                        .stamp_us = POSTING_VIEW_BENCH_BASE_US + delta_us};
    posting_view_bench_seed_pub(&spec);
}

static void t_posting_view_waiting_order_and_actions(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 0, .outcome = 1, .count = 16};
    posting_view_bench_pub_spec p_man = {.num = 5, .channel = 3, .state = 6, .reason = 1,
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US + 4000000};
    posting_view_bench_pub_spec p_ch = {.num = 6, .channel = 4, .state = 6, .reason = 3,
                                        .stamp_us = POSTING_VIEW_BENCH_BASE_US + 6000000};
    posting_view_bench_pub_spec p_au = {.num = 7, .channel = 5, .state = 6, .reason = 4,
                                        .stamp_us = POSTING_VIEW_BENCH_BASE_US + 7000000};
    posting_view_ren_open(test);
    posting_view_ren_post(1, 1, 1, 5000000);
    posting_view_ren_post(2, 1, 2, 1000000);
    posting_view_ren_pub(3, 1, 4, 2000000);
    posting_view_ren_pub(4, 2, 5, 3000000);
    posting_view_bench_seed_pub(&p_man);
    posting_view_bench_seed_pub(&p_ch);
    posting_view_bench_seed_pub(&p_au);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_ren_bench.rendered, "waiting: 7\n") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "action=edit") < strstr(view_ren_bench.rendered, "state=failed action=show"));
    CHECK(test, strstr(view_ren_bench.rendered, "state=failed action=show") <
                    strstr(view_ren_bench.rendered, "state=unknown action=resolve"));
    CHECK(test, strstr(view_ren_bench.rendered, "action=manual_posted") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "action=complete_challenge") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "action=refresh_auth") != NULL);
}

static void t_posting_view_waiting_shows_rows_and_more(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 0, .outcome = 1, .count = 16};
    const unsigned char *blob = NULL;
    uint32_t blob_len = 0;
    posting_view_ren_open(test);
    for (uint32_t num = 1; num <= 17u; num++) {
        posting_view_ren_post(num, 1, 1, (int64_t)num * 1000000);
    }
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_ren_bench.rendered, "waiting: 17\nlist_blob: ") != NULL);
    CHECK(test, posting_view_bench_blob(&view_ren_bench, &blob, &blob_len));
    CHECK_EQ_U64(test, posting_view_bench_count(&view_ren_bench, EDITORIAL_IO_BLOB_CLOSE), 1);
    CHECK(test, blob_len > 0 && view_ren_bench.rendered_len <= 4096u);
    CHECK(test, strstr(view_ren_bench.rendered, "\npost 10000000000000000000000000000001 ") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "\nmore=1 offset=16\n") != NULL);
}

static void posting_view_ren_check_show_blob(ctest_t *test, const char *secret) {
    const unsigned char *blob = NULL;
    uint32_t blob_len = 0;
    uint8_t digest[32];
    char hex_digest[65];
    const char *text_line = strstr(view_ren_bench.rendered, "\ntext:\n");
    CHECK(test, text_line != NULL && strstr(view_ren_bench.rendered, secret) == text_line + 7);
    CHECK(test, posting_view_bench_blob(&view_ren_bench, &blob, &blob_len));
    CHECK_EQ_U64(test, blob_len, strlen(secret));
    CHECK(test, memcmp(blob, secret, blob_len) == 0);
    CHECK(test, sha256_of(secret, strlen(secret), digest));
    posting_view_bench_hex(digest, 32, hex_digest);
    CHECK(test, strstr(view_ren_bench.rendered, hex_digest) != NULL);
}

static void t_posting_view_show_emits_blob_and_prints_text_last(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 1, .outcome = 1, .has_blob = 1};
    const char *secret = "UNIQUE-BODY-TOKEN-NEVER-INLINE";
    posting_view_bench_post_spec post_spec = {.num = 1, .channel = 2, .state = 1, .text = secret,
                                              .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_bench_pub_spec pub_spec = {.num = 1, .channel = 2, .state = 3,
                                            .stamp_us = POSTING_VIEW_BENCH_BASE_US,
                                            .url = "https://post.example/live/1"};
    posting_view_ren_open(test);
    posting_view_bench_seed_post(&post_spec);
    posting_view_bench_posts()->entries[0].image_count = 1u;
    memcpy(posting_view_bench_posts()->entries[0].images, "hero-1", 6);
    posting_view_bench_id(ans.post_id, 0x10u, 1u);
    posting_view_bench_id(ans.event_id, 0x20u, 1u);
    posting_view_bench_seed_cut(ans.event_id, 1u);
    posting_view_bench_seed_pub(&pub_spec);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    posting_view_ren_check_show_blob(test, secret);
    CHECK(test, strstr(view_ren_bench.rendered, "images: hero-1\n") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "cut: djs (over byte bound)\n") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "address=https://post.example/live/1\n") != NULL);
}

static void t_posting_view_where_inline_and_blob(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 8, .outcome = 1};
    posting_view_bench_pub_spec pub_spec = {.num = 1, .channel = 1, .state = 3,
                                            .stamp_us = POSTING_VIEW_BENCH_BASE_US,
                                            .url = "https://post.example/1"};
    const unsigned char *blob = NULL;
    uint32_t blob_len = 0;
    posting_view_ren_open(test);
    posting_view_bench_id(ans.event_id, 0x20u, 5u);
    for (uint32_t num = 1; num <= 2u; num++) {
        posting_view_ren_post(num, (uint8_t)num, 3, 0);
        memcpy(posting_view_bench_posts()->entries[num - 1u].event_id, ans.event_id, 16);
    }
    posting_view_bench_seed_pub(&pub_spec);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_ren_bench.rendered, "address=https://post.example/1") != NULL);
    for (uint32_t num = 3; num <= 17u; num++) {
        posting_view_ren_post(num, 1, 3, 0);
        memcpy(posting_view_bench_posts()->entries[num - 1u].event_id, ans.event_id, 16);
    }
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_ren_bench.rendered, "rows=17\nlist_blob: ") != NULL);
    CHECK(test, posting_view_bench_blob(&view_ren_bench, &blob, &blob_len));
    CHECK(test, blob_len > 0);
}

static void t_posting_view_period_inline_and_blob(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 4, .outcome = 1, .count = 1, .refused_count = 1, .revision = 2};
    const char *tail = "10000000000000000000000000000001 1 0\n10000000000000000000000000000002 0 38\n";
    const unsigned char *blob = NULL;
    uint32_t blob_len = 0;
    size_t used = 0;
    posting_view_ren_open(test);
    ans.tail_bytes = (uint16_t)strlen(tail);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, tail, ans.tail_bytes), EVTEST_OK);
    CHECK(test, strstr(view_ren_bench.rendered, "unlisted_in_period=2\n") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered,
                       "content hash does not match the current text, somebody may have changed it. Call show, read it,"
                       " and approve with the hash it gives.") != NULL);
    for (uint32_t idx = 0; idx < 17u; idx++) {
        used += (size_t)snprintf(view_ren_big_tail + used, sizeof view_ren_big_tail - used,
                                 "100000000000000000000000000000%02u 1 0\n", idx + 1u);
    }
    ans.count = 17;
    ans.refused_count = 0;
    ans.tail_bytes = (uint16_t)used;
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, view_ren_big_tail, ans.tail_bytes), EVTEST_OK);
    CHECK(test, strstr(view_ren_bench.rendered, "list_blob: ") != NULL);
    CHECK(test, posting_view_bench_blob(&view_ren_bench, &blob, &blob_len));
}

static void t_posting_view_simple_refusal_and_broken(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 3, .outcome = 2, .reason = 32};
    posting_view_ren_open(test);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, view_ren_bench.is_error, 1);
    CHECK_EQ_STR(test, view_ren_bench.rendered,
                 "Refused: only a person with the approver right may approve posts.\n");
    ans = (editorial_posting_answered){.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                                .address = {.system = 1, .slot = 1}},
                                       .action = 2, .outcome = 1, .revision = 2, .count = 5, .tail_bytes = 64};
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans,
                                                 "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
                                                 64),
                 EVTEST_OK);
    CHECK(test, strstr(view_ren_bench.rendered, "Edited post ") != NULL);
    ans.outcome = 5u;
    ans.reason = 34u;
    ans.tail_bytes = 0u;
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, view_ren_bench.is_error, 1);
    CHECK_EQ_STR(test, view_ren_bench.rendered, "Failed: the posting tool is not available; nothing was changed.\n");
}

static void t_posting_view_stale_draft_names_edit_for_approve_and_reject(ctest_t *test) {
    static const char general[] = "transition is not allowed for the current post state\n";
    static const char approved[] = "Nothing was changed: this post is approved already. Call show to see where it stands.\n";
    static const char stale[] = "Not rejected: this draft is stale, so it does not go out. If another text shall go out, call edit, then approve.\n";
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 3, .outcome = 2, .reason = 6};
    posting_view_ren_open(test);
    posting_view_ren_post(1, 1, 2, 0);
    posting_view_ren_post(2, 1, 3, 0);
    memcpy(ans.post_id, posting_view_bench_posts()->entries[0].post_id, sizeof ans.post_id);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, view_ren_bench.is_error, 1);
    CHECK_EQ_STR(test, view_ren_bench.rendered,
                 "Refused: this draft is stale; use edit to make a new revision, then approve that one.\n");
    ans.action = 5u;
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_STR(test, view_ren_bench.rendered, stale);
    ans.action = 3u;
    memcpy(ans.post_id, posting_view_bench_posts()->entries[1].post_id, sizeof ans.post_id);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_STR(test, view_ren_bench.rendered, approved);
    memset(ans.post_id, 0x5A, sizeof ans.post_id);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_STR(test, view_ren_bench.rendered, general);
}

static void t_posting_view_desk_refusal_period_and_waiting(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 3, .outcome = 2, .reason = 50, .revision = 1, .count = 1,
                                      .tail_bytes = 9};
    const char *period_tail = "10000000000000000000000000000002 0 50 2 title\n";
    static const char note[] = "desk cannot type post (1 character, first field body_text)";
    posting_view_bench_pub_spec wait = {.num = 9, .channel = 7, .state = 6, .reason = 5,
                                        .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_ren_open(test);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, "body_text", 9u), EVTEST_OK);
    CHECK_EQ_STR(test, view_ren_bench.rendered,
                 "Refused: desk cannot type this post (1 character, first field body_text).\n");
    ans.action = 4u; ans.refused_count = 1u; ans.tail_bytes = (uint16_t)strlen(period_tail);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, period_tail, ans.tail_bytes), EVTEST_OK);
    CHECK(test, strstr(view_ren_bench.rendered,
                       "refused: desk cannot type this post (2 characters, first field title).\n") != NULL);
    posting_view_bench_seed_pub(&wait);
    memcpy(posting_view_bench_pubs()->texts[0], note, sizeof note - 1u);
    posting_view_bench_pubs()->records[0].text_bytes = (uint16_t)(sizeof note - 1u);
    ans.action = 0u; ans.outcome = 1u; ans.revision = 0u; ans.count = 16u; ans.tail_bytes = 0u;
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_ren_bench.rendered, "action=fix_desk_content") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "reason=desk_content (desk cannot type post") != NULL);
}


static void view_ren_alert_fold(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = len;
    head.time_us = time_us;
    (void)posting_alerts_fold(posting_view_bench_alerts(), &head, payload);
}

static editorial_post_drafted view_ren_draft_event;
static editorial_pub_due view_ren_due_event;
static editorial_pub_waits_person view_ren_wait_event;
static channels_alert view_ren_alert_event = {.channel = 4u, .reason = 1u, .stopped = 1u};

static void view_ren_seed_alert_events(void) {
    uint8_t post_id[16], pub_id[16];
    posting_view_bench_id(post_id, 0x10u, 1u);
    posting_view_bench_id(pub_id, 0x30u, 1u);
    memset(&view_ren_draft_event, 0, sizeof view_ren_draft_event);
    memcpy(view_ren_draft_event.post_id, post_id, 16);
    view_ren_draft_event.channel = 1u;
    view_ren_draft_event.revision = 1u;
    view_ren_alert_fold(EDITORIAL_POST_DRAFTED, &view_ren_draft_event, 224u, POSTING_VIEW_BENCH_BASE_US - 30000000);
    memset(&view_ren_due_event, 0, sizeof view_ren_due_event);
    memcpy(view_ren_due_event.pub_id, pub_id, 16);
    memcpy(view_ren_due_event.post_id, post_id, 16);
    view_ren_due_event.channel = 2u;
    view_ren_due_event.mode = 1u;
    view_ren_due_event.revision = 1u;
    view_ren_alert_fold(EDITORIAL_PUB_DUE, &view_ren_due_event, sizeof view_ren_due_event,
                        POSTING_VIEW_BENCH_BASE_US - 20000000);
    memset(&view_ren_wait_event, 0, sizeof view_ren_wait_event);
    memcpy(view_ren_wait_event.pub_id, pub_id, 16);
    view_ren_wait_event.channel = 2u;
    view_ren_wait_event.reason = 2u;
    view_ren_alert_fold(EDITORIAL_PUB_WAITS_PERSON, &view_ren_wait_event, sizeof view_ren_wait_event,
                        POSTING_VIEW_BENCH_BASE_US - 20000000);
    view_ren_alert_fold(CHANNELS_ALERT, &view_ren_alert_event, sizeof view_ren_alert_event,
                        POSTING_VIEW_BENCH_BASE_US - 10000000);
}

static void view_ren_check_alerts_head(ctest_t *test) {
    CHECK(test, strstr(view_ren_bench.rendered, "alerts: 3 dropped=0\n") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "kind=channel_halted") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "action=switch_set channel=4") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "kind=pub_wait") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "reason=the channel gave no clear answer; the post may be online") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "action=resolve pub_id=30000000000000000000000000000001") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "kind=channel_halted") < strstr(view_ren_bench.rendered, "kind=pub_wait"));
}

static void view_ren_check_alerts_tail(ctest_t *test) {
    CHECK(test, strstr(view_ren_bench.rendered, "kind=draft_wait") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "action=approve post_id=10000000000000000000000000000001") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "first_utc=1799999970") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "count=1") != NULL);
}

static void t_posting_view_alerts_newest_first_and_actions(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 19, .outcome = 1, .count = 16};
    posting_view_ren_open(test);
    view_ren_seed_alert_events();
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    view_ren_check_alerts_head(test);
    view_ren_check_alerts_tail(test);
}

static void t_posting_view_alerts_show_rows_and_more(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 19, .outcome = 1, .count = 16};
    const unsigned char *blob = NULL;
    uint32_t blob_len = 0;
    posting_view_ren_open(test);
    for (uint32_t num = 1u; num <= 17u; num++) {
        uint8_t post_id[16];
        editorial_post_drafted draft;
        posting_view_bench_id(post_id, 0x10u, num);
        memset(&draft, 0, sizeof draft);
        memcpy(draft.post_id, post_id, 16);
        draft.channel = 1u;
        draft.revision = 1u;
        view_ren_alert_fold(EDITORIAL_POST_DRAFTED, &draft, 224u, POSTING_VIEW_BENCH_BASE_US - (int64_t)num * 1000000);
    }
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_ren_bench.rendered, "alerts: 17 dropped=0\nlist_blob: ") != NULL);
    CHECK(test, posting_view_bench_blob(&view_ren_bench, &blob, &blob_len));
    CHECK(test, blob_len > 0u && view_ren_bench.rendered_len <= 4096u);
    CHECK(test, strstr(view_ren_bench.rendered, "\nalert kind=") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "\nmore=1 offset=16\n") != NULL);
}

static void view_ren_seed_full_tables(void) {
    for (uint32_t num = 1u; num <= 2048u; num++) {
        posting_view_bench_post_spec post_spec = {.num = num, .channel = 1, .state = 1, .text = "Post",
                                                  .stamp_us = POSTING_VIEW_BENCH_BASE_US - (int64_t)num * 1000000};
        posting_view_bench_seed_post(&post_spec);
    }
    for (uint32_t num = 1u; num <= 4096u; num++) {
        posting_view_bench_pub_spec wait = {.num = num, .channel = 1, .state = 6, .reason = 2,
                                            .stamp_us = POSTING_VIEW_BENCH_BASE_US - (int64_t)num * 1000000};
        posting_view_bench_seed_pub(&wait);
    }
}

static void view_ren_check_full_head(ctest_t *test) {
    CHECK(test, strstr(view_ren_bench.rendered, "waiting_all:\n") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "drafts count=2048 oldest_age_s=2048") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "publications_wait count=4096 oldest_age_s=4096") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "unknown count=0 oldest_age_s=0 action=none") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "manual_packs count=0 oldest_age_s=0 action=none") != NULL);
}

static void view_ren_check_full_tail(ctest_t *test) {
    CHECK(test, strstr(view_ren_bench.rendered, "desk_runs count=0 oldest_age_s=0 action=none") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "channels_halted count=0 oldest_age_s=0 action=none") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "list_blob") == NULL);
    CHECK(test, view_ren_bench.rendered_len < 1060u);
}

static void t_posting_view_waiting_all_groups_and_small_with_full_tables(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 20, .outcome = 1};
    posting_view_ren_open(test);
    view_ren_seed_full_tables();
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    view_ren_check_full_head(test);
    view_ren_check_full_tail(test);
}

static void t_posting_view_waiting_all_alert_groups(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 20, .outcome = 1};
    uint8_t pub_id[16], job_id[16];
    assist_job_opened job = {.channel = 7u, .revision = 1u, .playbook_name_bytes = 1u};
    assist_job_reported report = {.channel = 7u, .result = 4u, .stop_reason = 4u};
    channels_alert alert = {.channel = 4u, .reason = 1u, .stopped = 1u};
    posting_view_ren_open(test);
    posting_view_bench_id(pub_id, 0x30u, 2u);
    posting_view_bench_id(job_id, 0x40u, 2u);
    memcpy(job.job_id, job_id, 16); memcpy(job.pub_id, pub_id, 16);
    job.playbook_name[0] = 'p';
    view_ren_alert_fold(ASSIST_JOB_OPENED, &job, sizeof job, POSTING_VIEW_BENCH_BASE_US - 30000000);
    memcpy(report.job_id, job_id, 16); memcpy(report.pub_id, pub_id, 16);
    view_ren_alert_fold(ASSIST_JOB_REPORTED, &report, sizeof report, POSTING_VIEW_BENCH_BASE_US - 20000000);
    view_ren_alert_fold(CHANNELS_ALERT, &alert, sizeof alert, POSTING_VIEW_BENCH_BASE_US - 10000000);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(view_ren_bench.rendered, "desk_runs count=1 oldest_age_s=20 action=clear site_id=7 reason=4") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "channels_halted count=1 oldest_age_s=10 action=switch_set channel=4") != NULL);
}

static void view_ren_seed_desk_stop(uint32_t post_num, int64_t time_us) {
    assist_desk_site_set site = {.site_id = 23u, .channel = 7u, .flags = 0u};
    assist_job_opened job = {.channel = 7u, .revision = 1u, .playbook_name_bytes = 1u};
    assist_job_reported report = {.channel = 7u, .result = 4u, .stop_reason = 4u};
    uint8_t job_id[16], pub_id[16];
    posting_view_bench_id(job_id, 0x40u, post_num);
    posting_view_bench_id(pub_id, 0x30u, post_num);
    memcpy(job.job_id, job_id, 16);
    memcpy(job.pub_id, pub_id, 16);
    posting_view_bench_id(job.post_id, 0x10u, post_num);
    job.playbook_name[0] = 'p';
    view_ren_alert_fold(ASSIST_DESK_SITE_SET, &site, sizeof site, time_us - 3000000);
    view_ren_alert_fold(ASSIST_JOB_OPENED, &job, sizeof job, time_us - 2000000);
    memcpy(report.job_id, job_id, 16);
    memcpy(report.pub_id, pub_id, 16);
    view_ren_alert_fold(ASSIST_JOB_REPORTED, &report, sizeof report, time_us - 1000000);
}

static void view_ren_check_desk_alert(ctest_t *test, const char *hex_event) {
    char expected[256];
    CHECK(test, strstr(view_ren_bench.rendered, "alerts: 1 dropped=0\n") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "kind=desk_stopped") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "site=23") != NULL);
    (void)snprintf(expected, sizeof expected, "event=%s", hex_event);
    CHECK(test, strstr(view_ren_bench.rendered, expected) != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "reason=sign-in needed") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "action=clear site_id=23 reason=4") != NULL);
}

static void t_posting_view_alerts_show_desk_place_and_clear(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 19, .outcome = 1, .count = 16};
    posting_view_bench_post_spec post_spec = {.num = 4, .channel = 7, .state = 3, .text = "Post",
                                              .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    uint8_t event_id[16];
    char hex_event[33];
    posting_view_ren_open(test);
    posting_view_bench_seed_post(&post_spec);
    posting_view_bench_id(event_id, 0x20u, 4u);
    posting_view_bench_hex(event_id, 16u, hex_event);
    view_ren_seed_desk_stop(4u, POSTING_VIEW_BENCH_BASE_US);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    view_ren_check_desk_alert(test, hex_event);
}

static void view_ren_check_desk_needs(ctest_t *test, const char *hex_event) {
    char expected[256];
    CHECK(test, strstr(view_ren_bench.rendered, "needs_person site=23 reason=sign-in needed since_utc=") != NULL);
    (void)snprintf(expected, sizeof expected, "event=%s action=clear site_id=23 reason=4 do=Sign in at the console.",
                   hex_event);
    CHECK(test, strstr(view_ren_bench.rendered, expected) != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "desk_runs count=1 oldest_age_s=1 action=clear site_id=23 reason=4") != NULL);
}

static void t_posting_view_waiting_all_lists_needs_per_site(ctest_t *test) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = 20, .outcome = 1};
    posting_view_bench_post_spec post_spec = {.num = 4, .channel = 7, .state = 3, .text = "Post",
                                              .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    uint8_t event_id[16];
    char hex_event[33];
    posting_view_ren_open(test);
    posting_view_bench_seed_post(&post_spec);
    posting_view_bench_id(event_id, 0x20u, 4u);
    posting_view_bench_hex(event_id, 16u, hex_event);
    view_ren_seed_desk_stop(4u, POSTING_VIEW_BENCH_BASE_US);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_ren_bench, &ans, NULL, 0), EVTEST_OK);
    view_ren_check_desk_needs(test, hex_event);
}

CTEST_SUITE("posting_view_render",
            {"waiting_order_and_actions", t_posting_view_waiting_order_and_actions},
            {"desk_refusal_period_and_waiting", t_posting_view_desk_refusal_period_and_waiting},
            {"waiting_shows_rows_and_more", t_posting_view_waiting_shows_rows_and_more},
            {"show_emits_blob_and_prints_text_last", t_posting_view_show_emits_blob_and_prints_text_last},
            {"where_inline_and_blob", t_posting_view_where_inline_and_blob},
            {"period_inline_and_blob", t_posting_view_period_inline_and_blob},
            {"simple_refusal_and_broken", t_posting_view_simple_refusal_and_broken},
            {"alerts_newest_first_and_actions", t_posting_view_alerts_newest_first_and_actions},
            {"alerts_show_rows_and_more", t_posting_view_alerts_show_rows_and_more},
            {"waiting_all_groups_and_small_with_full_tables", t_posting_view_waiting_all_groups_and_small_with_full_tables},
            {"waiting_all_alert_groups", t_posting_view_waiting_all_alert_groups},
            {"alerts_show_desk_place_and_clear", t_posting_view_alerts_show_desk_place_and_clear},
            {"waiting_all_lists_needs_per_site", t_posting_view_waiting_all_lists_needs_per_site},
            {"stale_draft_names_edit_for_approve_and_reject", t_posting_view_stale_draft_names_edit_for_approve_and_reject})
