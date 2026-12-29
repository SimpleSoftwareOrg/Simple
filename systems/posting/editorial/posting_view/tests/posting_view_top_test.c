#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum { TOP_PAGE = 5, TOP_BIG = 40, TOP_MAX_LEFT = POSTING_CONTENT_POSTS_CAP, TOP_COUNTS = 6 };

static posting_view_bench top_bench;
static posting_view_scratch top_scratch;
static unsigned char top_place[ROWS_TAIL_MAX];
static unsigned char top_seen[POSTING_CONTENT_POSTS_CAP];
static char top_digits[ROWS_DIGITS_BYTES];
static char top_first_bytes[ROWS_TAIL_MAX];

static posting_view_facts top_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                .messages = posting_view_bench_state(), .now_utc = POSTING_VIEW_WAIT_KIT_NOW};
}

static posting_sheets_viewer top_viewer(const posting_view_facts *facts) {
    return (posting_sheets_viewer){.names = facts->drafting,
                                   .goes = {.content = facts->content,
                                            .held = {.alerts = facts->alerts, .follow = facts->follow,
                                                     .channels = facts->pubs->channels, .now_utc = facts->now_utc}}};
}

static void top_seed_left(uint32_t number) {
    posting_content_state *content = posting_view_bench_content();
    const uint32_t slot = number - 1u;
    content->posts[slot] = (posting_content_post){.used = 1u, .channel = 1u, .state = EDITORIAL_POST_WITHDRAWN_STATE};
    posting_view_bench_id(content->posts[slot].post_id, 0x10u, number);
    content->pubs[slot] = (posting_content_pub){.used = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
                                                .revision = 1u, .deletion = POSTING_BOOK_DELETION_NOT_POSSIBLE};
    posting_view_bench_id(content->pubs[slot].post_id, 0x10u, number);
    posting_view_bench_id(content->pubs[slot].pub_id, 0x30u, number);
}

static uint32_t top_hex_num(core_str_t hex) {
    uint8_t raw[EDITORIAL_ID_BYTES] = {0};
    if (hex.len != EDITORIAL_ID_BYTES * 2u) return 0u;
    for (uint32_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        uint32_t high = (uint32_t)(hex.ptr[idx * 2u] >= 'a' ? hex.ptr[idx * 2u] - 'a' + 10 : hex.ptr[idx * 2u] - '0');
        uint32_t low = (uint32_t)(hex.ptr[idx * 2u + 1u] >= 'a' ? hex.ptr[idx * 2u + 1u] - 'a' + 10 : hex.ptr[idx * 2u + 1u] - '0');
        raw[idx] = (uint8_t)(((high << 4u) | low) & 0xFFu);
    }
    return ((uint32_t)raw[12] << 24u) | ((uint32_t)raw[13] << 16u) | ((uint32_t)raw[14] << 8u) | (uint32_t)raw[15];
}

static bool top_contains(const unsigned char *bytes, uint32_t len, const char *needle) {
    const size_t nlen = strlen(needle);
    if (nlen == 0u || len < nlen) return false;
    for (size_t pos = 0u; pos + nlen <= len; pos++) {
        if (memcmp(bytes + pos, needle, nlen) == 0) return true;
    }
    return false;
}

static bool top_page_run(const posting_view_facts *facts, core_str_t after, uint32_t rows_want, posting_sheets_page *page) {
    const posting_view_sheet_ask ask = {.facts = facts, .scratch = &top_scratch, .item = after, .rows = rows_want};
    page->place = top_place;
    page->capacity = sizeof top_place;
    return posting_view_collect_list(&ask, page);
}

static uint32_t top_read_page(ctest_t *test, const posting_sheets_page *page, uint32_t expected_total,
                              char after_buf[EDITORIAL_ID_BYTES * 2 + 1]) {
    rows_data data;
    rows_place place = {0};
    uint32_t on_page = 0u;
    CHECK(test, rows_data_open(&data, page->place, page->bytes, &posting_sheets_waiting_table));
    while (rows_data_next(&data, &place)) {
        core_str_t id_str = rows_data_text(&data, place, core_str_from_cstr("id"), top_digits);
        uint32_t num = top_hex_num(id_str);
        CHECK(test, num >= 1u && num <= expected_total && top_seen[num - 1u] == 0u);
        if (num >= 1u && num <= expected_total) top_seen[num - 1u] = 1u;
        memcpy(after_buf, id_str.ptr, id_str.len);
        on_page += 1u;
    }
    return on_page;
}

