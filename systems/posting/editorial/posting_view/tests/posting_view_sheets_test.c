#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum { SHEETS_POSTS = 7, SHEETS_ROWS = 5, SHEETS_HEX = 32 };

static posting_view_bench sheets_bench;
static posting_view_scratch sheets_scratch;
static posting_view_facts sheets_facts;
static unsigned char sheets_place[ROWS_TAIL_MAX];
static char sheets_hex[SHEETS_HEX + 1];

static posting_sheets_page sheets_page(void) {
    return (posting_sheets_page){.place = sheets_place, .capacity = sizeof sheets_place, .bytes = 7u, .before = 7u, .gone = true, .whole = true};
}

static posting_view_sheet_ask sheets_ask(core_str_t item) {
    sheets_facts = (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                        .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                        .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                        .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                        .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                        .messages = posting_view_bench_state(), .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
    memset(&sheets_scratch, 0x5a, sizeof sheets_scratch);
    return (posting_view_sheet_ask){.facts = &sheets_facts, .scratch = &sheets_scratch, .item = item, .rows = SHEETS_ROWS};
}

static core_str_t sheets_number(uint32_t number) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_view_bench_id(post_id, 0x10u, number);
    posting_view_bench_hex(post_id, sizeof post_id, sheets_hex);
    return (core_str_t){sheets_hex, SHEETS_HEX};
}

static uint32_t sheets_count(ctest_t *test, const posting_sheets_page *page, const rows_table *table, uint64_t rest) {
    rows_data data;
    rows_place place = {0};
    uint32_t count = 0u;
    CHECK(test, rows_data_open(&data, page->place, page->bytes, table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0u, page->bytes}, POSTING_SHEETS_SHAPE_WAITING), rest);
    while (rows_data_next(&data, &place)) count += 1u;
    return count;
}

static void sheets_seed(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&sheets_bench));
    for (uint32_t number = 1u; number <= SHEETS_POSTS; number++) {
        posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_DRAFT, (int64_t)number * POSTING_VIEW_WAIT_KIT_DAY);
    }
}

static void sheets_check_list(ctest_t *test, core_str_t after, uint32_t before, uint32_t rows) {
    const posting_view_sheet_ask ask = sheets_ask(after);
    posting_sheets_page page = sheets_page();
    CHECK(test, posting_view_collect_waiting(&ask, &page));
    CHECK_EQ_U64(test, page.before, before);
    CHECK_EQ_U64(test, page.gone, after.len > 0u && before == 0u);
    CHECK_EQ_U64(test, sheets_count(test, &page, &posting_sheets_waiting_table, SHEETS_POSTS - before - rows), rows);
}

static void list_goes_on_and_begins_anew(ctest_t *test) {
    sheets_seed(test);
    sheets_check_list(test, (core_str_t){NULL, 0u}, 0u, SHEETS_ROWS);
    sheets_check_list(test, sheets_number(5u), 5u, 2u);
    sheets_check_list(test, sheets_number(SHEETS_POSTS), 0u, SHEETS_ROWS);
    sheets_check_list(test, sheets_number(99u), 0u, SHEETS_ROWS);
    sheets_check_list(test, core_str_from_cstr("not a number"), 0u, SHEETS_ROWS);
}

static void list_refuses_what_it_cannot_do(ctest_t *test) {
    posting_view_sheet_ask ask;
    posting_sheets_page page = sheets_page();
    sheets_seed(test);
    ask = sheets_ask((core_str_t){NULL, 0u});
    ask.rows = 0u;
    CHECK(test, !posting_view_collect_waiting(&ask, &page));
    CHECK(test, page.bytes == 0u && page.before == 0u && !page.gone && !page.whole);
    ask.rows = ROWS_PAGE_ROWS + 1u;
    CHECK(test, !posting_view_collect_waiting(&ask, &page));
    ask.rows = SHEETS_ROWS;
    page.capacity = 60u;
    CHECK(test, !posting_view_collect_waiting(&ask, &page));
    CHECK_EQ_U64(test, page.bytes, 0u);
    page.place = NULL;
    CHECK(test, !posting_view_collect_waiting(&ask, &page));
    CHECK(test, !posting_view_collect_post(&ask, &page));
}

static void post_is_there_or_not(ctest_t *test) {
    posting_view_sheet_ask ask;
    posting_sheets_page page = sheets_page();
    CHECK(test, posting_view_show_kit_open(&sheets_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    ask = sheets_ask(sheets_number(POSTING_VIEW_SHOW_KIT_POST));
    CHECK(test, posting_view_collect_post(&ask, &page));
    CHECK_EQ_U64(test, sheets_count(test, &page, &posting_sheets_post_table, 0u), 1u);
    ask = sheets_ask(sheets_number(99u));
    CHECK(test, posting_view_collect_post(&ask, &page));
    CHECK_EQ_U64(test, page.bytes, 0u);
    ask = sheets_ask((core_str_t){NULL, 0u});
    page = sheets_page();
    CHECK(test, posting_view_collect_post(&ask, &page));
    CHECK_EQ_U64(test, page.bytes, 0u);
    ask = sheets_ask(sheets_number(POSTING_VIEW_SHOW_KIT_POST));
    page.capacity = 100u;
    CHECK(test, !posting_view_collect_post(&ask, &page));
    CHECK_EQ_U64(test, page.bytes, 0u);
}

CTEST_SUITE("posting_view_sheets",
            {"list_goes_on_and_begins_anew", list_goes_on_and_begins_anew},
            {"list_refuses_what_it_cannot_do", list_refuses_what_it_cannot_do},
            {"post_is_there_or_not", post_is_there_or_not})
