#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

static const uint64_t s4_look_conn = 13835058055282163719u;
static posting_view_bench s4_bench;
static char s4_can_digits[ROWS_DIGITS_BYTES];
static char s4_unread_digits[ROWS_DIGITS_BYTES];
static char s4_wait_can_digits[ROWS_DIGITS_BYTES];
static char s4_digits[ROWS_DIGITS_BYTES];
static char s4_hash_buf[65];

typedef struct s4_reply {
    const unsigned char *tail;
    uint32_t tail_bytes;
} s4_reply;

static bool s4_run_tool(uint8_t action, s4_reply *out) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    editorial_posting_answered answer = {.call = {.ticket = {.conn = s4_look_conn, .person = 1u, .caller = 1u},
                                                  .address = {.system = 1u, .slot = 1u}},
                                         .action = action,
                                         .outcome = 1u,
                                         .count = 16u};
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    memcpy(answer.post_id, post_id, EDITORIAL_ID_BYTES);
    *out = (s4_reply){0};
    if (posting_view_bench_render(&s4_bench, &answer, NULL, 0u) != EVTEST_OK) return false;
    for (uint32_t idx = 0u; idx < evtest_output_count(&s4_bench.kit.bench); idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&s4_bench.kit.bench, idx, &head, &payload)) return false;
        if (head.kind != EDITORIAL_CALL_REPLY || head.len < CALL_REPLY_BYTES) continue;
        out->tail = payload + CALL_REPLY_BYTES;
        out->tail_bytes = head.len - CALL_REPLY_BYTES;
        return true;
    }
    return false;
}

