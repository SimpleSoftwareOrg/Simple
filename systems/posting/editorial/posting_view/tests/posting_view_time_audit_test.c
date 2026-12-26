#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/pageblocks.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

static const uint64_t audit_time_look_conn = 13835058055282163719u;
static posting_view_bench audit_time_bench;
static char audit_time_digits[ROWS_DIGITS_BYTES];
static char audit_time_text[8192];

typedef struct audit_time_spec {
    int64_t start_utc;
    int64_t end_utc;
    const char *want_starts;
    const char *want_ends;
    const char *want_day;
    const char *want_sheet_start;
    const char *want_sheet_end;
} audit_time_spec;

static void audit_time_set_zone(void) {
    rules_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 10800,
                           .dst_start = {.month = 3u, .hour_utc = 1u},
                           .dst_end = {.month = 10u, .hour_utc = 1u}};
    posting_content_state *content = posting_view_bench_content();
    (void)rules_apply_zone(posting_view_bench_rules(), &zone);
    content->has_zone = 1u;
    content->zone = (editorial_rule_zone_set){
        .std_offset_s = 7200, .dst_offset_s = 10800,
        .dst_start_month = 3u, .dst_start_hour_utc = 1u,
        .dst_end_month = 10u, .dst_end_hour_utc = 1u};
}

static bool audit_time_run_show(uint64_t conn, const unsigned char **tail, uint32_t *tail_bytes) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    editorial_posting_answered answer = {.call = {.ticket = {.conn = conn, .person = 1u, .caller = 1u},
                                                  .address = {.system = 1u, .slot = 1u}},
                                         .action = POSTING_TOOL_SHOW,
                                         .outcome = 1u};
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    memcpy(answer.post_id, post_id, EDITORIAL_ID_BYTES);
    if (posting_view_bench_render(&audit_time_bench, &answer, NULL, 0u) != EVTEST_OK) return false;
    for (uint32_t idx = 0u; idx < evtest_output_count(&audit_time_bench.kit.bench); idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&audit_time_bench.kit.bench, idx, &head, &payload)) return false;
        if (head.kind != EDITORIAL_CALL_REPLY || head.len < CALL_REPLY_BYTES) continue;
        *tail = payload + CALL_REPLY_BYTES;
        *tail_bytes = head.len - CALL_REPLY_BYTES;
        return true;
    }
    return false;
}

static void audit_time_expect_cell(ctest_t *test, const rows_data *data, const char *name, const char *want) {
    rows_place place = {0};
    core_str_t got;
    CHECK(test, rows_data_next(data, &place));
    got = rows_data_text(data, place, core_str_from_cstr(name), audit_time_digits);
    if (want == NULL) {
        CHECK(test, got.ptr == NULL);
        return;
    }
    CHECK_EQ_U64(test, got.len, strlen(want));
    if (got.ptr != NULL) CHECK_EQ_MEM(test, got.ptr, got.len, want, strlen(want));
}

static void audit_time_check_one(ctest_t *test, const audit_time_spec *spec) {
    const unsigned char *tail = NULL;
    uint32_t tail_bytes = 0u;
    rows_data data;
    posting_content_event *event = &posting_view_bench_content()->events[0];
    posting_view_show_kit_again(&audit_time_bench);
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    audit_time_set_zone();
    event->start_utc = spec->start_utc;
    event->end_utc = spec->end_utc;
    posting_view_bench_posts()->entries[0].event_start_utc = spec->start_utc;
    posting_view_bench_content()->posts[0].event_start_utc = spec->start_utc;
    CHECK(test, audit_time_run_show(audit_time_look_conn, &tail, &tail_bytes));
    CHECK(test, rows_data_open(&data, tail, tail_bytes, &posting_columns_show_table));
    audit_time_expect_cell(test, &data, "starts", spec->want_starts);
    audit_time_expect_cell(test, &data, "ends", spec->want_ends);
    audit_time_expect_cell(test, &data, "day", spec->want_day);
    CHECK(test, audit_time_run_show(7u, &tail, &tail_bytes));
    CHECK(test, strstr(audit_time_bench.rendered, spec->want_sheet_start) != NULL);
    if (spec->want_sheet_end != NULL) {
        CHECK(test, strstr(audit_time_bench.rendered, spec->want_sheet_end) != NULL);
    } else {
        CHECK(test, strstr(audit_time_bench.rendered, "ends: ") == NULL);
    }
}

