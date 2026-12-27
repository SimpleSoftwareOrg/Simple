#include <string.h>

#include "systems/posting/editorial/posting_sheets/tests/posting_sheets_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum { LIST_ALL = 40, LIST_DRAFTS = 12, LIST_PAGE = 5 };

static posting_view_bench list_bench;
static posting_sheets_kit_pair list_pair;

static void list_same(ctest_t *test, uint32_t least) {
    posting_sheets_kit_list(&list_pair, NULL, LIST_ALL);
    CHECK_EQ_U64(test, list_pair.visits, 1u);
    CHECK(test, posting_sheets_kit_same(test, &list_pair, &posting_sheets_kit_list_twin) >= least);
}

static uint64_t list_rest(const posting_sheets_kit_pair *pair) {
    rows_data data;
    if (!rows_data_open(&data, pair->sheet, pair->sheet_bytes, &posting_sheets_waiting_table)) return UINT64_MAX;
    return rows_data_rest(&data, (rows_place){0u, data.bytes}, POSTING_SHEETS_SHAPE_WAITING);
}

static void every_group_is_as_in_claude(ctest_t *test) {
    for (uint32_t group = POSTING_VIEW_GROUP_PICTURES; group < POSTING_VIEW_GROUPS; group++) {
        CHECK(test, posting_view_wait_kit_open(&list_bench));
        posting_view_wait_kit_text_row(1u, (uint8_t)group);
        posting_view_wait_kit_state_row(2u, (uint8_t)group);
        list_same(test, 0u);
    }
    for (uint32_t kind = POSTING_VIEW_WAIT_KIT_STOP_HALTED; kind <= POSTING_VIEW_WAIT_KIT_STOP_DISABLED; kind++) {
        CHECK(test, posting_view_wait_kit_open(&list_bench));
        posting_view_wait_kit_seed_stopped(1u, (posting_view_wait_kit_stop)kind);
        list_same(test, 1u);
    }
    for (uint32_t kind = POSTING_VIEW_WAIT_KIT_PLAN_TIME; kind <= POSTING_VIEW_WAIT_KIT_PLAN_NO_TIME; kind++) {
        CHECK(test, posting_view_wait_kit_open(&list_bench));
        posting_view_wait_kit_seed_plan((posting_view_wait_kit_plan)kind);
        list_same(test, 1u);
    }
}

static void empty_list_has_no_bytes(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    posting_sheets_kit_list(&list_pair, NULL, LIST_PAGE);
    CHECK_EQ_U64(test, list_pair.visits, 1u);
    CHECK_EQ_U64(test, list_pair.sheet_bytes, 0u);
}

static void next_ones_follow(ctest_t *test) {
    static const uint32_t counts[] = {5u, 5u, 2u};
    static const uint64_t rests[] = {7u, 2u, 0u};
    uint8_t after[EDITORIAL_ID_BYTES];
    char open[38] = "post:";
    core_str_t cell;
    CHECK(test, posting_view_wait_kit_open(&list_bench));
    for (uint32_t number = 1u; number <= LIST_DRAFTS; number++) {
        posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_DRAFT, (int64_t)number * POSTING_VIEW_WAIT_KIT_DAY);
    }
    for (uint32_t page = 0u; page < 3u; page++) {
        posting_sheets_kit_list(&list_pair, page == 0u ? NULL : after, LIST_PAGE);
        CHECK_EQ_U64(test, posting_sheets_kit_count(&list_pair, &posting_sheets_waiting_table, POSTING_SHEETS_SHAPE_WAITING), counts[page]);
        CHECK_EQ_U64(test, list_rest(&list_pair), rests[page]);
        posting_view_bench_id(after, 0x10u, page * LIST_PAGE + counts[page]);
        posting_view_bench_hex(after, sizeof after, open + 5);
        cell = posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_WAITING, counts[page] - 1u, "open");
        CHECK_EQ_MEM(test, cell.ptr, cell.len, open, 37u);
    }
}

static void gather_only_the_first(const void *raw, const posting_order_key *item, posting_page_wait_row *row, posting_view_buf *words) {
    (void)raw;
    *row = (posting_page_wait_row){.has_post_id = 1u, .channel = 1u, .title = core_str_from_cstr("Quiz night"),
                                   .channel_name = core_str_from_cstr("Main")};
    row->post_id[0] = (uint8_t)(item->slot + 1u);
    if (item->slot != 0u) posting_view_buf_cstr(words, "a row of words that no part names, longer than the row before it");
    if (item->slot == 0u) {
        posting_view_buf_part_cstr(words, POSTING_PART_REASON, " reason=", "a picture is missing");
        posting_view_buf_part_cstr(words, POSTING_PART_DO, " do=", "add a picture");
    }
    posting_view_buf_part_end(words);
}

static void fill_gathered(rows *builder, const void *subject) {
    posting_sheets_fill_waiting(builder, subject, &posting_sheets_kit_viewer);
}

static void fill_gathered_claude(rows *builder, const void *subject) {
    posting_page_fill_wait(builder, subject);
}

static void a_row_keeps_no_words_of_the_row_before(ctest_t *test) {
    static char text[POSTING_PAGE_ROW_TEXT_BYTES], channel[POSTING_COLUMNS_CHANNEL_BYTES], beginning[POSTING_COLUMNS_BEGINNING_BYTES];
    static char moment[POSTING_PAGE_MOMENT_BYTES], lang[POSTING_PAGE_LANG_BYTES];
    static posting_route_address picture;
    static posting_parts parts;
    static const posting_order_key chosen[2] = {{.kind = POSTING_VIEW_ROW_POST, .slot = 0u}, {.kind = POSTING_VIEW_ROW_POST, .slot = 1u}};
    posting_page_room room = {.row_text = text, .row_text_cap = sizeof text, .channel = channel, .channel_cap = sizeof channel,
                              .beginning = beginning, .beginning_cap = sizeof beginning, .moment = moment, .moment_cap = sizeof moment,
                              .lang = lang, .picture = &picture, .parts = &parts};
    const posting_page_wait_source source = {.chosen = chosen, .room = &room, .gather = gather_only_the_first, .chosen_count = 2u, .total = 2u};
    posting_sheets_kit_write(&list_pair, &source, fill_gathered, fill_gathered_claude);
    CHECK(test, core_str_eq(posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_WAITING, 0u, "needs"), core_str_from_cstr("A picture is missing")));
    CHECK_EQ_U64(test, posting_sheets_kit_cell(&list_pair, POSTING_SHEETS_SHAPE_WAITING, 1u, "needs").len, 0u);
}

CTEST_SUITE("posting_sheets_list",
            {"a_row_keeps_no_words_of_the_row_before", a_row_keeps_no_words_of_the_row_before},
            {"every_group_is_as_in_claude", every_group_is_as_in_claude},
            {"empty_list_has_no_bytes", empty_list_has_no_bytes},
            {"next_ones_follow", next_ones_follow})