static bool s4_is_valid_hash(core_str_t hash) {
    if (hash.ptr == NULL || hash.len != 64u) return false;
    for (size_t idx = 0u; idx < hash.len; idx++) {
        unsigned char byte = (unsigned char)hash.ptr[idx];
        bool ok_hex = (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f');
        if (!ok_hex) return false;
    }
    return true;
}

static void s4_check_wait_rows(ctest_t *test, core_str_t show_can, core_str_t show_unread) {
    s4_reply wait_rep;
    rows_data wait_data;
    rows_place wait_place = {0};
    bool show_blocks = core_str_eq(show_can, core_str_from_cstr("0")) &&
                       core_str_eq(show_unread, core_str_from_cstr("0"));
    CHECK(test, s4_run_tool(POSTING_TOOL_WAITING, &wait_rep));
    if (wait_rep.tail_bytes == 0u) return;
    CHECK(test, rows_data_open(&wait_data, wait_rep.tail, wait_rep.tail_bytes, &posting_columns_waiting_table));
    while (rows_data_next(&wait_data, &wait_place)) {
        core_str_t wait_can = rows_data_text(&wait_data, wait_place,
                                             core_str_from_cstr("can_approve"), s4_wait_can_digits);
        core_str_t wait_needs = rows_data_text(&wait_data, wait_place,
                                               core_str_from_cstr("needs"), s4_digits);
        if (show_blocks) CHECK(test, core_str_eq(wait_can, core_str_from_cstr("0")));
        if (core_str_eq(wait_can, core_str_from_cstr("0"))) {
            CHECK(test, !core_str_eq(wait_needs, core_str_from_cstr("Waits for a yes")));
        }
    }
}

static void s4_check_one(ctest_t *test) {
    s4_reply show_rep;
    rows_data show_data;
    rows_place show_place = {0};
    core_str_t show_can;
    core_str_t show_unread;
    core_str_t show_hash;
    CHECK(test, s4_run_tool(POSTING_TOOL_SHOW, &show_rep));
    CHECK(test, rows_data_open(&show_data, show_rep.tail, show_rep.tail_bytes, &posting_columns_show_table));
    CHECK(test, rows_data_next(&show_data, &show_place));
    show_can = rows_data_text(&show_data, show_place, core_str_from_cstr("can_approve"), s4_can_digits);
    show_unread = rows_data_text(&show_data, show_place, core_str_from_cstr("unread"), s4_unread_digits);
    show_hash = rows_data_text(&show_data, show_place, core_str_from_cstr("hash"), s4_hash_buf);
    if (core_str_eq(show_can, core_str_from_cstr("1"))) CHECK(test, s4_is_valid_hash(show_hash));
    if (core_str_eq(show_can, core_str_from_cstr("0"))) {
        core_str_t show_needs = rows_data_text(&show_data, show_place, core_str_from_cstr("needs"), s4_digits);
        CHECK(test, !core_str_eq(show_needs, core_str_from_cstr("Waits for a yes")));
    }
    s4_check_wait_rows(test, show_can, show_unread);
}

static void s4_run_group_slice(ctest_t *test, posting_view_show_kit_case which, uint32_t turn,
                               bool second_half) {
    uint32_t start = second_half ? 60u : 0u;
    uint32_t end = second_half ? 119u : 60u;
    uint32_t runs = 0u;
    uint32_t seen = 0u;
    uint32_t pair = 0u;
    CHECK(test, posting_view_show_kit_open(&s4_bench));
    for (uint32_t first = 0u; first < VIEW_SAID_CHANGE_COUNT; first++) {
        for (uint32_t second = first + 1u; second < VIEW_SAID_CHANGE_COUNT; second++) {
            pair += 1u;
            if (pair % 5u != turn) continue;
            if (seen >= start && seen < end) {
                posting_view_show_kit_again(&s4_bench);
                posting_view_show_kit_seed(which);
                view_said_kit_apply(first);
                view_said_kit_apply(second);
                s4_check_one(test);
                runs += 1u;
            }
            seen += 1u;
        }
    }
    CHECK_EQ_U64(test, runs, end - start);
}

static void s4_check_begun_show(ctest_t *test) {
    s4_reply show_rep;
    rows_data data;
    rows_place place = {0};
    core_str_t cell;
    posting_view_show_kit_again(&s4_bench);
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    view_said_kit_apply(VIEW_SAID_CHANGE_EVENT_BEGUN);
    CHECK(test, s4_run_tool(POSTING_TOOL_SHOW, &show_rep));
    CHECK(test, rows_data_open(&data, show_rep.tail, show_rep.tail_bytes, &posting_columns_show_table));
    CHECK(test, rows_data_next(&data, &place));
    cell = rows_data_text(&data, place, core_str_from_cstr("unread"), s4_digits);
    CHECK(test, core_str_eq(cell, core_str_from_cstr("0")));
    cell = rows_data_text(&data, place, core_str_from_cstr("can_approve"), s4_digits);
    CHECK(test, core_str_eq(cell, core_str_from_cstr("0")));
    cell = rows_data_text(&data, place, core_str_from_cstr("step"), s4_digits);
    CHECK(test, cell.len > 0u);
    CHECK(test, core_str_eq(cell, core_str_from_cstr("the event has begun, nothing to do")));
}

static const char s4_missing_event_words[] =
    "The event of this post cannot be read here; look at the post before you decide.";

static void t_s4_missing_event_and_begun(ctest_t *test) {
    s4_reply wait_rep;
    rows_data data;
    rows_place place = {0};
    core_str_t cell;
    CHECK(test, posting_view_show_kit_open(&s4_bench));
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_CAN_EDIT);
    posting_view_bench_content()->events[0].used = 0u;
    CHECK(test, s4_run_tool(POSTING_TOOL_WAITING, &wait_rep));
    CHECK(test, rows_data_open(&data, wait_rep.tail, wait_rep.tail_bytes, &posting_columns_waiting_table));
    CHECK(test, rows_data_next(&data, &place));
    cell = rows_data_text(&data, place, core_str_from_cstr("can_approve"), s4_digits);
    CHECK(test, core_str_eq(cell, core_str_from_cstr("0")));
    cell = rows_data_text(&data, place, core_str_from_cstr("needs"), s4_digits);
    CHECK(test, core_str_eq(cell, core_str_from_cstr(s4_missing_event_words)));
    s4_check_begun_show(test);
}

