#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_a1_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_oracle.h"

static posting_view_bench act_bench;
static posting_view_scratch act_scratch;
static posting_parts act_parts;
static core_arena_t act_arena;
static view_said_row_info act_info;
static char act_sheet[POSTING_VIEW_SHOW_MAX];
static char act_step[512];
static char act_needs[512];
static char act_hash[128];
static char act_digits[ROWS_DIGITS_BYTES];

static posting_view_facts act_facts(void) {
    return (posting_view_facts){
        .posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
        .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
        .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
        .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
        .week_batch = posting_view_bench_week_batch(), .order = &act_scratch.order,
        .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
}

static bool act_render_sheet(void) {
    posting_view_facts facts = act_facts();
    posting_view_buf buf = {.data = act_sheet, .cap = sizeof act_sheet - 1u, .parts = &act_parts};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    act_parts = (posting_parts){0};
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    if (!posting_view_show_sheet(&facts, &act_scratch, post_id, &buf)) return false;
    act_sheet[buf.used] = '\0';
    return true;
}

static void act_seed_refused(uint8_t reason, bool typed) {
    posting_alert_record *rec = &posting_view_bench_alerts()->records[0];
    publications_record *pub = &posting_view_bench_pubs()->records[0];
    posting_content_pub *cpub = &posting_view_bench_content()->pubs[0];
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_CAN_EDIT);
    pub->is_number_typed = typed ? 1u : 0u;
    pub->remote_id_bytes = 2u;
    memcpy(posting_view_bench_pubs()->remote_ids[0], "42", 2u);
    cpub->remote_id_bytes = 2u;
    memcpy(cpub->remote_id, "42", 2u);
    memset(rec, 0, sizeof *rec);
    rec->active = 1u;
    rec->kind = POSTING_ALERT_PUB_ATTENTION;
    rec->channel = 1u;
    rec->reason = reason;
    memcpy(rec->subject, pub->pub_id, EDITORIAL_ID_BYTES);
    memcpy(rec->post_id, posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES);
}

static void act_open_clean(ctest_t *test) {
    CHECK(test, a1_kit_open(&act_bench));
    posting_view_show_kit_again(&act_bench);
}

static void act_check_show_approve(ctest_t *test, rows_data *data, rows_place place,
                                   const char *want_can) {
    core_str_t can = rows_data_text(data, place, core_str_from_cstr("can_approve"), act_digits);
    core_str_t hash = rows_data_text(data, place, core_str_from_cstr("hash"), act_hash);
    editorial_posting_answered ans = {0};
    CHECK(test, core_str_eq(can, core_str_from_cstr(want_can)));
    CHECK_EQ_U64(test, hash.len, 64u);
    if (hash.len == 64u) {
        CHECK(test, a1_kit_call_approve(hash, &ans));
        CHECK_EQ_U64(test, ans.outcome, POSTING_OUTCOME_OK);
    }
}

static void t_change_no_edit_refuses_yes(ctest_t *test) {
    editorial_posting_answered wait_ans = {
        .call = {.ticket = {.conn = 7u, .person = 1u, .caller = 1u},
                 .address = {.system = 1u, .slot = 1u}},
        .action = POSTING_TOOL_WAITING, .outcome = 1u, .count = 16u};
    rows_data data;
    rows_place place;
    core_str_t step;
    act_open_clean(test);
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_NO_EDIT);
    CHECK_EQ_I64(test, posting_view_bench_render(&act_bench, &wait_ans, NULL, 0u), EVTEST_OK);
    CHECK(test, strstr(act_bench.rendered, "action=withdraw") != NULL);
    CHECK(test, a1_kit_open_show(&act_bench, &data, &place));
    act_check_show_approve(test, &data, place, "0");
    step = rows_data_text(&data, place, core_str_from_cstr("step"), act_step);
    CHECK(test, step.len > 52u);
    CHECK_EQ_MEM(test, step.ptr, 52u, "this channel cannot change the post that is online; ", 52u);
}