__attribute__((noinline)) static uint32_t top_walk_all(ctest_t *test, uint32_t expected_total, uint32_t rows_want) {
    static posting_view_facts facts;
    facts = top_facts();
    const posting_sheets_viewer viewer = top_viewer(&facts);
    char after_buf[EDITORIAL_ID_BYTES * 2 + 1] = {0};
    core_str_t after = {0};
    uint32_t collected = 0u;
    memset(top_seen, 0, sizeof top_seen);
    for (uint32_t turn = 0u; turn <= expected_total + 1u; turn++) {
        posting_sheets_page page = {.viewer = &viewer};
        static rows_data data;
        uint64_t rest;
        CHECK(test, top_page_run(&facts, after, rows_want, &page));
        if (page.bytes == 0u) break;
        collected += top_read_page(test, &page, expected_total, after_buf);
        after = (core_str_t){after_buf, EDITORIAL_ID_BYTES * 2u};
        CHECK(test, rows_data_open(&data, page.place, page.bytes, &posting_sheets_waiting_table));
        rest = rows_data_rest(&data, (rows_place){0u, data.bytes}, POSTING_SHEETS_SHAPE_WAITING);
        CHECK_EQ_U64(test, rest, expected_total - collected);
        if (rest == 0u) break;
    }
    return collected;
}

