#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_data_kit.h"

enum {
    TREAD_OTHER = 10,
    TREAD_IDS_MAX = 600,
    TREAD_ASKED_ROOM = 512,
    TREAD_TEXT_PAGE = 50,
    TREAD_PAGES_COUNT = 52
};

static char tread_asked[TREAD_ASKED_ROOM];
static uint32_t tread_text_ids[TREAD_IDS_MAX];
static uint32_t tread_page_ids[TREAD_IDS_MAX];
static uint32_t tread_seen[TREAD_IDS_MAX];
static uint32_t tread_person;
static knowhow_keep_state tread_preset;

static void knowhow_ask_tread_do(uint16_t tool, uint32_t person, const char *args) {
    (void)knowhow_ask_bench_ask_as(tool, person, args);
    (void)knowhow_ask_bench_fold_outputs();
}

static void knowhow_ask_tread_expect_both(ctest_t *test, const char *args, const uint32_t *wanted, uint32_t wanted_count) {
    bool is_error = false;
    const char *reply = NULL;
    rows_data data;
    uint32_t text_count = 0;
    uint32_t page_count = 0;
    uint32_t person = tread_person;
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_LIST, person, args), EVTEST_OK);
    reply = knowhow_ask_bench_reply(&is_error);
    CHECK(test, !is_error && reply != NULL);
    text_count = knowhow_ask_dkit_text_ids(reply, true, tread_text_ids, TREAD_IDS_MAX);
    CHECK_EQ_U64(test, text_count, wanted_count);
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, person, args, &data));
    page_count = knowhow_ask_dkit_page_ids(&data, tread_page_ids, TREAD_IDS_MAX);
    CHECK_EQ_U64(test, page_count, wanted_count);
    for (uint32_t index = 0; index < wanted_count; index++) {
        CHECK_EQ_U64(test, tread_text_ids[index], wanted[index]);
        CHECK_EQ_U64(test, tread_page_ids[index], wanted[index]);
    }
}

static void knowhow_ask_tread_expect_empty(ctest_t *test, uint32_t person, const char *args) {
    rows_data data;
    static const char empty_text[] = "Know-how articles (number | title | category | access | version | changed):\nNo article matches.\n";
    CHECK(test, bench_done_is(KNOWHOW_TOOL_LIST, person, args, empty_text));
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, person, args, &data));
    CHECK_EQ_U64(test, data.bytes, 0);
}

static uint32_t knowhow_ask_tread_make(const char *title, const char *extra) {
    (void)snprintf(tread_asked, sizeof tread_asked, "{\"title\":\"%s\",\"body\":\"b\"%s}", title, extra);
    return bench_create(tread_asked);
}

static void knowhow_ask_tread_require(uint32_t article, const char *who) {
    (void)snprintf(tread_asked, sizeof tread_asked, "{\"article\":%u%s}", article, who);
    knowhow_ask_tread_do(KNOWHOW_TOOL_REQUIRE, BENCH_OWNER, tread_asked);
}

static void knowhow_ask_tread_mark_read(uint32_t article, uint32_t person) {
    (void)snprintf(tread_asked, sizeof tread_asked, "{\"article\":%u}", article);
    knowhow_ask_tread_do(KNOWHOW_TOOL_READ, person, tread_asked);
}

static void knowhow_ask_tread_seed_kinds(uint32_t *articles) {
    knowhow_ask_dkit_person_add(TREAD_OTHER, "Pat Example", "pat@example.com");
    articles[0] = knowhow_ask_tread_make("All", "");
    articles[1] = knowhow_ask_tread_make("Me", "");
    articles[2] = knowhow_ask_tread_make("Other", "");
    articles[3] = knowhow_ask_tread_make("Bar", "");
    articles[4] = knowhow_ask_tread_make("Pos", "");
    articles[5] = knowhow_ask_tread_make("Plain", "");
    knowhow_ask_tread_require(articles[0], ",\"everyone\":true");
    knowhow_ask_tread_require(articles[1], ",\"people\":[2]");
    knowhow_ask_tread_require(articles[2], ",\"people\":[10]");
    knowhow_ask_tread_require(articles[3], ",\"roles\":[\"bar\"]");
    knowhow_ask_tread_require(articles[4], ",\"positions\":[3]");
}

