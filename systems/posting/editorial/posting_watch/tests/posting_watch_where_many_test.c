#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

static posting_view_bench where_many_bench;

static bool where_many_edited(uint32_t count) {
    publications_book *pubs = posting_view_bench_pubs();
    posting_view_bench_post_spec post = {.num = 1u, .channel = 1u, .state = 3u, .text = "Post", .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_bench_pub_spec pub = {.channel = 1u, .state = 3u, .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_bench_seed_post(&post);
    posting_view_bench_id(posting_view_bench_posts()->entries[0].event_id, 0x20u, 61u);
    for (uint32_t number = 1u; number <= count; number++) {
        pub.num = number;
        posting_view_bench_seed_pub(&pub);
        memcpy(pubs->records[number - 1u].post_id, posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES);
        pubs->records[number - 1u].revision = number;
    }
    return pubs->count == count;
}

static bool where_many_answer(uint32_t count) {
    editorial_posting_answered answered = {.action = 8, .outcome = 1};
    answered.call.ticket = (call_ticket){.conn = 1, .person = 1, .caller = 1};
    answered.call.address = (call_address){.system = 1, .slot = 1};
    posting_view_bench_id(answered.event_id, 0x20u, 61u);
    if (!posting_view_bench_open(&where_many_bench) || !where_many_edited(count)) return false;
    return posting_view_bench_render(&where_many_bench, &answered, NULL, 0) == EVTEST_OK;
}

static uint32_t where_many_count(const unsigned char *text, uint32_t length, const char *needle) {
    const size_t size = strlen(needle);
    uint32_t found = 0;
    for (size_t place = 0; place + size <= length; place++) found += memcmp(text + place, needle, size) == 0;
    return found;
}

static const char *where_many_pub(uint32_t number) {
    static char words[8u + 2u * EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    posting_view_buf buf = {.data = words, .cap = sizeof words};
    memset(words, 0, sizeof words);
    posting_view_bench_id(pub_id, 0x30u, number);
    posting_view_buf_id(&buf, " pub=", pub_id);
    return words;
}

static void t_every_publication_of_a_post_is_listed(ctest_t *test) {
    const unsigned char *blob = NULL;
    uint32_t length = 0;
    CHECK(test, where_many_answer(40u));
    CHECK(test, strstr(where_many_bench.rendered, " rows=40\n") != NULL);
    CHECK(test, strstr(where_many_bench.rendered, "truncated=1") == NULL);
    CHECK(test, posting_view_bench_blob(&where_many_bench, &blob, &length));
    CHECK_EQ_U64(test, where_many_count(blob, length, " pub="), 40u);
    for (uint32_t number = 1u; number <= 40u; number++) {
        CHECK_EQ_U64(test, where_many_count(blob, length, where_many_pub(number)), 1u);
    }
}

static void t_sixteen_publications_stay_in_the_answer(ctest_t *test) {
    CHECK(test, where_many_answer(16u));
    CHECK(test, strstr(where_many_bench.rendered, "list_blob: ") == NULL);
    CHECK_EQ_U64(test, where_many_count((const unsigned char *)where_many_bench.rendered, (uint32_t)where_many_bench.rendered_len, " pub="), 16u);
}

static void t_more_rows_than_the_list_holds_say_so(ctest_t *test) {
    const unsigned char *blob = NULL;
    uint32_t length = 0;
    CHECK(test, where_many_answer(600u));
    CHECK(test, strstr(where_many_bench.rendered, " rows=600\n") != NULL);
    CHECK(test, strstr(where_many_bench.rendered, "truncated=1") != NULL);
    CHECK(test, posting_view_bench_blob(&where_many_bench, &blob, &length));
    CHECK(test, where_many_count(blob, length, " pub=") > 16u);
    CHECK(test, where_many_count(blob, length, " pub=") <= 512u);
}

CTEST_SUITE("posting_watch_where_many",
            {"every_publication_of_a_post_is_listed", t_every_publication_of_a_post_is_listed},
            {"sixteen_publications_stay_in_the_answer", t_sixteen_publications_stay_in_the_answer},
            {"more_rows_than_the_list_holds_say_so", t_more_rows_than_the_list_holds_say_so})
