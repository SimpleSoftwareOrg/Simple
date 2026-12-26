#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

static const uint64_t draft_words_look_conn = 13835058055282163719u;
static const uint64_t draft_words_text_conn = 7u;

static posting_view_bench draft_words_bench;
static char draft_words_cell_buf[512];

static bool draft_words_run_tool(uint64_t conn, uint8_t action, const unsigned char **tail,
                                 uint32_t *tail_bytes) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    editorial_posting_answered answer = {
        .call = {.ticket = {.conn = conn, .person = 1u, .caller = 1u},
                 .address = {.system = 1u, .slot = 1u}},
        .action = action, .outcome = 1u, .count = 16u};
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    memcpy(answer.post_id, post_id, EDITORIAL_ID_BYTES);
    *tail = NULL;
    *tail_bytes = 0u;
    if (posting_view_bench_render(&draft_words_bench, &answer, NULL, 0u) != EVTEST_OK) return false;
    for (uint32_t idx = 0u; idx < evtest_output_count(&draft_words_bench.kit.bench); idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&draft_words_bench.kit.bench, idx, &head, &payload)) return false;
        if (head.kind != EDITORIAL_CALL_REPLY || head.len < CALL_REPLY_BYTES) continue;
        *tail = payload + CALL_REPLY_BYTES;
        *tail_bytes = head.len - CALL_REPLY_BYTES;
        return true;
    }
    return false;
}

static const char draft_words_want_wait[] =
    "waiting: 1\n"
    "post 10000000000000000000000000000001 rev=1 ch=1 state=draft ts=1800000000 action=approve"
    " proposed=2027-01-24 09:00 channel=news date=2027-01-25 08:00 title=Autumn Night\n";

static const char draft_words_want_show[] =
    "post: 10000000000000000000000000000001\n"
    "event: 20000000000000000000000000000001\n"
    "channel: 1\n"
    "lang: en\n"
    "revision: 1\n"
    "state: draft\n"
    "proposed: Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled\n"
    "after approve: it still has to be scheduled\n"
    "content_hash: 165a4c382696aab66520007fd392b4b34f036a5e54c1e3d16238d9e76a510000\n"
    "button: https://venue.example.test/autumn-night/\n"
    "place: goes to the channel's main place, no place is set for brand 1 (chat ending in 7890), as a feed post\n"
    "starts: Monday, 25 January 2027 at 08:00\n"
    "ends: Monday, 25 January 2027 at 10:00\n"
    "title: Autumn Night\n"
    "date: 2027-01-25 08:00\n"
    "channel_name: news\n"
    "text_blob: 1475d62f6bc85b18f871085fc02281b430316463eeedb9857cd77f67c7af6b47 bytes=19\n"
    "images: poster,story\n"
    "image: poster https://cdn.example.test/img/poster.jpg\n"
    "image: story https://cdn.example.test/img/story.jpg\n"
    "cut: none\n"
    "publications: none\n"
    "text:\n"
    "Come hear the band.";

static void draft_words_check_waiting(ctest_t *test) {
    const unsigned char *tail = NULL;
    uint32_t tail_bytes = 0u;
    rows_data data;
    rows_place place = {0};
    core_str_t cell;
    CHECK(test, draft_words_run_tool(draft_words_text_conn, POSTING_TOOL_WAITING, &tail, &tail_bytes));
    CHECK_EQ_STR(test, draft_words_bench.rendered, draft_words_want_wait);
    CHECK(test, strstr(draft_words_bench.rendered, "Needs a look") == NULL);
    CHECK(test, draft_words_run_tool(draft_words_look_conn, POSTING_TOOL_WAITING, &tail, &tail_bytes));
    CHECK(test, rows_data_open(&data, tail, tail_bytes, &posting_columns_waiting_table));
    CHECK(test, rows_data_next(&data, &place));
    cell = rows_data_text(&data, place, core_str_from_cstr("needs"), draft_words_cell_buf);
    CHECK(test, core_str_eq(cell, core_str_from_cstr("Needs a look")));
    cell = rows_data_text(&data, place, core_str_from_cstr("can_approve"), draft_words_cell_buf);
    CHECK(test, cell.ptr == NULL);
}

static void draft_words_check_show(ctest_t *test) {
    const unsigned char *tail = NULL;
    uint32_t tail_bytes = 0u;
    rows_data data;
    rows_place place = {0};
    core_str_t cell;
    CHECK(test, draft_words_run_tool(draft_words_text_conn, POSTING_TOOL_SHOW, &tail, &tail_bytes));
    CHECK_EQ_STR(test, draft_words_bench.rendered, draft_words_want_show);
    CHECK(test, draft_words_run_tool(draft_words_look_conn, POSTING_TOOL_SHOW, &tail, &tail_bytes));
    CHECK(test, rows_data_open(&data, tail, tail_bytes, &posting_columns_show_table));
    CHECK(test, rows_data_next(&data, &place));
    cell = rows_data_text(&data, place, core_str_from_cstr("can_approve"), draft_words_cell_buf);
    CHECK(test, core_str_eq(cell, core_str_from_cstr("1")));
    cell = rows_data_text(&data, place, core_str_from_cstr("needs"), draft_words_cell_buf);
    CHECK(test, cell.ptr == NULL);
}

static void t_draft_waiting_and_show_words(ctest_t *test) {
    CHECK(test, posting_view_show_kit_open(&draft_words_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    draft_words_check_waiting(test);
    draft_words_check_show(test);
}

CTEST_SUITE("posting_view_draft_words",
            {"draft_waiting_and_show_words", t_draft_waiting_and_show_words})