static void knowhow_ask_tread_kinds_and_other_hidden(ctest_t *test) {
    uint32_t articles[6] = {0};
    uint32_t expected_staff[4] = {0};
    uint32_t expected_offset[2] = {0};
    CHECK(test, knowhow_ask_bench_reset());
    knowhow_ask_tread_seed_kinds(articles);
    expected_staff[0] = articles[0];
    expected_staff[1] = articles[1];
    expected_staff[2] = articles[3];
    expected_staff[3] = articles[4];
    tread_person = BENCH_STAFF;
    knowhow_ask_tread_expect_both(test, "{\"to_read\":true}", expected_staff, 4);
    expected_offset[0] = articles[3];
    expected_offset[1] = articles[4];
    knowhow_ask_tread_expect_both(test, "{\"to_read\":true,\"offset\":2}", expected_offset, 2);
    knowhow_ask_tread_expect_empty(test, BENCH_STAFF, "{\"to_read\":true,\"offset\":4}");
}

static void knowhow_ask_tread_marks_and_new_version(ctest_t *test) {
    uint32_t article = 0;
    uint32_t only[1] = {0};
    CHECK(test, knowhow_ask_bench_reset());
    knowhow_ask_dkit_person_add(TREAD_OTHER, "Pat Example", "pat@example.com");
    article = knowhow_ask_tread_make("Policy", "");
    knowhow_ask_tread_require(article, ",\"everyone\":true");
    only[0] = article;
    tread_person = BENCH_STAFF;
    knowhow_ask_tread_expect_both(test, "{\"to_read\":true}", only, 1);
    knowhow_ask_tread_mark_read(article, TREAD_OTHER);
    knowhow_ask_tread_expect_both(test, "{\"to_read\":true}", only, 1);
    knowhow_ask_tread_mark_read(article, BENCH_STAFF);
    knowhow_ask_tread_expect_empty(test, BENCH_STAFF, "{\"to_read\":true}");
    (void)snprintf(tread_asked, sizeof tread_asked, "{\"article\":%u,\"body\":\"v2\"}", article);
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, tread_asked), 2);
    knowhow_ask_tread_expect_both(test, "{\"to_read\":true}", only, 1);
}

static void knowhow_ask_tread_owners_and_may_see_first(ctest_t *test) {
    uint32_t first = 0;
    uint32_t secret = 0;
    uint32_t staff_want[1] = {0};
    uint32_t owner_want[2] = {0};
    CHECK(test, knowhow_ask_bench_reset());
    first = knowhow_ask_tread_make("Public", "");
    secret = knowhow_ask_tread_make("Secret", ",\"access\":\"owners\"");
    knowhow_ask_tread_require(first, ",\"everyone\":true");
    knowhow_ask_tread_require(secret, ",\"everyone\":true");
    staff_want[0] = first;
    owner_want[0] = first;
    owner_want[1] = secret;
    tread_person = BENCH_STAFF;
    knowhow_ask_tread_expect_both(test, "{\"to_read\":true}", staff_want, 1);
    tread_person = BENCH_OWNER;
    knowhow_ask_tread_expect_both(test, "{\"to_read\":true}", owner_want, 2);
    knowhow_ask_tread_expect_empty(test, BENCH_STAFF, "{\"to_read\":true,\"offset\":1}");
}

static void knowhow_ask_tread_archived_removed_and_empty(ctest_t *test) {
    uint32_t archived = 0;
    uint32_t cleared = 0;
    CHECK(test, knowhow_ask_bench_reset());
    knowhow_ask_tread_expect_empty(test, BENCH_STAFF, "{\"to_read\":true}");
    archived = knowhow_ask_tread_make("Archived", "");
    cleared = knowhow_ask_tread_make("Cleared", "");
    knowhow_ask_tread_require(archived, ",\"everyone\":true");
    knowhow_ask_tread_require(cleared, ",\"everyone\":true");
    (void)snprintf(tread_asked, sizeof tread_asked, "{\"article\":%u}", archived);
    knowhow_ask_tread_do(KNOWHOW_TOOL_ARCHIVE, BENCH_OWNER, tread_asked);
    knowhow_ask_tread_require(cleared, ",\"everyone\":false");
    knowhow_ask_tread_expect_empty(test, BENCH_STAFF, "{\"to_read\":true}");
}