static void s4_apply_bad_utf8(void) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    entry->text_bytes = 2u;
    memcpy(posting_view_bench_posts()->texts[0], "\xff\xfe", 2u);
    held->text_bytes = 2u;
    memcpy(held->text, "\xff\xfe", 2u);
    (void)posts_post_content_hash(posting_view_bench_posts(), entry->post_id, entry->content_hash);
}

static void s4_run_all_singles_slice(ctest_t *test, uint32_t start, uint32_t end) {
    static const uint32_t kinds[25] = {
        0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u,
        13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 25u};
    uint32_t runs = 0u;
    CHECK(test, posting_view_show_kit_open(&s4_bench));
    for (uint32_t pos = start; pos < end; pos++) {
        uint32_t change = pos % 36u;
        posting_view_show_kit_again(&s4_bench);
        posting_view_show_kit_seed((posting_view_show_kit_case)kinds[pos / 36u]);
        if (change < VIEW_SAID_CHANGE_COUNT) view_said_kit_apply(change);
        s4_check_one(test);
        runs += 1u;
    }
    CHECK_EQ_U64(test, runs, end - start);
}

static void s4_run_broken_slice(ctest_t *test, uint32_t start, uint32_t end) {
    uint32_t runs = 0u;
    CHECK(test, posting_view_show_kit_open(&s4_bench));
    for (uint32_t which = start; which < end; which++) {
        if (which == SHOW_KIT_UNKNOWN_ID) continue;
        posting_view_show_kit_again(&s4_bench);
        posting_view_show_kit_seed((posting_view_show_kit_case)which);
        posting_view_bench_content()->events[0].used = 0u;
        s4_check_one(test);
        posting_view_show_kit_again(&s4_bench);
        posting_view_show_kit_seed((posting_view_show_kit_case)which);
        view_said_kit_apply(VIEW_SAID_CHANGE_CUT_FIELDS);
        s4_check_one(test);
        posting_view_show_kit_again(&s4_bench);
        posting_view_show_kit_seed((posting_view_show_kit_case)which);
        s4_apply_bad_utf8();
        s4_check_one(test);
        runs += 3u;
    }
    CHECK_EQ_U64(test, runs, (end - start - (start <= SHOW_KIT_UNKNOWN_ID && SHOW_KIT_UNKNOWN_ID < end ? 1u : 0u)) * 3u);
}

static void t_s4_all_kinds_single_00(ctest_t *test) { s4_run_all_singles_slice(test, 0u, 60u); }
static void t_s4_all_kinds_single_01(ctest_t *test) { s4_run_all_singles_slice(test, 60u, 120u); }
static void t_s4_all_kinds_single_02(ctest_t *test) { s4_run_all_singles_slice(test, 120u, 180u); }
static void t_s4_all_kinds_single_03(ctest_t *test) { s4_run_all_singles_slice(test, 180u, 240u); }
static void t_s4_all_kinds_single_04(ctest_t *test) { s4_run_all_singles_slice(test, 240u, 300u); }
static void t_s4_all_kinds_single_05(ctest_t *test) { s4_run_all_singles_slice(test, 300u, 360u); }
static void t_s4_all_kinds_single_06(ctest_t *test) { s4_run_all_singles_slice(test, 360u, 420u); }
static void t_s4_all_kinds_single_07(ctest_t *test) { s4_run_all_singles_slice(test, 420u, 480u); }
static void t_s4_all_kinds_single_08(ctest_t *test) { s4_run_all_singles_slice(test, 480u, 540u); }
static void t_s4_all_kinds_single_09(ctest_t *test) { s4_run_all_singles_slice(test, 540u, 600u); }
static void t_s4_all_kinds_single_10(ctest_t *test) { s4_run_all_singles_slice(test, 600u, 660u); }
static void t_s4_all_kinds_single_11(ctest_t *test) { s4_run_all_singles_slice(test, 660u, 720u); }
static void t_s4_all_kinds_single_12(ctest_t *test) { s4_run_all_singles_slice(test, 720u, 780u); }
static void t_s4_all_kinds_single_13(ctest_t *test) { s4_run_all_singles_slice(test, 780u, 840u); }
static void t_s4_all_kinds_single_14(ctest_t *test) { s4_run_all_singles_slice(test, 840u, 900u); }
static void t_s4_all_kinds_broken_a(ctest_t *test) { s4_run_broken_slice(test, 0u, 13u); }
static void t_s4_all_kinds_broken_b(ctest_t *test) { s4_run_broken_slice(test, 13u, SHOW_KIT_COUNT); }

