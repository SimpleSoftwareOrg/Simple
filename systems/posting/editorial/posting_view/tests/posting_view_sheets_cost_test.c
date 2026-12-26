#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum { COST_POSTS = 300, COST_ROWS = 10, COST_TURNS = 5, COST_TEXT = 4000, COST_LIMIT_US = 100000 };

static posting_view_bench cost_bench;
static posting_view_scratch cost_scratch;
static unsigned char cost_place[ROWS_TAIL_MAX];
static char cost_text[COST_TEXT + 1];

static posting_view_facts cost_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                .messages = posting_view_bench_state(), .now_utc = POSTING_VIEW_WAIT_KIT_NOW};
}

static void cost_seed(ctest_t *test) {
    memset(cost_text, 'x', COST_TEXT);
    CHECK(test, posting_view_wait_kit_open(&cost_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    for (uint32_t number = 1u; number <= COST_POSTS; number++) {
        const posting_view_bench_post_spec post = {.num = number, .channel = 1u, .state = EDITORIAL_POST_DRAFT, .text = cost_text,
                                                   .stamp_us = POSTING_VIEW_BENCH_BASE_US + number,
                                                   .event_start_utc = POSTING_VIEW_WAIT_KIT_NOW + 10 * POSTING_VIEW_WAIT_KIT_DAY};
        const posting_view_bench_pub_spec pub = {.num = number, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE, .url = "https://post.example.test/1"};
        posting_view_wait_kit_event(number, 10 * POSTING_VIEW_WAIT_KIT_DAY, "Quiz night");
        posting_view_bench_seed_post(&post);
        posting_view_bench_seed_pub(&pub);
    }
}

static uint64_t cost_micros(const posting_view_sheet_ask *ask, posting_sheets_page *page) {
    uint64_t best = UINT64_MAX;
    for (uint32_t turn = 0u; turn < COST_TURNS; turn++) {
        const clock_t since = clock();
        uint64_t spent;
        if (!posting_view_collect_waiting(ask, page)) return UINT64_MAX;
        spent = (uint64_t)(clock() - since) * 1000000u / CLOCKS_PER_SEC;
        if (spent < best) best = spent;
    }
    return best;
}

static void ten_rows_of_three_hundred_posts(ctest_t *test) {
    const posting_view_facts facts = cost_facts();
    const posting_view_sheet_ask ask = {.facts = &facts, .scratch = &cost_scratch, .rows = COST_ROWS};
    posting_sheets_page page = {.place = cost_place, .capacity = sizeof cost_place};
    rows_data data;
    uint64_t micros;
    cost_seed(test);
    micros = cost_micros(&ask, &page);
    fprintf(stderr, "ten rows of %u posts: %llu us, %u bytes\n", (unsigned)COST_POSTS, (unsigned long long)micros, (unsigned)page.bytes);
    CHECK(test, micros < COST_LIMIT_US);
    CHECK(test, rows_data_open(&data, page.place, page.bytes, &posting_sheets_waiting_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0u, page.bytes}, POSTING_SHEETS_SHAPE_WAITING), COST_POSTS - COST_ROWS);
}

CTEST_SUITE("posting_view_sheets_cost", {"ten_rows_of_three_hundred_posts", ten_rows_of_three_hundred_posts})