static void knowhow_ask_tread_refusals_and_bad_kinds(ctest_t *test) {
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"to_read\":\"yes\"}", "to_read must be true or false\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"newest\":1}", "newest must be true or false\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"to_read\":true,\"archived\":true}",
                                 "to_read cannot be given with archived\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"archived\":true,\"to_read\":true}",
                                 "to_read cannot be given with archived\n"));
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"to_read\":true,\"archived\":true}"));
    CHECK(test, knowhow_ask_dkit_refused_page(KNOWHOW_TOOL_LIST, BENCH_OWNER, "{\"archived\":true,\"to_read\":true}"));
    knowhow_ask_tread_expect_empty(test, BENCH_OWNER, "{\"to_read\":true,\"archived\":false}");
}

static void knowhow_ask_tread_newest_order_and_ties(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    uint32_t third = 0;
    uint32_t want[3] = {0};
    uint32_t tail_want[1] = {0};
    CHECK(test, knowhow_ask_bench_reset());
    first = knowhow_ask_tread_make("First", "");
    bench_at(bench_time_us + 1000000);
    second = knowhow_ask_tread_make("Second", "");
    third = knowhow_ask_tread_make("Third", "");
    (void)snprintf(tread_asked, sizeof tread_asked, "{\"article\":%u,\"body\":\"updated\"}", first);
    bench_at(bench_time_us + 2000000);
    CHECK_EQ_U64(test, bench_change(KNOWHOW_TOOL_UPDATE, tread_asked), 2);
    want[0] = first;
    want[1] = second > third ? second : third;
    want[2] = second > third ? third : second;
    tread_person = BENCH_OWNER;
    knowhow_ask_tread_expect_both(test, "{\"newest\":true}", want, 3);
    knowhow_ask_tread_expect_both(test, "{\"newest\":true,\"offset\":1}", want + 1, 2);
    tail_want[0] = want[2];
    knowhow_ask_tread_expect_both(test, "{\"newest\":true,\"offset\":2}", tail_want, 1);
    knowhow_ask_tread_expect_empty(test, BENCH_OWNER, "{\"newest\":true,\"offset\":3}");
}

static void knowhow_ask_tread_newest_with_filters(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    uint32_t third = 0;
    uint32_t want[2] = {0};
    CHECK(test, knowhow_ask_bench_reset());
    first = knowhow_ask_tread_make("One", ",\"category\":4,\"tags\":[\"bar\"]");
    bench_at(bench_time_us + 1000000);
    second = knowhow_ask_tread_make("Two", ",\"category\":4,\"tags\":[\"bar\"]");
    bench_at(bench_time_us + 2000000);
    third = knowhow_ask_tread_make("Three", ",\"category\":4,\"tags\":[\"bar\"]");
    knowhow_ask_tread_require(first, ",\"everyone\":true");
    knowhow_ask_tread_require(second, ",\"everyone\":true");
    (void)snprintf(tread_asked, sizeof tread_asked, "{\"article\":%u}", third);
    knowhow_ask_tread_do(KNOWHOW_TOOL_ARCHIVE, BENCH_OWNER, tread_asked);
    want[0] = second;
    want[1] = first;
    tread_person = BENCH_STAFF;
    knowhow_ask_tread_expect_both(test, "{\"newest\":true,\"category\":4,\"tag\":\"BAR\",\"to_read\":true}", want, 2);
    want[0] = third;
    knowhow_ask_tread_expect_both(test, "{\"newest\":true,\"archived\":true}", want, 1);
    bench_at(bench_time_us + (int64_t)180 * knowhow_ask_dkit_day_us + 2000000);
    want[0] = second;
    want[1] = first;
    knowhow_ask_tread_expect_both(test, "{\"newest\":true,\"stale\":true}", want, 2);
}

static void knowhow_ask_tread_seed_plain(uint32_t total, bool require_all) {
    memset(&tread_preset, 0, sizeof tread_preset);
    for (uint32_t index = 0; index < total; index++) {
        int64_t stamp = bench_time_us + (int64_t)index * 1000000;
        tread_preset.book.articles[index] = (knowhow_keep_article){.article = 5000u + index, .latest = 1, .kept = 1,
                                                                   .access = KNOWHOW_ACCESS_STAFF, .created_us = stamp,
                                                                   .changed_us = stamp};
        tread_preset.book.articles[index].versions[0] = (knowhow_keep_version){.number = 1, .editor = BENCH_OWNER};
        if (require_all) tread_preset.book.articles[index].marks.everyone = 1;
    }
    tread_preset.book.count = total;
}

