#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum {
    COST_POSTS = 300,
    COST_FULL_POSTS = POSTS_CAP,
    COST_ROWS = 10,
    COST_TEXT = 4000,
    COST_PASS_PLACES = POSTS_CAP + PUBLICATIONS_CAP,
    COST_PLACES_FIRST = COST_PASS_PLACES,
    COST_PLACES_AFTER = 2 * COST_PASS_PLACES
};

static posting_view_bench cost_bench;
static posting_view_scratch cost_scratch;
static unsigned char cost_place[ROWS_TAIL_MAX];
static char cost_text[COST_TEXT + 1];
static char cost_item_hex[EDITORIAL_ID_BYTES * 2 + 1];

static posting_view_facts cost_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                .messages = posting_view_bench_state(), .now_utc = POSTING_VIEW_WAIT_KIT_NOW};
}

static void cost_seed(ctest_t *test, uint32_t count) {
    memset(cost_text, 'x', COST_TEXT);
    cost_text[COST_TEXT] = '\0';
    CHECK(test, posting_view_wait_kit_open(&cost_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    for (uint32_t number = 1u; number <= count; number++) {
        const posting_view_bench_post_spec post = {.num = number, .channel = 1u, .state = EDITORIAL_POST_DRAFT, .text = cost_text,
                                                   .stamp_us = POSTING_VIEW_BENCH_BASE_US + number,
                                                   .event_start_utc = POSTING_VIEW_WAIT_KIT_NOW + 10 * POSTING_VIEW_WAIT_KIT_DAY};
        const posting_view_bench_pub_spec pub = {.num = number, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE, .url = "https://post.example.test/1"};
        posting_view_wait_kit_event(number, 10 * POSTING_VIEW_WAIT_KIT_DAY, "Quiz night");
        posting_view_bench_seed_post(&post);
        posting_view_bench_seed_pub(&pub);
    }
}

static void ten_rows_of_three_hundred_posts(ctest_t *test) {
    const posting_view_facts facts = cost_facts();
    const posting_view_sheet_ask ask = {.facts = &facts, .scratch = &cost_scratch, .rows = COST_ROWS};
    posting_sheets_page page = {.place = cost_place, .capacity = sizeof cost_place};
    rows_data data;
    cost_seed(test, COST_POSTS);
    cost_scratch.order.looked_at = 0u;
    CHECK(test, posting_view_collect_list(&ask, &page));
    fprintf(stderr, "ten rows of %u posts: %llu places looked at, %u bytes\n", (unsigned)COST_POSTS,
            (unsigned long long)cost_scratch.order.looked_at, (unsigned)page.bytes);
    CHECK_EQ_U64(test, cost_scratch.order.looked_at, COST_PLACES_FIRST);
    CHECK(test, rows_data_open(&data, page.place, page.bytes, &posting_sheets_waiting_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0u, page.bytes}, POSTING_SHEETS_SHAPE_WAITING), COST_POSTS - COST_ROWS);
}

static void last_page_of_full_store(ctest_t *test) {
    const posting_view_facts facts = cost_facts();
    uint8_t item_id[EDITORIAL_ID_BYTES];
    posting_view_sheet_ask ask;
    posting_sheets_page page = {.place = cost_place, .capacity = sizeof cost_place};
    rows_data data;
    cost_seed(test, COST_FULL_POSTS);
    posting_view_bench_id(item_id, 0x10u, COST_FULL_POSTS - COST_ROWS);
    posting_view_bench_hex(item_id, EDITORIAL_ID_BYTES, cost_item_hex);
    ask = (posting_view_sheet_ask){.facts = &facts, .scratch = &cost_scratch, .item = core_str_from_cstr(cost_item_hex),
                                   .rows = COST_ROWS, .list = POSTING_VIEW_LIST_WAITING};
    cost_scratch.order.looked_at = 0u;
    CHECK(test, posting_view_collect_list(&ask, &page));
    fprintf(stderr, "last page of %u posts: %llu places looked at, %u bytes\n", (unsigned)COST_FULL_POSTS,
            (unsigned long long)cost_scratch.order.looked_at, (unsigned)page.bytes);
    CHECK_EQ_U64(test, cost_scratch.order.looked_at, COST_PLACES_AFTER);
    CHECK(test, !page.gone);
    CHECK_EQ_U64(test, page.before, COST_FULL_POSTS - COST_ROWS);
    CHECK(test, rows_data_open(&data, page.place, page.bytes, &posting_sheets_waiting_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0u, page.bytes}, POSTING_SHEETS_SHAPE_WAITING), 0u);
}

static void wrap_from_last_item_of_full_store(ctest_t *test) {
    const posting_view_facts facts = cost_facts();
    uint8_t item_id[EDITORIAL_ID_BYTES];
    posting_view_sheet_ask ask;
    posting_sheets_page page = {.place = cost_place, .capacity = sizeof cost_place};
    rows_data data;
    cost_seed(test, COST_FULL_POSTS);
    posting_view_bench_id(item_id, 0x10u, COST_FULL_POSTS);
    posting_view_bench_hex(item_id, EDITORIAL_ID_BYTES, cost_item_hex);
    ask = (posting_view_sheet_ask){.facts = &facts, .scratch = &cost_scratch, .item = core_str_from_cstr(cost_item_hex),
                                   .rows = COST_ROWS, .list = POSTING_VIEW_LIST_WAITING};
    cost_scratch.order.looked_at = 0u;
    CHECK(test, posting_view_collect_list(&ask, &page));
    fprintf(stderr, "wrap from last of %u posts: %llu places looked at, %u bytes\n", (unsigned)COST_FULL_POSTS,
            (unsigned long long)cost_scratch.order.looked_at, (unsigned)page.bytes);
    CHECK_EQ_U64(test, cost_scratch.order.looked_at, COST_PLACES_AFTER);
    CHECK(test, page.gone);
    CHECK_EQ_U64(test, page.before, 0u);
    CHECK(test, rows_data_open(&data, page.place, page.bytes, &posting_sheets_waiting_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0u, page.bytes}, POSTING_SHEETS_SHAPE_WAITING),
                 COST_FULL_POSTS - COST_ROWS);
}

CTEST_SUITE("posting_view_sheets_cost",
            {"ten_rows_of_three_hundred_posts", ten_rows_of_three_hundred_posts},
            {"last_page_of_full_store", last_page_of_full_store},
            {"wrap_from_last_item_of_full_store", wrap_from_last_item_of_full_store})
