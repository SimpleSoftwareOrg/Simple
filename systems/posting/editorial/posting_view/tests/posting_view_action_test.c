#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_a1_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_oracle.h"

enum { ACT_PAIRS = 1008 };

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
static char act_unread[ROWS_DIGITS_BYTES];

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

static char act_wait_act[32];

static const char *act_find_wait_action(ctest_t *test) {
    editorial_posting_answered wait_ans = {
        .call = {.ticket = {.conn = 7u, .person = 1u, .caller = 1u},
                 .address = {.system = 1u, .slot = 1u}},
        .action = POSTING_TOOL_WAITING, .outcome = 1u, .count = 16u};
    const char *line;
    const char *eol;
    const char *act;
    size_t len = 0u;
    act_wait_act[0] = '\0';
    CHECK_EQ_I64(test, posting_view_bench_render(&act_bench, &wait_ans, NULL, 0u), EVTEST_OK);
    line = strstr(act_bench.rendered, "post 10000000000000000000000000000001 ");
    if (line == NULL) return NULL;
    eol = strchr(line, '\n');
    act = strstr(line, " action=");
    if (act == NULL || (eol != NULL && act >= eol)) return NULL;
    act += 8u;
    while (act[len] != '\0' && act[len] != ' ' && act[len] != '\n' && len + 1u < sizeof act_wait_act) {
        act_wait_act[len] = act[len];
        len += 1u;
    }
    act_wait_act[len] = '\0';
    return len > 0u ? act_wait_act : NULL;
}

static void act_assert_denied_reason(ctest_t *test, const rows_data *data, rows_place place, bool require_reason) {
    core_str_t can = rows_data_text(data, place, core_str_from_cstr("can_approve"), act_digits);
    core_str_t unread = rows_data_text(data, place, core_str_from_cstr("unread"), act_unread);
    core_str_t step_col = rows_data_text(data, place, core_str_from_cstr("step"), act_step);
    core_str_t needs_col = rows_data_text(data, place, core_str_from_cstr("needs"), act_needs);
    bool step_against = step_col.len > 0u && act_parts.against_yes != POSTING_STEP_FOR_YES;
    bool needs_says = needs_col.len > 0u && !core_str_eq(needs_col, core_str_from_cstr("Waits for a yes"));
    CHECK(test, core_str_eq(can, core_str_from_cstr("0")));
    if (require_reason) {
        CHECK(test, !core_str_eq(unread, core_str_from_cstr("0")) || step_against || needs_says);
    }
}

static bool act_approve_is_ok(ctest_t *test, const rows_data *data, rows_place place) {
    core_str_t hash = rows_data_text(data, place, core_str_from_cstr("hash"), act_hash);
    editorial_posting_answered ans = {0};
    if (hash.len != 64u) return false;
    CHECK(test, a1_kit_call_approve(hash, &ans));
    return ans.outcome == POSTING_OUTCOME_OK;
}

static bool act_list_blocks(const char *list_act, uint8_t flags) {
    bool said_approve = (flags & POSTING_PARTS_FLAG_SAID_APPROVE) != 0u;
    if (list_act == NULL || strcmp(list_act, "approve") == 0) return false;
    return !(strcmp(list_act, "edit") == 0 && said_approve);
}

static void act_check_list_agrees(ctest_t *test, uint32_t kind, uint32_t change) {
    const char *list_act;
    rows_data data;
    rows_place place;
    core_str_t can;
    bool ok_approve;
    a1_kit_seed_kind(&act_bench, kind);
    if (change < VIEW_SAID_CHANGE_COUNT) view_said_kit_apply(change);
    list_act = act_find_wait_action(test);
    CHECK(test, a1_kit_open_show(&act_bench, &data, &place));
    CHECK(test, act_render_sheet());
    can = rows_data_text(&data, place, core_str_from_cstr("can_approve"), act_digits);
    ok_approve = act_approve_is_ok(test, &data, place);
    if (ok_approve && core_str_eq(can, core_str_from_cstr("0"))) {
        act_assert_denied_reason(test, &data, place, true);
    }
    if (act_list_blocks(list_act, act_parts.flags)) {
        act_assert_denied_reason(test, &data, place, true);
    }
    if ((act_parts.flags & (POSTING_PARTS_FLAG_ACTION_AGAINST | POSTING_PARTS_FLAG_ONLINE_AGAINST)) != 0u) {
        act_assert_denied_reason(test, &data, place, true);
    }
}