static void t_s4_group_draft_a(ctest_t *test) { s4_run_group_slice(test, SHOW_KIT_DRAFT_READY, 0u, false); }
static void t_s4_group_draft_b(ctest_t *test) { s4_run_group_slice(test, SHOW_KIT_DRAFT_READY, 0u, true); }
static void t_s4_group_draft_c(ctest_t *test) { s4_run_group_slice(test, SHOW_KIT_DRAFT_READY, 1u, false); }
static void t_s4_group_draft_d(ctest_t *test) { s4_run_group_slice(test, SHOW_KIT_DRAFT_READY, 1u, true); }
static void t_s4_group_change_a(ctest_t *test) { s4_run_group_slice(test, SHOW_KIT_CHANGE_CAN_EDIT, 2u, false); }
static void t_s4_group_change_b(ctest_t *test) { s4_run_group_slice(test, SHOW_KIT_CHANGE_CAN_EDIT, 2u, true); }
static void t_s4_group_change_c(ctest_t *test) { s4_run_group_slice(test, SHOW_KIT_CHANGE_CAN_EDIT, 3u, false); }
static void t_s4_group_change_d(ctest_t *test) { s4_run_group_slice(test, SHOW_KIT_CHANGE_CAN_EDIT, 3u, true); }

CTEST_SUITE("posting_view_s4",
            {"missing_event_and_begun", t_s4_missing_event_and_begun},
            {"all_kinds_single_00", t_s4_all_kinds_single_00},
            {"all_kinds_single_01", t_s4_all_kinds_single_01},
            {"all_kinds_single_02", t_s4_all_kinds_single_02},
            {"all_kinds_single_03", t_s4_all_kinds_single_03},
            {"all_kinds_single_04", t_s4_all_kinds_single_04},
            {"all_kinds_single_05", t_s4_all_kinds_single_05},
            {"all_kinds_single_06", t_s4_all_kinds_single_06},
            {"all_kinds_single_07", t_s4_all_kinds_single_07},
            {"all_kinds_single_08", t_s4_all_kinds_single_08},
            {"all_kinds_single_09", t_s4_all_kinds_single_09},
            {"all_kinds_single_10", t_s4_all_kinds_single_10},
            {"all_kinds_single_11", t_s4_all_kinds_single_11},
            {"all_kinds_single_12", t_s4_all_kinds_single_12},
            {"all_kinds_single_13", t_s4_all_kinds_single_13},
            {"all_kinds_single_14", t_s4_all_kinds_single_14},
            {"all_kinds_broken_a", t_s4_all_kinds_broken_a},
            {"all_kinds_broken_b", t_s4_all_kinds_broken_b},
            {"group_draft_a", t_s4_group_draft_a},
            {"group_draft_b", t_s4_group_draft_b},
            {"group_draft_c", t_s4_group_draft_c},
            {"group_draft_d", t_s4_group_draft_d},
            {"group_change_a", t_s4_group_change_a},
            {"group_change_b", t_s4_group_change_b},
            {"group_change_c", t_s4_group_change_c},
            {"group_change_d", t_s4_group_change_d})