static void t_change_can_edit_delete_refused(ctest_t *test) {
    rows_data data;
    rows_place place;
    core_str_t step;
    core_str_t needs;
    act_open_clean(test);
    act_seed_refused(POSTING_ALERT_REASON_DELETE_REFUSED, false);
    CHECK(test, act_render_sheet());
    CHECK(test, strstr(act_sheet, " action=withdraw post_id=") != NULL);
    CHECK(test, a1_kit_open_show(&act_bench, &data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("can_approve"), act_digits),
                            core_str_from_cstr("0")));
    step = rows_data_text(&data, place, core_str_from_cstr("step"), act_step);
    needs = rows_data_text(&data, place, core_str_from_cstr("needs"), act_needs);
    CHECK(test, step.len > 0u || needs.len > 0u);
}

static void t_change_can_edit_change_refused(ctest_t *test) {
    static const char want_step[] = "a new version is ready: look at it with show, then approve it";
    rows_data data;
    rows_place place;
    core_str_t step;
    act_open_clean(test);
    act_seed_refused(POSTING_ALERT_REASON_CHANGE_REFUSED, false);
    CHECK(test, a1_kit_open_show(&act_bench, &data, &place));
    step = rows_data_text(&data, place, core_str_from_cstr("step"), act_step);
    CHECK(test, core_str_eq(step, core_str_from_cstr(want_step)));
    act_check_show_approve(test, &data, place, "1");
    act_open_clean(test);
    act_seed_refused(POSTING_ALERT_REASON_CHANGE_REFUSED, true);
    CHECK(test, a1_kit_open_show(&act_bench, &data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("can_approve"), act_digits),
                            core_str_from_cstr("0")));
}

static void act_seed_taken_down(uint8_t reason) {
    publications_record *pub = &posting_view_bench_pubs()->records[0];
    pub_follow_state *follow = posting_view_bench_follow();
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_CAN_EDIT);
    follow->actions[0] = (pub_follow_action){
        .channel = 1u, .operation = EDITORIAL_FOLLOW_OP_EDIT,
        .status = PUB_FOLLOW_STATUS_NONE, .withdrawn_for = reason};
    memcpy(follow->actions[0].pub_id, pub->pub_id, EDITORIAL_ID_BYTES);
    follow->action_count = 1u;
}

static void t_taken_down_all_four_reasons(ctest_t *test) {
    static const uint8_t reasons[4] = {
        EDITORIAL_FOLLOW_ALERT_PERSON, EDITORIAL_FOLLOW_ALERT_CANCELLED,
        EDITORIAL_FOLLOW_ALERT_REMOVED, EDITORIAL_FOLLOW_ALERT_CHANGED};
    rows_data data;
    rows_place place;
    act_open_clean(test);
    for (size_t idx = 0u; idx < 4u; idx++) {
        posting_view_show_kit_again(&act_bench);
        act_seed_taken_down(reasons[idx]);
        CHECK(test, act_render_sheet());
        CHECK(test, strstr(act_sheet, "To end it, ") != NULL);
        CHECK(test, a1_kit_open_show(&act_bench, &data, &place));
        CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("can_approve"), act_digits),
                                core_str_from_cstr("0")));
    }
}

static void t_taken_down_where_simple_changes_nothing(ctest_t *test) {
    rows_data data;
    rows_place place;
    act_open_clean(test);
    posting_view_show_kit_again(&act_bench);
    act_seed_taken_down(EDITORIAL_FOLLOW_ALERT_PERSON);
    CHECK(test, act_render_sheet());
    CHECK(test, strstr(act_sheet, "after approve: Simple changes nothing online") != NULL);
    CHECK(test, strstr(act_sheet, "Or approve this new text") == NULL);
    CHECK(test, a1_kit_open_show(&act_bench, &data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("can_approve"), act_digits),
                            core_str_from_cstr("0")));
}

static bool act_notes_contain(const json_value_t *notes, const char *needle) {
    size_t count = json_len(notes);
    size_t need = strlen(needle);
    for (size_t idx = 0u; idx < count; idx++) {
        core_str_t text = {NULL, 0u};
        if (!json_get_str(json_obj_get(json_at(notes, idx), core_str_from_cstr("text")), &text)) continue;
        for (size_t pos = 0u; pos + need <= text.len; pos++) {
            if (memcmp(text.ptr + pos, needle, need) == 0) return true;
        }
    }
    return false;
}