static void knowhow_ask_tread_mark_seen(ctest_t *test, const uint32_t *ids, uint32_t count, uint32_t total) {
    for (uint32_t index = 0; index < count; index++) {
        uint32_t slot = ids[index] - 5000u;
        CHECK(test, ids[index] >= 5000u && slot < total);
        if (slot < total) tread_seen[slot]++;
    }
}

static void knowhow_ask_tread_walk_pages(ctest_t *test, uint32_t total, bool page_mode) {
    uint32_t offset = 0;
    uint32_t got = 0;
    bool is_error = false;
    rows_data data;
    memset(tread_seen, 0, sizeof tread_seen);
    while (offset < total) {
        (void)snprintf(tread_asked, sizeof tread_asked, "{\"newest\":true,\"offset\":%u}", offset);
        if (page_mode) {
            CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_OWNER, tread_asked, &data));
            got = knowhow_ask_dkit_page_ids(&data, tread_page_ids, TREAD_IDS_MAX);
            knowhow_ask_tread_mark_seen(test, tread_page_ids, got, total);
        } else {
            CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_LIST, BENCH_OWNER, tread_asked), EVTEST_OK);
            got = knowhow_ask_dkit_text_ids(knowhow_ask_bench_reply(&is_error), true, tread_text_ids, TREAD_IDS_MAX);
            CHECK(test, !is_error);
            knowhow_ask_tread_mark_seen(test, tread_text_ids, got, total);
        }
        CHECK(test, got > 0u);
        offset += got;
    }
    for (uint32_t index = 0; index < total; index++) CHECK_EQ_U64(test, tread_seen[index], 1);
}

static void knowhow_ask_tread_multi_page_once_each(ctest_t *test) {
    CHECK(test, knowhow_ask_bench_reset());
    knowhow_ask_tread_seed_plain(TREAD_PAGES_COUNT, false);
    CHECK(test, knowhow_ask_bench_preset(&tread_preset));
    knowhow_ask_tread_walk_pages(test, TREAD_PAGES_COUNT, false);
    knowhow_ask_tread_walk_pages(test, TREAD_PAGES_COUNT, true);
}

static void knowhow_ask_tread_check_512_page(ctest_t *test) {
    rows_data data;
    uint32_t got = 0;
    CHECK(test, knowhow_ask_dkit_ask_open(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{\"newest\":true,\"to_read\":true}", &data));
    got = knowhow_ask_dkit_page_ids(&data, tread_page_ids, TREAD_IDS_MAX);
    CHECK(test, got > 0u && bench_comparisons() <= 10000u && bench_text_reads() <= 1536u);
    for (uint32_t index = 0; index < got; index++) CHECK_EQ_U64(test, tread_page_ids[index], 5511u - index);
}

static void knowhow_ask_tread_512_order_and_bound(ctest_t *test) {
    bool is_error = false;
    uint32_t got = 0;
    CHECK(test, knowhow_ask_bench_reset());
    knowhow_ask_tread_seed_plain(KNOWHOW_KEEP_ARTICLES, true);
    CHECK(test, knowhow_ask_bench_preset(&tread_preset));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_LIST, BENCH_STAFF, "{\"newest\":true,\"to_read\":true}"), EVTEST_OK);
    got = knowhow_ask_dkit_text_ids(knowhow_ask_bench_reply(&is_error), true, tread_text_ids, TREAD_IDS_MAX);
    CHECK(test, !is_error && got == TREAD_TEXT_PAGE);
    CHECK(test, bench_text_reads() <= 150u && bench_comparisons() <= 10000u);
    for (uint32_t index = 0; index < got; index++) CHECK_EQ_U64(test, tread_text_ids[index], 5511u - index);
    knowhow_ask_tread_check_512_page(test);
}

CTEST_SUITE("knowhow_ask_to_read", {"kinds_and_other_hidden", knowhow_ask_tread_kinds_and_other_hidden},
            {"marks_and_new_version", knowhow_ask_tread_marks_and_new_version},
            {"owners_and_may_see_first", knowhow_ask_tread_owners_and_may_see_first},
            {"archived_removed_and_empty", knowhow_ask_tread_archived_removed_and_empty},
            {"refusals_and_bad_kinds", knowhow_ask_tread_refusals_and_bad_kinds},
            {"newest_order_and_ties", knowhow_ask_tread_newest_order_and_ties},
            {"newest_with_filters", knowhow_ask_tread_newest_with_filters},
            {"multi_page_once_each", knowhow_ask_tread_multi_page_once_each},
            {"bound_512_order_and_cost", knowhow_ask_tread_512_order_and_bound})
