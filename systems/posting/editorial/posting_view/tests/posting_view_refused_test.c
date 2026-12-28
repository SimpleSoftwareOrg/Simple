#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_a1_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"

_Static_assert(A1_KIND_COUNT == 29, "every kind has its case below");

static const char pvref_refuses[] = "after approve: nothing, `approve` refuses";
static const char pvref_deny_do[] =
    " do=look at it with show; `approve` refuses this post now, and show says why";
static posting_view_bench pvref_bench;
static char pvref_digits[ROWS_DIGITS_BYTES];
static char pvref_hash[65];
static char pvref_action[64];
static char pvref_show_text[POSTING_VIEW_SHOW_MAX];
static char pvref_wait_text[POSTING_VIEW_SHOW_MAX];
static char pvref_alert_text[POSTING_VIEW_SHOW_MAX];
static char pvref_fresh_show[POSTING_VIEW_SHOW_MAX];
static char pvref_fresh_where[POSTING_VIEW_SHOW_MAX];
static char pvref_fresh_all[POSTING_VIEW_SHOW_MAX];
static char pvref_fresh_alerts[POSTING_VIEW_SHOW_MAX];
static char pvref_after_where[POSTING_VIEW_SHOW_MAX];
static char pvref_after_all[POSTING_VIEW_SHOW_MAX];
static uint32_t pvref_seen_approved;
static uint32_t pvref_seen_refused;

