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
    CHECK(test, strstr(view_ren_bench.rendered, "action=edit") < strstr(view_ren_bench.rendered, "action=retry"));
    CHECK(test, strstr(view_ren_bench.rendered, "action=retry") <
                    strstr(view_ren_bench.rendered, "action=check_or_resolve"));
    CHECK(test, strstr(view_ren_bench.rendered, "action=record_link") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "action=complete_challenge") != NULL);
    CHECK(test, strstr(view_ren_bench.rendered, "action=refresh_auth") != NULL);
}

static void t_posting_view_waiting_switches_to_blob(ctest_t *test) {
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
    CHECK(test, blob_len > 0 && view_ren_bench.rendered_len < 200u);
}

static void posting_view_ren_check_show_blob(ctest_t *test, const char *secret) {
    const unsigned char *blob = NULL;
    uint32_t blob_len = 0;
    uint8_t digest[32];
    char hex_digest[65];
    CHECK(test, strstr(view_ren_bench.rendered, secret) == NULL);
    CHECK(test, posting_view_bench_blob(&view_ren_bench, &blob, &blob_len));
    CHECK_EQ_U64(test, blob_len, strlen(secret));
    CHECK(test, memcmp(blob, secret, blob_len) == 0);
    CHECK(test, sha256_of(secret, strlen(secret), digest));
    posting_view_bench_hex(digest, 32, hex_digest);
    CHECK(test, strstr(view_ren_bench.rendered, hex_digest) != NULL);
}

static void t_posting_view_show_uses_blob_not_inline_text(ctest_t *test) {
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
                       "content hash does not match the current revision; review and try again.") != NULL);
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

CTEST_SUITE("posting_view_render",
            {"waiting_order_and_actions", t_posting_view_waiting_order_and_actions},
            {"desk_refusal_period_and_waiting", t_posting_view_desk_refusal_period_and_waiting},
            {"waiting_switches_to_blob", t_posting_view_waiting_switches_to_blob},
            {"show_uses_blob_not_inline_text", t_posting_view_show_uses_blob_not_inline_text},
            {"where_inline_and_blob", t_posting_view_where_inline_and_blob},
            {"period_inline_and_blob", t_posting_view_period_inline_and_blob},
            {"simple_refusal_and_broken", t_posting_view_simple_refusal_and_broken})