static uint32_t act_number_in(const char *name) {
    const char *digits = strpbrk(name, "0123456789");
    return digits == NULL ? A1_KIND_COUNT : (uint32_t)strtoul(digits, NULL, 10);
}

static void act_check_list_case(ctest_t *test, const char *name) {
    uint32_t kind = act_number_in(name);
    CHECK(test, kind < A1_KIND_COUNT);
    CHECK(test, kind != SHOW_KIT_UNKNOWN_ID);
    act_open_clean(test);
    for (uint32_t change = 0u; change <= VIEW_SAID_CHANGE_COUNT; change++) act_check_list_agrees(test, kind, change);
}

static void t_list_and_show_agree_on_every_pair(ctest_t *test) {
    CHECK_EQ_U64(test, (A1_KIND_COUNT - 1u) * (VIEW_SAID_CHANGE_COUNT + 1u), ACT_PAIRS);
}

static void t_list_and_show_agree_00(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_01(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_02(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_03(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_04(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_05(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_06(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_07(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_08(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_09(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_10(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_11(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_12(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_13(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_14(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_15(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_16(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_17(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_18(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_19(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_20(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_21(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_22(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_23(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_25(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_26(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_27(ctest_t *test) { act_check_list_case(test, __func__); }
static void t_list_and_show_agree_28(ctest_t *test) { act_check_list_case(test, __func__); }
CTEST_SUITE("posting_view_action",
            {"change_no_edit_refuses_yes", t_change_no_edit_refuses_yes},
            {"change_can_edit_delete_refused", t_change_can_edit_delete_refused},
            {"change_can_edit_change_refused", t_change_can_edit_change_refused},
            {"taken_down_all_four_reasons", t_taken_down_all_four_reasons},
            {"taken_down_where_simple_changes_nothing", t_taken_down_where_simple_changes_nothing},
            {"event_moved_edit_said_approve", t_event_moved_edit_said_approve},
            {"clear_marks_between_shows", t_clear_marks_between_shows},
            {"list_and_show_agree_on_every_pair", t_list_and_show_agree_on_every_pair},
            {"list_and_show_agree_00", t_list_and_show_agree_00},
            {"list_and_show_agree_01", t_list_and_show_agree_01},
            {"list_and_show_agree_02", t_list_and_show_agree_02},
            {"list_and_show_agree_03", t_list_and_show_agree_03},
            {"list_and_show_agree_04", t_list_and_show_agree_04},
            {"list_and_show_agree_05", t_list_and_show_agree_05},
            {"list_and_show_agree_06", t_list_and_show_agree_06},
            {"list_and_show_agree_07", t_list_and_show_agree_07},
            {"list_and_show_agree_08", t_list_and_show_agree_08},
            {"list_and_show_agree_09", t_list_and_show_agree_09},
            {"list_and_show_agree_10", t_list_and_show_agree_10},
            {"list_and_show_agree_11", t_list_and_show_agree_11},
            {"list_and_show_agree_12", t_list_and_show_agree_12},
            {"list_and_show_agree_13", t_list_and_show_agree_13},
            {"list_and_show_agree_14", t_list_and_show_agree_14},
            {"list_and_show_agree_15", t_list_and_show_agree_15},
            {"list_and_show_agree_16", t_list_and_show_agree_16},
            {"list_and_show_agree_17", t_list_and_show_agree_17},
            {"list_and_show_agree_18", t_list_and_show_agree_18},
            {"list_and_show_agree_19", t_list_and_show_agree_19},
            {"list_and_show_agree_20", t_list_and_show_agree_20},
            {"list_and_show_agree_21", t_list_and_show_agree_21},
            {"list_and_show_agree_22", t_list_and_show_agree_22},
            {"list_and_show_agree_23", t_list_and_show_agree_23},
            {"list_and_show_agree_25", t_list_and_show_agree_25},
            {"list_and_show_agree_26", t_list_and_show_agree_26},
            {"list_and_show_agree_27", t_list_and_show_agree_27},
            {"list_and_show_agree_28", t_list_and_show_agree_28})