static bool pvref_render_text(ctest_t *test, uint8_t tool, char *out, size_t cap) {
    editorial_posting_answered ans = {
        .call = {.ticket = {.conn = 1u, .person = 1u, .caller = 1u},
                 .address = {.system = 1u, .slot = 1u}},
        .action = tool, .outcome = 1u, .count = 16u};
    size_t len;
    posting_view_bench_id(ans.post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    if (posting_view_bench_render(&pvref_bench, &ans, NULL, 0u) != EVTEST_OK) {
        CHECK(test, false);
        return false;
    }
    len = strlen(pvref_bench.rendered);
    if (len >= cap) len = cap - 1u;
    memcpy(out, pvref_bench.rendered, len);
    out[len] = '\0';
    return true;
}

static bool pvref_read_action(const char *text, const char *needle, char out[64]) {
    const char *line = strstr(text, needle);
    const char *eol;
    const char *act;
    size_t len = 0u;
    out[0] = '\0';
    if (line == NULL) return false;
    eol = strchr(line, '\n');
    act = strstr(line, " action=");
    if (act == NULL || (eol != NULL && act >= eol)) return false;
    act += 8u;
    while (act[len] != '\0' && act[len] != ' ' && act[len] != '\n' && len + 1u < 64u) {
        out[len] = act[len];
        len += 1u;
    }
    out[len] = '\0';
    return len > 0u;
}

static void pvref_seed_draft_alert(void) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_alert_record *rec = &posting_view_bench_alerts()->records[0];
    if (entry->state != EDITORIAL_POST_DRAFT) return;
    memset(rec, 0, sizeof *rec);
    rec->active = 1u;
    rec->kind = POSTING_ALERT_DRAFT_WAIT;
    rec->channel = entry->channel;
    rec->count = 1u;
    rec->first_us = POSTING_VIEW_BENCH_BASE_US;
    rec->last_us = POSTING_VIEW_BENCH_BASE_US;
    memcpy(rec->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(rec->subject, entry->post_id, EDITORIAL_ID_BYTES);
}

static bool pvref_has_show_guard(void) {
    return strstr(pvref_show_text, "\nrefused: ") != NULL ||
           posting_view_bench_content()->events[0].used == 0u;
}

static void pvref_check_alert_row(ctest_t *test, bool is_can_approve, bool has_refuses) {
    const posts_entry *entry = &posting_view_bench_posts()->entries[0];
    if (entry->state != EDITORIAL_POST_DRAFT) return;
    pvref_seed_draft_alert();
    CHECK(test, pvref_render_text(test, POSTING_TOOL_ALERTS, pvref_alert_text, sizeof pvref_alert_text));
    if (!pvref_read_action(pvref_alert_text, "kind=draft_wait", pvref_action)) return;
    if (strcmp(pvref_action, "approve") == 0) {
        CHECK(test, !has_refuses);
        if (!pvref_has_show_guard()) CHECK(test, is_can_approve);
    } else if (!is_can_approve) {
        CHECK(test, strcmp(pvref_action, "approve") != 0);
    }
}

static void pvref_check_approve_matches(ctest_t *test, const rows_data *data, rows_place place,
                                        uint8_t flags) {
    core_str_t hash = rows_data_text(data, place, core_str_from_cstr("hash"), pvref_hash);
    editorial_posting_answered ans = {0};
    bool is_can_approve = (flags & 1u) != 0u;
    bool has_refuses = (flags & 2u) != 0u;
    CHECK(test, !has_refuses);
    if (hash.len == 64u) {
        CHECK(test, a1_kit_call_approve(hash, &ans));
        CHECK_EQ_U64(test, ans.outcome, POSTING_OUTCOME_OK);
    }
    if (!pvref_has_show_guard()) CHECK(test, is_can_approve);
}

static bool pvref_wait_is_approve(void) {
    return pvref_read_action(pvref_wait_text, "post 10000000000000000000000000000001 ", pvref_action) &&
           strcmp(pvref_action, "approve") == 0;
}

static void pvref_check_wait_side(ctest_t *test, const rows_data *data, rows_place place, uint8_t flags) {
    bool is_can_approve = (flags & 1u) != 0u;
    bool is_draft = posting_view_bench_posts()->entries[0].state == EDITORIAL_POST_DRAFT;
    if (!pvref_read_action(pvref_wait_text, "post 10000000000000000000000000000001 ", pvref_action)) return;
    if (strcmp(pvref_action, "approve") == 0) {
        pvref_check_approve_matches(test, data, place, flags);
        pvref_seen_approved += 1u;
        return;
    }
    if (!is_draft) return;
    if (is_can_approve) CHECK_EQ_STR(test, pvref_action, "edit");
    if (strcmp(pvref_action, "show") == 0 && strstr(pvref_wait_text, pvref_deny_do) != NULL) pvref_seen_refused += 1u;
}

static void pvref_check_draft_not_approve(ctest_t *test, bool is_can_approve) {
    if (is_can_approve || pvref_has_show_guard()) return;
    if (posting_view_bench_posts()->entries[0].state != EDITORIAL_POST_DRAFT) return;
    if (pvref_wait_is_approve()) CHECK(test, false);
}

static bool pvref_has_bytes(const unsigned char *hay, size_t hay_len, const char *needle) {
    size_t need = strlen(needle);
    if (hay == NULL || need == 0u || hay_len < need) return false;
    for (size_t pos = 0u; pos + need <= hay_len; pos++) {
        if (memcmp(hay + pos, needle, need) == 0) return true;
    }
    return false;
}

static void pvref_check_need(ctest_t *test, const rows_data *data, rows_place place, const char *column) {
    const core_str_t said = rows_data_text(data, place, core_str_from_cstr(column), pvref_digits);
    CHECK(test, !pvref_has_bytes((const unsigned char *)said.ptr, said.len, "nothing, `approve` refuses"));
}

static void pvref_check_one(ctest_t *test, uint32_t kind, uint32_t change) {
    rows_data data;
    rows_place place;
    core_str_t can;
    uint8_t flags = 0u;
    a1_kit_seed_kind(&pvref_bench, kind);
    if (change < VIEW_SAID_CHANGE_COUNT) view_said_kit_apply(change);
    CHECK(test, pvref_render_text(test, POSTING_TOOL_SHOW, pvref_show_text, sizeof pvref_show_text));
    CHECK(test, pvref_render_text(test, POSTING_TOOL_WAITING, pvref_wait_text, sizeof pvref_wait_text));
    CHECK(test, a1_kit_open_show(&pvref_bench, &data, &place));
    CHECK(test, strstr(pvref_show_text, pvref_deny_do + 4u) == NULL);
    CHECK(test, !pvref_has_bytes(data.tail, data.bytes, pvref_deny_do + 4u));
    pvref_check_need(test, &data, place, "needs");
    pvref_check_need(test, &data, place, "step");
    can = rows_data_text(&data, place, core_str_from_cstr("can_approve"), pvref_digits);
    if (core_str_eq(can, core_str_from_cstr("1"))) flags |= 1u;
    if (strstr(pvref_show_text, pvref_refuses) != NULL) flags |= 2u;
    pvref_check_wait_side(test, &data, place, flags);
    pvref_check_draft_not_approve(test, (flags & 1u) != 0u);
    pvref_check_alert_row(test, (flags & 1u) != 0u, (flags & 2u) != 0u);
}

static void pvref_check_slice(ctest_t *test, uint32_t start, uint32_t end) {
    CHECK(test, a1_kit_open(&pvref_bench));
    for (uint32_t kind = start; kind < end; kind++) {
        if (kind == SHOW_KIT_UNKNOWN_ID) continue;
        for (uint32_t change = 0u; change <= VIEW_SAID_CHANGE_COUNT; change++) {
            pvref_check_one(test, kind, change);
        }
    }
}

static void pvref_check_kind(ctest_t *test, uint32_t kind, uint32_t approved, uint32_t refused) {
    pvref_seen_approved = 0u;
    pvref_seen_refused = 0u;
    pvref_check_slice(test, kind, kind + 1u);
    CHECK_EQ_U64(test, pvref_seen_approved, approved);
    CHECK_EQ_U64(test, pvref_seen_refused, refused);
}

static void t_pvref_kind_0(ctest_t *test) {
    pvref_check_kind(test, 0u, 23u, 5u);
}

static void t_pvref_kind_1(ctest_t *test) {
    pvref_check_kind(test, 1u, 6u, 1u);
}
static void t_pvref_kind_2(ctest_t *test) { pvref_check_slice(test, 2u, 3u); }
static void t_pvref_kind_3(ctest_t *test) { pvref_check_slice(test, 3u, 4u); }
static void t_pvref_kind_4(ctest_t *test) { pvref_check_slice(test, 4u, 5u); }
static void t_pvref_kind_5(ctest_t *test) { pvref_check_slice(test, 5u, 6u); }
static void t_pvref_kind_6(ctest_t *test) { pvref_check_slice(test, 6u, 7u); }
static void t_pvref_kind_7(ctest_t *test) { pvref_check_slice(test, 7u, 8u); }
static void t_pvref_kind_8(ctest_t *test) { pvref_check_slice(test, 8u, 9u); }
static void t_pvref_kind_9(ctest_t *test) { pvref_check_slice(test, 9u, 10u); }
static void t_pvref_kind_10(ctest_t *test) { pvref_check_slice(test, 10u, 11u); }
static void t_pvref_kind_11(ctest_t *test) { pvref_check_slice(test, 11u, 12u); }
static void t_pvref_kind_12(ctest_t *test) { pvref_check_slice(test, 12u, 13u); }
static void t_pvref_kind_13(ctest_t *test) { pvref_check_slice(test, 13u, 14u); }
static void t_pvref_kind_14(ctest_t *test) { pvref_check_slice(test, 14u, 15u); }
static void t_pvref_kind_15(ctest_t *test) { pvref_check_slice(test, 15u, 16u); }
static void t_pvref_kind_16(ctest_t *test) { pvref_check_slice(test, 16u, 17u); }
static void t_pvref_kind_17(ctest_t *test) { pvref_check_slice(test, 17u, 18u); }
static void t_pvref_kind_18(ctest_t *test) { pvref_check_slice(test, 18u, 19u); }
static void t_pvref_kind_19(ctest_t *test) { pvref_check_slice(test, 19u, 20u); }
static void t_pvref_kind_20(ctest_t *test) { pvref_check_slice(test, 20u, 21u); }
static void t_pvref_kind_21(ctest_t *test) { pvref_check_slice(test, 21u, 22u); }
static void t_pvref_kind_22(ctest_t *test) { pvref_check_slice(test, 22u, 23u); }
static void t_pvref_kind_23(ctest_t *test) { pvref_check_slice(test, 23u, 24u); }
static void t_pvref_kind_25(ctest_t *test) { pvref_check_slice(test, 25u, 26u); }
static void t_pvref_kind_26(ctest_t *test) { pvref_check_slice(test, 26u, 27u); }
static void t_pvref_kind_27(ctest_t *test) { pvref_check_slice(test, 27u, 28u); }
static void t_pvref_kind_28(ctest_t *test) { pvref_check_slice(test, 28u, 29u); }

static void pvref_expect_pair(ctest_t *test, const char *want_action, bool want_deny) {
    CHECK(test, pvref_render_text(test, POSTING_TOOL_WAITING, pvref_wait_text, sizeof pvref_wait_text));
    CHECK(test, pvref_read_action(pvref_wait_text, "post 10000000000000000000000000000001 ", pvref_action));
    CHECK_EQ_STR(test, pvref_action, want_action);
    if (want_deny) CHECK(test, strstr(pvref_wait_text, pvref_deny_do) != NULL);
    pvref_seed_draft_alert();
    CHECK(test, pvref_render_text(test, POSTING_TOOL_ALERTS, pvref_alert_text, sizeof pvref_alert_text));
    CHECK(test, pvref_read_action(pvref_alert_text, "kind=draft_wait", pvref_action));
    CHECK_EQ_STR(test, pvref_action, want_action);
    if (want_deny) CHECK(test, strstr(pvref_alert_text, pvref_deny_do) != NULL);
}

static void t_pvref_refused_draft_in_waiting_and_alerts(ctest_t *test) {
    CHECK(test, a1_kit_open(&pvref_bench));
    a1_kit_seed_kind(&pvref_bench, SHOW_KIT_DRAFT_READY);
    pvref_expect_pair(test, "approve", false);
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_DRAFT;
    posting_view_bench_content()->posts[0].state = EDITORIAL_POST_DRAFT;
    posting_view_bench_posts()->entries[0].text_bytes = 2u;
    posting_view_bench_posts()->texts[0][0] = (char)0xFFu;
    posting_view_bench_posts()->texts[0][1] = (char)0xFEu;
    pvref_expect_pair(test, "show", true);
}

static void pvref_render_four(ctest_t *test, bool is_fresh) {
    char *show_out = is_fresh ? pvref_fresh_show : pvref_show_text;
    char *where_out = is_fresh ? pvref_fresh_where : pvref_after_where;
    char *all_out = is_fresh ? pvref_fresh_all : pvref_after_all;
    char *alerts_out = is_fresh ? pvref_fresh_alerts : pvref_alert_text;
    CHECK(test, pvref_render_text(test, POSTING_TOOL_SHOW, show_out, POSTING_VIEW_SHOW_MAX));
    CHECK(test, pvref_render_text(test, POSTING_TOOL_WHERE, where_out, POSTING_VIEW_SHOW_MAX));
    CHECK(test, pvref_render_text(test, POSTING_TOOL_WAITING_ALL, all_out, POSTING_VIEW_SHOW_MAX));
    CHECK(test, pvref_render_text(test, POSTING_TOOL_ALERTS, alerts_out, POSTING_VIEW_SHOW_MAX));
}

static void t_pvref_no_stale_post_refused(ctest_t *test) {
    CHECK(test, a1_kit_open(&pvref_bench));
    a1_kit_seed_kind(&pvref_bench, SHOW_KIT_DRAFT_READY);
    pvref_seed_draft_alert();
    pvref_render_four(test, true);
    posting_view_bench_posts()->entries[0].text_bytes = 2u;
    posting_view_bench_posts()->texts[0][0] = (char)0xFFu;
    posting_view_bench_posts()->texts[0][1] = (char)0xFEu;
    pvref_expect_pair(test, "show", true);
    a1_kit_seed_kind(&pvref_bench, SHOW_KIT_DRAFT_READY);
    pvref_seed_draft_alert();
    pvref_render_four(test, false);
    CHECK_EQ_MEM(test, pvref_show_text, strlen(pvref_show_text), pvref_fresh_show, strlen(pvref_fresh_show));
    CHECK_EQ_MEM(test, pvref_after_where, strlen(pvref_after_where), pvref_fresh_where, strlen(pvref_fresh_where));
    CHECK_EQ_MEM(test, pvref_after_all, strlen(pvref_after_all), pvref_fresh_all, strlen(pvref_fresh_all));
    CHECK_EQ_MEM(test, pvref_alert_text, strlen(pvref_alert_text), pvref_fresh_alerts, strlen(pvref_fresh_alerts));
}

static const ctest_case_t pvref_cases[] = {
    {"kind_0", t_pvref_kind_0},
    {"kind_1", t_pvref_kind_1},
    {"kind_2", t_pvref_kind_2},
    {"kind_3", t_pvref_kind_3},
    {"kind_4", t_pvref_kind_4},
    {"kind_5", t_pvref_kind_5},
    {"kind_6", t_pvref_kind_6},
    {"kind_7", t_pvref_kind_7},
    {"kind_8", t_pvref_kind_8},
    {"kind_9", t_pvref_kind_9},
    {"kind_10", t_pvref_kind_10},
    {"kind_11", t_pvref_kind_11},
    {"kind_12", t_pvref_kind_12},
    {"kind_13", t_pvref_kind_13},
    {"kind_14", t_pvref_kind_14},
    {"kind_15", t_pvref_kind_15},
    {"kind_16", t_pvref_kind_16},
    {"kind_17", t_pvref_kind_17},
    {"kind_18", t_pvref_kind_18},
    {"kind_19", t_pvref_kind_19},
    {"kind_20", t_pvref_kind_20},
    {"kind_21", t_pvref_kind_21},
    {"kind_22", t_pvref_kind_22},
    {"kind_23", t_pvref_kind_23},
    {"kind_25", t_pvref_kind_25},
    {"kind_26", t_pvref_kind_26},
    {"kind_27", t_pvref_kind_27},
    {"kind_28", t_pvref_kind_28},
    {"refused_draft_in_waiting_and_alerts", t_pvref_refused_draft_in_waiting_and_alerts},
    {"no_stale_post_refused", t_pvref_no_stale_post_refused},
};

int main(int argc, char **argv) {
    return ctest_run(argc, argv, "posting_view_refused", pvref_cases,
                     sizeof pvref_cases / sizeof pvref_cases[0]);
}