static const audit_time_spec audit_time_cases[] = {
    {.start_utc = 1800864000, .end_utc = 1800871200,
     .want_starts = "1800864000", .want_ends = "1800871200", .want_day = "20843",
     .want_sheet_start = "starts: Monday, 25 January 2027 at 10:00",
     .want_sheet_end = "ends: Monday, 25 January 2027 at 12:00"},
    {.start_utc = 1815687000, .end_utc = 1815694200,
     .want_starts = "1815687000", .want_ends = "1815694200", .want_day = "21015",
     .want_sheet_start = "starts: Friday, 16 July 2027 at 00:30",
     .want_sheet_end = "ends: Friday, 16 July 2027 at 02:30"},
    {.start_utc = 1806190200, .end_utc = 1806197400,
     .want_starts = "1806190200", .want_ends = "1806197400", .want_day = "20905",
     .want_sheet_start = "starts: Sunday, 28 March 2027 at 01:30",
     .want_sheet_end = "ends: Sunday, 28 March 2027 at 04:30"},
    {.start_utc = 1824939000, .end_utc = 1824946200,
     .want_starts = "1824939000", .want_ends = "1824946200", .want_day = "21122",
     .want_sheet_start = "starts: Sunday, 31 October 2027 at 02:30",
     .want_sheet_end = "ends: Sunday, 31 October 2027 at 03:30"},
    {.start_utc = 1800864000, .end_utc = 0,
     .want_starts = "1800864000", .want_ends = NULL, .want_day = "20843",
     .want_sheet_start = "starts: Monday, 25 January 2027 at 10:00",
     .want_sheet_end = "ends: Thursday, 1 January 1970 at 02:00"},
};

static void t_a2_times_beside_text(ctest_t *test) {
    CHECK(test, posting_view_show_kit_open(&audit_time_bench));
    for (size_t idx = 0u; idx < sizeof audit_time_cases / sizeof audit_time_cases[0]; idx++) {
        audit_time_check_one(test, &audit_time_cases[idx]);
    }
}

static void t_s1_text_limit_and_whole_bytes(ctest_t *test) {
    const unsigned char *tail = NULL;
    uint32_t tail_bytes = 0u;
    CHECK(test, posting_view_show_kit_open(&audit_time_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    CHECK_EQ_U64(test, POSTING_PAGE_PRICES_MAX, 3232u);
    CHECK(test, POSTING_PAGE_PRICES_MAX <= PAGEBLOCKS_WHOLE_BYTES);
    CHECK_EQ_U64(test, PAGEBLOCKS_WHOLE_BYTES, 8192u);
    CHECK_EQ_U64(test, CALENDAR_TICKET_NAME_BG_MAX, 128u);
    memset(audit_time_text, 'a', 8192u);
    posting_view_bench_posts()->entries[0].text_bytes = 8192u;
    memcpy(posting_view_bench_posts()->texts[0], audit_time_text, 8192u);
    CHECK(test, audit_time_run_show(7u, &tail, &tail_bytes));
    CHECK_EQ_U64(test, tail_bytes, 9221u);
    CHECK(test, strstr(audit_time_bench.rendered, "text_blob: ") != NULL);
}

static char audit_time_prices[4096];

static void audit_seed_cyrillic_tickets(void) {
    drafting_event *draft = &posting_view_bench_drafting()->events[0];
    posting_view_bench_id(draft->event_id, 0x20u, POSTING_VIEW_SHOW_KIT_EVENT);
    draft->used = 1u;
    draft->has_core = 1u;
    draft->has_tickets = 1u;
    draft->tickets_count = 16u;
    for (uint32_t idx = 0u; idx < 16u; idx++) {
        calendar_ticket_row *ticket = &draft->tickets[idx];
        memset(ticket, 0, sizeof *ticket);
        ticket->price = 1500;
        ticket->per_couple = 1u;
        ticket->bg_len = 128u;
        for (size_t pos = 0u; pos < 128u; pos += 2u) {
            ticket->name_bg[pos] = (char)0xD0;
            ticket->name_bg[pos + 1u] = (char)0x91;
        }
    }
}

static void t_s1_sixteen_cyrillic_tickets_bench(ctest_t *test) {
    const unsigned char *tail = NULL;
    uint32_t tail_bytes = 0u;
    rows_data data;
    rows_place place = {0};
    core_str_t prices;
    CHECK(test, posting_view_show_kit_open(&audit_time_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    audit_seed_cyrillic_tickets();
    CHECK(test, audit_time_run_show(audit_time_look_conn, &tail, &tail_bytes));
    CHECK(test, rows_data_open(&data, tail, tail_bytes, &posting_columns_show_table));
    CHECK(test, rows_data_next(&data, &place));
    prices = rows_data_text(&data, place, core_str_from_cstr("prices"), audit_time_prices);
    CHECK_EQ_U64(test, prices.len, 2367u);
    audit_time_expect_cell(test, &data, "unread", "0");
    audit_time_expect_cell(test, &data, "can_approve", "1");
}

CTEST_SUITE("posting_view_time_audit",
            {"a2_times_beside_text", t_a2_times_beside_text},
            {"s1_text_limit_and_whole_bytes", t_s1_text_limit_and_whole_bytes},
            {"s1_sixteen_cyrillic_tickets_bench", t_s1_sixteen_cyrillic_tickets_bench})