static void act_seed_moved(posting_view_show_kit_case which) {
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    posting_content_event *event = &posting_view_bench_content()->events[0];
    posting_view_show_kit_seed(which);
    event->start_utc += 3600;
    event->end_utc += 3600;
    held->event_start_utc = event->start_utc - 3600;
}

static void act_check_moved_no_edit(ctest_t *test) {
    rows_data data;
    rows_place place;
    posting_view_show_kit_again(&act_bench);
    act_seed_moved(SHOW_KIT_CHANGE_NO_EDIT);
    CHECK(test, act_render_sheet());
    CHECK(test, strstr(act_sheet, "To correct it, approve this new text") == NULL);
    CHECK(test, a1_kit_open_show(&act_bench, &data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("can_approve"), act_digits),
                            core_str_from_cstr("0")));
}

static void t_event_moved_edit_said_approve(ctest_t *test) {
    rows_data data;
    rows_place place;
    act_open_clean(test);
    act_seed_moved(SHOW_KIT_CHANGE_CAN_EDIT);
    CHECK(test, act_render_sheet());
    CHECK(test, strstr(act_sheet, "To correct it, approve this new text") != NULL);
    CHECK(test, view_said_oracle_render(&act_bench, &act_arena, &act_info));
    CHECK(test, act_notes_contain(act_info.notes, "To correct it, approve this new text"));
    CHECK(test, posting_columns_before_yes(POSTING_COLUMNS_SHAPE_SHOW, "notes"));
    CHECK(test, a1_kit_open_show(&act_bench, &data, &place));
    act_check_show_approve(test, &data, place, "1");
    act_check_moved_no_edit(test);
}

static void t_clear_marks_between_shows(ctest_t *test) {
    posting_view_ctx ctx;
    posting_view_buf sheet;
    uint8_t deed = 0u;
    posting_lines_yes_ask ask;
    posting_lines_yes_out out;
    act_open_clean(test);
    act_seed_refused(POSTING_ALERT_REASON_DELETE_REFUSED, false);
    ctx = (posting_view_ctx){.facts = act_facts(), .scratch = &act_scratch,
                             .now_us = (int64_t)POSTING_VIEW_SHOW_KIT_NOW * 1000000};
    sheet = (posting_view_buf){.data = act_sheet, .cap = sizeof act_sheet - 1u, .parts = &act_scratch.wait_parts};
    posting_view_fill_show_sheet(&ctx, &posting_view_bench_posts()->entries[0], &sheet, &deed);
    ask = (posting_lines_yes_ask){.parts = &act_scratch.wait_parts, .can_approve = 1u, .has_step = 1u};
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 0u);
    posting_view_show_kit_again(&act_bench);
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    ctx.facts = act_facts();
    sheet = (posting_view_buf){.data = act_sheet, .cap = sizeof act_sheet - 1u, .parts = &act_scratch.wait_parts};
    posting_view_fill_show_sheet(&ctx, &posting_view_bench_posts()->entries[0], &sheet, &deed);
    ask = (posting_lines_yes_ask){.parts = &act_scratch.wait_parts, .can_approve = 1u};
    out = posting_lines_decide_yes(&ask);
    CHECK_EQ_U64(test, out.can_approve, 1u);
}

CTEST_SUITE("posting_view_action",
            {"change_no_edit_refuses_yes", t_change_no_edit_refuses_yes},
            {"change_can_edit_delete_refused", t_change_can_edit_delete_refused},
            {"change_can_edit_change_refused", t_change_can_edit_change_refused},
            {"taken_down_all_four_reasons", t_taken_down_all_four_reasons},
            {"taken_down_where_simple_changes_nothing", t_taken_down_where_simple_changes_nothing},
            {"event_moved_edit_said_approve", t_event_moved_edit_said_approve},
            {"clear_marks_between_shows", t_clear_marks_between_shows})
