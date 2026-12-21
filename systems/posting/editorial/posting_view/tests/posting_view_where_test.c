#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

static posting_view_bench posting_view_where_bench;

static void posting_view_where_seed_post(uint32_t num, uint8_t channel, uint8_t state,
                                         const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    posting_view_bench_post_spec spec = {.num = num, .channel = channel, .state = state, .text = "Post",
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_bench_seed_post(&spec);
    memcpy(posting_view_bench_posts()->entries[posting_view_bench_posts()->count - 1u].event_id,
           event_id, EDITORIAL_ID_BYTES);
}

static void posting_view_where_seed_pub(uint32_t num, uint8_t channel, uint8_t state, const char *url) {
    posting_view_bench_pub_spec spec = {.num = num, .channel = channel, .state = state,
                                        .stamp_us = POSTING_VIEW_BENCH_BASE_US, .url = url};
    posting_view_bench_seed_pub(&spec);
}

static uint32_t posting_view_where_count_text(const char *needle) {
    size_t len = strlen(needle);
    uint32_t found = 0;
    const char *cursor = posting_view_where_bench.rendered;
    while ((cursor = strstr(cursor, needle)) != NULL) {
        found += 1u;
        cursor += len;
    }
    return found;
}

static void posting_view_where_open(ctest_t *test, editorial_posting_answered *ans, uint32_t event_num) {
    memset(ans, 0, sizeof *ans);
    ans->call.ticket = (call_ticket){.conn = 1, .person = 1, .caller = 1};
    ans->call.address = (call_address){.system = 1, .slot = 1};
    ans->action = 8;
    ans->outcome = 1;
    CHECK(test, posting_view_bench_open(&posting_view_where_bench));
    posting_view_bench_id(ans->event_id, 0x20u, event_num);
}

static void posting_view_where_seed_channel(uint8_t channel, uint8_t outcome_class, uint8_t service) {
    posting_content_channel *slot = &posting_view_bench_content()->channels[channel - 1u];
    slot->has_desc = 1u;
    slot->desc.channel = channel;
    slot->desc.mode = EDITORIAL_MODE_API;
    slot->desc.outcome_class = outcome_class;
    slot->desc.service = service;
    slot->desc.enabled = 1u;
}

static void posting_view_where_seed_gone(ctest_t *test, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                         uint8_t channel, int64_t gone_utc) {
    channels_gone event;
    ev_head head;
    memset(&event, 0, sizeof event);
    memset(&head, 0, sizeof head);
    memcpy(event.pub_id, pub_id, EDITORIAL_ID_BYTES);
    event.gone_utc = gone_utc;
    event.channel = channel;
    event.step = 1u;
    event.absent_count = 2u;
    head.kind = CHANNELS_GONE;
    head.len = (uint32_t)sizeof event;
    CHECK(test, pub_marks_fold(posting_view_bench_marks(), &head, &event));
}

static void t_where_shows_gone_and_unwatched(ctest_t *test) {
    editorial_posting_answered ans;
    publications_book *pubs = posting_view_bench_pubs();
    posting_view_where_open(test, &ans, 50u);
    posting_view_where_seed_channel(1u, 1u, 1u);
    posting_view_where_seed_channel(2u, 2u, 1u);
    posting_view_where_seed_channel(3u, 1u, 3u);
    posting_view_where_seed_post(1u, 1u, 3u, ans.event_id);
    posting_view_where_seed_post(2u, 2u, 3u, ans.event_id);
    posting_view_where_seed_post(3u, 3u, 3u, ans.event_id);
    posting_view_where_seed_pub(1u, 1u, 3u, "https://post.example/gone");
    posting_view_where_seed_pub(2u, 2u, 3u, "https://post.example/unwatched");
    posting_view_where_seed_pub(3u, 3u, 3u, "https://post.example/watched");
    posting_view_where_seed_gone(test, pubs->records[0].pub_id, 1u, 12345);
    pubs->records[0].confirmed = 1u;
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(posting_view_where_bench.rendered, "gone=1 gone_utc=12345") != NULL);
    CHECK(test, strstr(posting_view_where_bench.rendered, "address=https://post.example/gone") != NULL);
    CHECK_EQ_U64(test, posting_view_where_count_text("watch=unwatched (channel cannot be asked)"), 1u);
    CHECK(test, strstr(posting_view_where_bench.rendered, "ch=3 ") != NULL);
}

static void t_where_shows_wait_reasons_in_plain_words(ctest_t *test) {
    static const char *const reasons[5] = {"reason=manual channel", "reason=unknown unresolved",
                                           "reason=login or challenge", "reason=auth failed",
                                           "reason=desk content"};
    editorial_posting_answered ans;
    publications_book *pubs = posting_view_bench_pubs();
    posting_view_where_open(test, &ans, 51u);
    for (uint32_t num = 1u; num <= 5u; num++) {
        posting_view_where_seed_post(num, 1u, 3u, ans.event_id);
        posting_view_where_seed_pub(num, 1u, 6u, NULL);
        pubs->records[num - 1u].reason = (uint8_t)num;
    }
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    for (uint32_t idx = 0; idx < 5u; idx++) {
        CHECK(test, strstr(posting_view_where_bench.rendered, reasons[idx]) != NULL);
    }
}

static void posting_view_where_seed_full(ctest_t *test, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    publications_book *pubs = posting_view_bench_pubs();
    for (uint32_t num = 1u; num <= 2048u; num++) {
        posting_view_where_seed_post(num, 1u, 3u, event_id);
    }
    for (uint32_t num = 1u; num <= 4096u; num++) {
        posting_view_where_seed_pub(num, 1u, 6u, "https://post.example/full");
        memcpy(pubs->records[num - 1u].post_id, posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES);
        pubs->records[num - 1u].reason = 2u;
    }
    CHECK_EQ_U64(test, posting_view_bench_posts()->count, 2048u);
    CHECK_EQ_U64(test, pubs->count, 4096u);
}

static void t_where_stays_small_with_every_table_full(ctest_t *test) {
    editorial_posting_answered ans;
    const unsigned char *blob = NULL;
    uint32_t blob_len = 0;
    posting_view_where_open(test, &ans, 60u);
    posting_view_where_seed_full(test, ans.event_id);
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, posting_view_where_bench.rendered_len < 200u);
    CHECK(test, strstr(posting_view_where_bench.rendered, "where: ") != NULL);
    CHECK(test, strstr(posting_view_where_bench.rendered, "list_blob: ") != NULL);
    CHECK(test, strstr(posting_view_where_bench.rendered, "truncated=1") != NULL);
    CHECK_EQ_U64(test, posting_view_bench_count(&posting_view_where_bench, EDITORIAL_IO_BLOB_CLOSE), 1u);
    CHECK(test, posting_view_bench_blob(&posting_view_where_bench, &blob, &blob_len));
    CHECK(test, blob_len > 0u);
}

CTEST_SUITE("posting_view_where",
            {"where_shows_gone_and_unwatched", t_where_shows_gone_and_unwatched},
            {"where_shows_wait_reasons_in_plain_words", t_where_shows_wait_reasons_in_plain_words},
            {"where_stays_small_with_every_table_full", t_where_stays_small_with_every_table_full})
