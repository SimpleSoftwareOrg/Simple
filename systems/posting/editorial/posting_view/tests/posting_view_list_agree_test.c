#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_a1_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"

enum { BESIDE_PAIRS = 1008 };

static posting_view_bench beside_bench;
static posting_view_scratch beside_scratch;
static posting_parts beside_parts;
static char beside_sheet[POSTING_VIEW_SHOW_MAX];
static char beside_step[512];
static char beside_needs[512];
static char beside_hash[128];
static char beside_digits[ROWS_DIGITS_BYTES];
static char beside_unread[ROWS_DIGITS_BYTES];

static posting_view_facts beside_facts(void) {
    return (posting_view_facts){
        .posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
        .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
        .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
        .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
        .week_batch = posting_view_bench_week_batch(), .order = &beside_scratch.order,
        .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
}

static bool beside_render_sheet(void) {
    posting_view_facts facts = beside_facts();
    posting_view_buf buf = {.data = beside_sheet, .cap = sizeof beside_sheet - 1u, .parts = &beside_parts};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    beside_parts = (posting_parts){0};
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    if (!posting_view_show_sheet(&facts, &beside_scratch, post_id, &buf)) return false;
    beside_sheet[buf.used] = '\0';
    return true;
}

static void beside_open_clean(ctest_t *test) {
    CHECK(test, a1_kit_open(&beside_bench));
    posting_view_show_kit_again(&beside_bench);
}

static char beside_wait_act[32];

static const char *beside_find_wait_action(ctest_t *test) {
    editorial_posting_answered wait_ans = {
        .call = {.ticket = {.conn = 7u, .person = 1u, .caller = 1u},
                 .address = {.system = 1u, .slot = 1u}},
        .action = POSTING_TOOL_WAITING, .outcome = 1u, .count = 16u};
    const char *line;
    const char *eol;
    const char *act;
    size_t len = 0u;
    beside_wait_act[0] = '\0';
    CHECK_EQ_I64(test, posting_view_bench_render(&beside_bench, &wait_ans, NULL, 0u), EVTEST_OK);
    line = strstr(beside_bench.rendered, "post 10000000000000000000000000000001 ");
    if (line == NULL) return NULL;
    eol = strchr(line, '\n');
    act = strstr(line, " action=");
    if (act == NULL || (eol != NULL && act >= eol)) return NULL;
    act += 8u;
    while (act[len] != '\0' && act[len] != ' ' && act[len] != '\n' && len + 1u < sizeof beside_wait_act) {
        beside_wait_act[len] = act[len];
        len += 1u;
    }
    beside_wait_act[len] = '\0';
    return len > 0u ? beside_wait_act : NULL;
}

static void beside_assert_denied_reason(ctest_t *test, const rows_data *data, rows_place place, bool require_reason) {
    core_str_t can = rows_data_text(data, place, core_str_from_cstr("can_approve"), beside_digits);
    core_str_t unread = rows_data_text(data, place, core_str_from_cstr("unread"), beside_unread);
    core_str_t step_col = rows_data_text(data, place, core_str_from_cstr("step"), beside_step);
    core_str_t needs_col = rows_data_text(data, place, core_str_from_cstr("needs"), beside_needs);
    bool step_against = step_col.len > 0u && beside_parts.against_yes != POSTING_STEP_FOR_YES;
    bool needs_says = needs_col.len > 0u && !core_str_eq(needs_col, core_str_from_cstr("Waits for a yes"));
    CHECK(test, core_str_eq(can, core_str_from_cstr("0")));
    if (require_reason) {
        CHECK(test, !core_str_eq(unread, core_str_from_cstr("0")) || step_against || needs_says);
    }
}

static bool beside_approve_is_ok(ctest_t *test, const rows_data *data, rows_place place) {
    core_str_t hash = rows_data_text(data, place, core_str_from_cstr("hash"), beside_hash);
    editorial_posting_answered ans = {0};
    if (hash.len != 64u) return false;
    CHECK(test, a1_kit_call_approve(hash, &ans));
    return ans.outcome == POSTING_OUTCOME_OK;
}

static bool beside_list_blocks(const char *list_act, uint8_t flags) {
    bool said_approve = (flags & POSTING_PARTS_FLAG_SAID_APPROVE) != 0u;
    if (list_act == NULL || strcmp(list_act, "approve") == 0) return false;
    return !(strcmp(list_act, "edit") == 0 && said_approve);
}

static void beside_check_list_agrees(ctest_t *test, uint32_t kind, uint32_t change) {
    const char *list_act;
    rows_data data;
    rows_place place;
    core_str_t can;
    bool ok_approve;
    a1_kit_seed_kind(&beside_bench, kind);
    if (change < VIEW_SAID_CHANGE_COUNT) view_said_kit_apply(change);
    list_act = beside_find_wait_action(test);
    CHECK(test, a1_kit_open_show(&beside_bench, &data, &place));
    CHECK(test, beside_render_sheet());
    can = rows_data_text(&data, place, core_str_from_cstr("can_approve"), beside_digits);
    ok_approve = beside_approve_is_ok(test, &data, place);
    if (ok_approve && core_str_eq(can, core_str_from_cstr("0"))) {
        beside_assert_denied_reason(test, &data, place, true);
    }
    if (beside_list_blocks(list_act, beside_parts.flags)) {
        beside_assert_denied_reason(test, &data, place, true);
    }
    if ((beside_parts.flags & (POSTING_PARTS_FLAG_ACTION_AGAINST | POSTING_PARTS_FLAG_ONLINE_AGAINST)) != 0u) {
        beside_assert_denied_reason(test, &data, place, true);
    }
}

static uint32_t beside_number_in(const char *name) {
    const char *digits = strpbrk(name, "0123456789");
    return digits == NULL ? A1_KIND_COUNT : (uint32_t)strtoul(digits, NULL, 10);
}

static void beside_check_list_case(ctest_t *test, const char *name) {
    uint32_t kind = beside_number_in(name);
    CHECK(test, kind < A1_KIND_COUNT);
    CHECK(test, kind != SHOW_KIT_UNKNOWN_ID);
    beside_open_clean(test);
    for (uint32_t change = 0u; change <= VIEW_SAID_CHANGE_COUNT; change++) beside_check_list_agrees(test, kind, change);
}

static void t_list_and_show_agree_on_every_pair(ctest_t *test) {
    CHECK_EQ_U64(test, (A1_KIND_COUNT - 1u) * (VIEW_SAID_CHANGE_COUNT + 1u), BESIDE_PAIRS);
}

static void t_list_and_show_agree_00(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_01(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_02(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_03(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_04(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_05(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_06(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_07(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_08(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_09(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_10(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_11(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_12(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_13(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_14(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_15(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_16(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_17(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_18(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_19(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_20(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_21(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_22(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_23(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_25(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_26(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_27(ctest_t *test) { beside_check_list_case(test, __func__); }
static void t_list_and_show_agree_28(ctest_t *test) { beside_check_list_case(test, __func__); }

CTEST_SUITE("posting_view_list_agree",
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