__attribute__((noinline)) static void left_counts_reach(ctest_t *test, uint32_t want) {
    uint32_t got;
    CHECK(test, posting_view_wait_kit_open(&top_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    for (uint32_t num = 1u; num <= want; num++) top_seed_left(num);
    got = top_walk_all(test, want, TOP_PAGE);
    CHECK_EQ_U64(test, got, want);
    for (uint32_t num = 0u; num < want; num++) CHECK_EQ_U64(test, top_seen[num], 1u);
}

static void left_counts_all_reachable_no_doubles(ctest_t *test) {
    static const uint32_t counts[TOP_COUNTS] = {0u, 1u, 5u, 6u, 8u, TOP_MAX_LEFT};
    for (uint32_t idx = 0u; idx < TOP_COUNTS; idx++) left_counts_reach(test, counts[idx]);
}

static void top_seed_pub_row(uint32_t number, uint8_t state, uint8_t reason, int64_t day_off) {
    publications_record *rec;
    posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_SCHEDULED_STATE, day_off);
    posting_view_wait_kit_pub(number, 1u, state, reason);
    rec = &posting_view_bench_pubs()->records[posting_view_bench_pubs()->count - 1u];
    posting_view_bench_id(rec->post_id, 0x10u, number);
}

static core_str_t top_state_at(ctest_t *test, const posting_sheets_page *page, uint32_t want_row) {
    rows_data data;
    rows_place place = {0};
    CHECK(test, rows_data_open(&data, page->place, page->bytes, &posting_sheets_waiting_table));
    for (uint32_t idx = 0u; idx <= want_row; idx++) CHECK(test, rows_data_next(&data, &place));
    return rows_data_text(&data, place, core_str_from_cstr("state"), top_digits);
}

static void not_sure_and_needs_help_stand_before_all(ctest_t *test) {
    posting_view_facts facts;
    posting_sheets_viewer viewer;
    posting_sheets_page page;
    CHECK(test, posting_view_wait_kit_open(&top_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    for (uint32_t num = 1u; num <= 6u; num++) top_seed_left(num);
    for (uint32_t num = 7u; num <= 10u; num++) {
        posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_DRAFT, (int64_t)(num - 6u) * POSTING_VIEW_WAIT_KIT_DAY);
    }
    top_seed_pub_row(11u, EDITORIAL_PUB_UNKNOWN_STATE, 0u, 30 * POSTING_VIEW_WAIT_KIT_DAY);
    top_seed_pub_row(12u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_CHALLENGE, 20 * POSTING_VIEW_WAIT_KIT_DAY);
    facts = top_facts();
    viewer = top_viewer(&facts);
    page = (posting_sheets_page){.viewer = &viewer};
    CHECK(test, top_page_run(&facts, (core_str_t){0}, TOP_PAGE, &page));
    CHECK_EQ_STR(test, top_state_at(test, &page, 0u).ptr ? "needs_help" : "", "needs_help");
    CHECK(test, core_str_eq(top_state_at(test, &page, 0u), core_str_from_cstr("needs_help")));
    CHECK(test, core_str_eq(top_state_at(test, &page, 1u), core_str_from_cstr("not_sure")));
    CHECK(test, core_str_eq(top_state_at(test, &page, 2u), core_str_from_cstr("still_online")));
}

static void top_seed_book(uint32_t number, const posting_content_pub *message) {
    posting_content_state *content = posting_view_bench_content();
    const uint32_t slot = number - 1u;
    content->posts[slot] = (posting_content_post){.used = 1u, .channel = 1u, .state = EDITORIAL_POST_DRAFT, .revision = 2u};
    posting_view_bench_id(content->posts[slot].post_id, 0x10u, number);
    content->pubs[slot] = *message;
    posting_view_bench_id(content->pubs[slot].post_id, 0x10u, number);
    posting_view_bench_id(content->pubs[slot].pub_id, 0x30u, number);
}

static void a_draft_that_reads_not_sure_stands_on_top(ctest_t *test) {
    static const posting_content_pub lost = {.used = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE, .revision = 1u,
                                             .deletion = POSTING_BOOK_DELETION_LOST};
    posting_view_facts facts;
    posting_sheets_viewer viewer;
    posting_sheets_page page;
    CHECK(test, posting_view_wait_kit_open(&top_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    for (uint32_t num = 1u; num <= 7u; num++) posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_DRAFT, (int64_t)num * POSTING_VIEW_WAIT_KIT_DAY);
    top_seed_left(20u);
    top_seed_book(7u, &lost);
    facts = top_facts();
    viewer = top_viewer(&facts);
    page = (posting_sheets_page){.viewer = &viewer};
    CHECK(test, top_page_run(&facts, (core_str_t){0}, TOP_PAGE, &page));
    CHECK(test, core_str_eq(top_state_at(test, &page, 0u), core_str_from_cstr("not_sure")));
    CHECK(test, core_str_eq(top_state_at(test, &page, 1u), core_str_from_cstr("still_online")));
    CHECK(test, core_str_eq(top_state_at(test, &page, 2u), core_str_from_cstr("needs_a_yes")));
}

static void a_row_that_reads_sending_is_not_lifted(ctest_t *test) {
    static const posting_content_pub sends = {.used = 1u, .channel = 1u, .state = EDITORIAL_PUB_DUE_STATE, .revision = 1u,
                                              .due_utc = 1000, .sent = {.is_under_way = 1u}};
    posting_view_facts facts;
    posting_sheets_viewer viewer;
    posting_sheets_page page;
    CHECK(test, posting_view_wait_kit_open(&top_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    top_seed_pub_row(2u, EDITORIAL_PUB_UNKNOWN_STATE, 0u, 30 * POSTING_VIEW_WAIT_KIT_DAY);
    top_seed_book(2u, &sends);
    facts = top_facts();
    viewer = top_viewer(&facts);
    page = (posting_sheets_page){.viewer = &viewer};
    CHECK(test, top_page_run(&facts, (core_str_t){0}, TOP_PAGE, &page));
    CHECK(test, core_str_eq(top_state_at(test, &page, 0u), core_str_from_cstr("needs_a_yes")));
    CHECK(test, core_str_eq(top_state_at(test, &page, 1u), core_str_from_cstr("being_sent")));
}

static void two_looks_leave_the_same_bytes(ctest_t *test) {
    posting_view_facts facts;
    posting_sheets_viewer viewer;
    posting_sheets_page page;
    uint32_t first_len;
    CHECK(test, posting_view_wait_kit_open(&top_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    for (uint32_t num = 1u; num <= 8u; num++) top_seed_left(num);
    top_seed_pub_row(9u, EDITORIAL_PUB_UNKNOWN_STATE, 0u, 30 * POSTING_VIEW_WAIT_KIT_DAY);
    facts = top_facts();
    viewer = top_viewer(&facts);
    page = (posting_sheets_page){.viewer = &viewer};
    CHECK(test, top_page_run(&facts, (core_str_t){0}, TOP_PAGE, &page));
    first_len = page.bytes;
    CHECK(test, first_len > 0u);
    memcpy(top_first_bytes, page.place, first_len);
    CHECK(test, top_page_run(&facts, (core_str_t){0}, TOP_PAGE, &page));
    CHECK_EQ_MEM(test, page.place, page.bytes, top_first_bytes, first_len);
}

static void claude_waiting_order_is_unchanged(ctest_t *test) {
    editorial_posting_answered answer = {.call = {.ticket = {.conn = 13835058055282163719u, .person = 1u, .caller = 1u},
                                                  .address = {.system = 1u, .slot = 1u}},
                                         .action = POSTING_TOOL_WAITING, .outcome = 1u};
    ev_head head;
    const unsigned char *payload = NULL;
    rows_data data;
    rows_place place = {0};
    core_str_t state;
    CHECK(test, posting_view_wait_kit_open(&top_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, 1 * POSTING_VIEW_WAIT_KIT_DAY);
    top_seed_pub_row(2u, EDITORIAL_PUB_UNKNOWN_STATE, 0u, 30 * POSTING_VIEW_WAIT_KIT_DAY);
    CHECK_EQ_U64(test, posting_view_bench_render(&top_bench, &answer, NULL, 0u), EVTEST_OK);
    CHECK(test, evtest_output(&top_bench.kit.bench, 0u, &head, &payload));
    CHECK(test, rows_data_open(&data, payload + CALL_REPLY_BYTES, head.len - CALL_REPLY_BYTES, &posting_columns_waiting_table));
    CHECK(test, rows_data_next(&data, &place));
    state = rows_data_text(&data, place, core_str_from_cstr("state"), top_digits);
    CHECK(test, core_str_eq(state, core_str_from_cstr("needs_a_yes")));
}

static void hostile_max_left_and_same_post_pubs(ctest_t *test) {
    posting_view_facts facts;
    posting_sheets_viewer viewer;
    posting_sheets_page page;
    rows_data data;
    CHECK(test, posting_view_wait_kit_open(&top_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    for (uint32_t num = 1u; num <= TOP_MAX_LEFT; num++) top_seed_left(num);
    for (uint32_t num = 1u; num <= 200u; num++) {
        publications_record *rec;
        posting_view_wait_kit_pub(num, 1u, EDITORIAL_PUB_FAILED_STATE, 0u);
        rec = &posting_view_bench_pubs()->records[posting_view_bench_pubs()->count - 1u];
        posting_view_bench_id(rec->post_id, 0x10u, 1u);
    }
    facts = top_facts();
    viewer = top_viewer(&facts);
    page = (posting_sheets_page){.viewer = &viewer};
    CHECK(test, top_page_run(&facts, (core_str_t){0}, TOP_BIG, &page));
    CHECK(test, rows_data_open(&data, page.place, page.bytes, &posting_sheets_waiting_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){0u, data.bytes}, POSTING_SHEETS_SHAPE_WAITING), TOP_MAX_LEFT - TOP_BIG);
}

static void unwanted_online_warns_until_gone(ctest_t *test) {
    posting_content_state *content;
    posting_view_facts facts;
    posting_sheets_viewer viewer;
    posting_sheets_page page;
    CHECK(test, posting_view_wait_kit_open(&top_bench));
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY);
    content = posting_view_bench_content();
    content->posts[0] = (posting_content_post){.used = 1u, .channel = 1u, .state = EDITORIAL_POST_DRAFT, .revision = 2u};
    posting_view_bench_id(content->posts[0].post_id, 0x10u, 1u);
    content->pubs[0] = (posting_content_pub){.used = 1u, .channel = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
                                             .revision = 1u, .deletion = POSTING_BOOK_DELETION_NOT_POSSIBLE};
    posting_view_bench_id(content->pubs[0].post_id, 0x10u, 1u);
    posting_view_bench_id(content->pubs[0].pub_id, 0x30u, 1u);
    facts = top_facts();
    viewer = top_viewer(&facts);
    page = (posting_sheets_page){.viewer = &viewer};
    CHECK(test, top_page_run(&facts, (core_str_t){0}, TOP_PAGE, &page));
    CHECK(test, top_contains(page.place, page.bytes, "Somebody has to delete it"));
    content->pubs[0].is_closed = 1u;
    CHECK(test, top_page_run(&facts, (core_str_t){0}, TOP_PAGE, &page));
    CHECK(test, !top_contains(page.place, page.bytes, "Somebody has to delete it"));
}

CTEST_SUITE("posting_view_top",
            {"left_counts_all_reachable_no_doubles", left_counts_all_reachable_no_doubles},
            {"not_sure_and_needs_help_stand_before_all", not_sure_and_needs_help_stand_before_all},
            {"a_draft_that_reads_not_sure_stands_on_top", a_draft_that_reads_not_sure_stands_on_top},
            {"a_row_that_reads_sending_is_not_lifted", a_row_that_reads_sending_is_not_lifted},
            {"two_looks_leave_the_same_bytes", two_looks_leave_the_same_bytes},
            {"claude_waiting_order_is_unchanged", claude_waiting_order_is_unchanged},
            {"hostile_max_left_and_same_post_pubs", hostile_max_left_and_same_post_pubs},
            {"unwanted_online_warns_until_gone", unwanted_online_warns_until_gone})
