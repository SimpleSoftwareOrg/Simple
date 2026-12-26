#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_a1_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"

enum {
    A1_BUCKET_PREFIX = 25,
    A1_BUCKET_MAX = 16
};

typedef struct a1_bucket {
    char prefix[A1_BUCKET_PREFIX + 1];
    uint32_t show_count;
} a1_bucket;

typedef struct a1_stats {
    a1_bucket buckets[A1_BUCKET_MAX];
    uint32_t bucket_count;
    uint32_t total_probed;
    uint32_t show_lost_total;
} a1_stats;

static posting_view_bench a1_bench;
static char a1_step_buf[512];
static char a1_show_step_copy[512];
static char a1_hash_buf[128];
static char a1_show_hash_copy[128];
static char a1_digits[ROWS_DIGITS_BYTES];
static char a1_unread_digits[ROWS_DIGITS_BYTES];
static char a1_state_digits[ROWS_DIGITS_BYTES];
static a1_stats a1_tally;

typedef struct a1_replay_spec {
    uint32_t kind;
    uint32_t want_outcome;
    const char *want_can;
    const char *want_step;
} a1_replay_spec;

static void a1_check_replay_case(ctest_t *test, const a1_replay_spec *spec) {
    rows_data data;
    rows_place place;
    core_str_t can;
    core_str_t unread;
    core_str_t step;
    core_str_t hash;
    core_str_t state;
    editorial_posting_answered ans;
    a1_kit_seed_kind(&a1_bench, spec->kind);
    CHECK(test, a1_kit_open_show(&a1_bench, &data, &place));
    can = rows_data_text(&data, place, core_str_from_cstr("can_approve"), a1_digits);
    unread = rows_data_text(&data, place, core_str_from_cstr("unread"), a1_unread_digits);
    state = rows_data_text(&data, place, core_str_from_cstr("state"), a1_state_digits);
    step = rows_data_text(&data, place, core_str_from_cstr("step"), a1_step_buf);
    hash = rows_data_text(&data, place, core_str_from_cstr("hash"), a1_hash_buf);
    CHECK_EQ_U64(test, state.len, 11u);
    CHECK_EQ_MEM(test, state.ptr, state.len, "needs_a_yes", 11u);
    CHECK(test, core_str_eq(can, core_str_from_cstr(spec->want_can)));
    CHECK(test, core_str_eq(unread, core_str_from_cstr("0")));
    CHECK(test, core_str_eq(step, core_str_from_cstr(spec->want_step)));
    CHECK_EQ_U64(test, hash.len, 64u);
    if (hash.len == 64u && a1_kit_call_approve(hash, &ans)) CHECK_EQ_U64(test, ans.outcome, spec->want_outcome);
}

static void t_a1_replay_cannot_edit_and_cancelled(ctest_t *test) {
    static const char replace_draft[] =
        "this channel cannot change the post that is online; if its text is right, reject the new one; "
        "if it is wrong, call withdraw (if an alert then says that the old post is still online, do what "
        "it says first), then edit, approve and schedule it: it goes out as a new post";
    static const char cancelled_step[] =
        "nothing can go out for this event any more; call withdraw to close this post, "
        "it also takes back the post that is online";
    static const char approve_step[] =
        "look at it with show, then approve it and schedule it again; "
        "or reject it, then the post that is online stays as it is";
    const a1_replay_spec first = {A1_KIND_FAIL_NO_EDIT, POSTING_OUTCOME_OK, "0", replace_draft};
    const a1_replay_spec second = {A1_KIND_FAIL_CANCELLED, POSTING_OUTCOME_REFUSED, "0", cancelled_step};
    const a1_replay_spec third = {A1_KIND_FAIL_CAN_EDIT, POSTING_OUTCOME_OK, "1", approve_step};
    CHECK(test, a1_kit_open(&a1_bench));
    a1_check_replay_case(test, &first);
    a1_check_replay_case(test, &second);
    a1_check_replay_case(test, &third);
}

static void a1_record_bucket(core_str_t step) {
    char key[A1_BUCKET_PREFIX + 1];
    size_t len = step.len < A1_BUCKET_PREFIX ? step.len : A1_BUCKET_PREFIX;
    memset(key, 0, sizeof key);
    if (len > 0u && step.ptr != NULL) memcpy(key, step.ptr, len);
    for (uint32_t idx = 0u; idx < a1_tally.bucket_count; idx++) {
        if (strcmp(a1_tally.buckets[idx].prefix, key) != 0) continue;
        a1_tally.buckets[idx].show_count += 1u;
        return;
    }
    if (a1_tally.bucket_count >= A1_BUCKET_MAX) return;
    memcpy(a1_tally.buckets[a1_tally.bucket_count].prefix, key, sizeof key);
    a1_tally.buckets[a1_tally.bucket_count].show_count = 1u;
    a1_tally.bucket_count += 1u;
}

static void a1_tally_probe(bool show_yes, bool show_clean, bool ok_approve, core_str_t step) {
    a1_tally.total_probed += 1u;
    if (ok_approve && show_clean && !show_yes) {
        a1_tally.show_lost_total += 1u;
        a1_record_bucket(step);
    }
}

static size_t a1_copy_str(core_str_t src, char *dst, size_t cap) {
    size_t len = src.len < cap ? src.len : cap;
    if (len > 0u && src.ptr != NULL) memcpy(dst, src.ptr, len);
    return len;
}

static void a1_probe_eval(ctest_t *test, const rows_data *data, rows_place place) {
    bool show_yes = core_str_eq(rows_data_text(data, place, core_str_from_cstr("can_approve"), a1_digits),
                                core_str_from_cstr("1"));
    bool show_clean = core_str_eq(rows_data_text(data, place, core_str_from_cstr("unread"), a1_unread_digits),
                                  core_str_from_cstr("0"));
    size_t step_len = a1_copy_str(rows_data_text(data, place, core_str_from_cstr("step"), a1_step_buf),
                                  a1_show_step_copy, sizeof a1_show_step_copy);
    size_t hash_len = a1_copy_str(rows_data_text(data, place, core_str_from_cstr("hash"), a1_hash_buf),
                                  a1_show_hash_copy, sizeof a1_show_hash_copy);
    editorial_posting_answered ans = {0};
    bool ok_approve = false;
    if (hash_len == 64u) {
        CHECK(test, a1_kit_call_approve((core_str_t){a1_show_hash_copy, hash_len}, &ans));
        ok_approve = ans.outcome == POSTING_OUTCOME_OK;
    }
    CHECK(test, !show_yes || ok_approve);
    a1_tally_probe(show_yes, show_clean, ok_approve, (core_str_t){a1_show_step_copy, step_len});
}

static void a1_probe_one(ctest_t *test, uint32_t which, uint32_t first, uint32_t second) {
    rows_data data;
    rows_place place;
    a1_kit_seed_kind(&a1_bench, which);
    if (first < VIEW_SAID_CHANGE_COUNT) view_said_kit_apply(first);
    if (second < VIEW_SAID_CHANGE_COUNT) view_said_kit_apply(second);
    if (!a1_kit_open_show(&a1_bench, &data, &place)) return;
    a1_probe_eval(test, &data, place);
}

static uint32_t a1_bucket_show(const char *prefix) {
    for (uint32_t idx = 0u; idx < a1_tally.bucket_count; idx++) {
        if (strcmp(a1_tally.buckets[idx].prefix, prefix) == 0) return a1_tally.buckets[idx].show_count;
    }
    return 0u;
}

static void a1_check_totals(ctest_t *test, uint32_t want_show) {
    CHECK_EQ_U64(test, a1_tally.show_lost_total, want_show);
}

static void a1_run_one_kind_all(ctest_t *test, uint32_t which) {
    memset(&a1_tally, 0, sizeof a1_tally);
    CHECK(test, a1_kit_open(&a1_bench));
    for (uint32_t first = 0u; first <= VIEW_SAID_CHANGE_COUNT; first++) {
        a1_probe_one(test, which, first, VIEW_SAID_CHANGE_COUNT);
    }
    CHECK_EQ_U64(test, a1_tally.total_probed, 36u);
}

static void a1_run_slice(ctest_t *test, uint32_t start, uint32_t end) {
    static const uint32_t kinds[25] = {
        0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u,
        13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 25u};
    static const uint32_t changes[24] = {
        7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 17u, 18u, 19u,
        20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 30u, 31u, 32u, 33u};
    memset(&a1_tally, 0, sizeof a1_tally);
    CHECK(test, a1_kit_open(&a1_bench));
    for (uint32_t pos = start; pos < end; pos++) {
        a1_probe_one(test, kinds[pos / 24u], changes[pos % 24u], VIEW_SAID_CHANGE_COUNT);
    }
    CHECK_EQ_U64(test, a1_tally.total_probed, end - start);
}

static void t_a1_replay_fail_no_edit(ctest_t *test) {
    a1_run_one_kind_all(test, A1_KIND_FAIL_NO_EDIT);
    a1_check_totals(test, 19u);
    CHECK_EQ_U64(test, a1_bucket_show("this channel cannot chang"), 19u);
}

static void t_a1_replay_fail_cancelled(ctest_t *test) {
    a1_run_one_kind_all(test, A1_KIND_FAIL_CANCELLED);
    a1_check_totals(test, 1u);
    CHECK_EQ_U64(test, a1_bucket_show("nothing can go out for th"), 1u);
}

static void t_a1_replay_fail_can_edit(ctest_t *test) {
    a1_run_one_kind_all(test, A1_KIND_FAIL_CAN_EDIT);
    a1_check_totals(test, 3u);
    CHECK_EQ_U64(test, a1_bucket_show("this channel cannot chang"), 1u);
    CHECK_EQ_U64(test, a1_bucket_show("nothing can go out for th"), 1u);
}

static void t_a1_pairs_delete_by_hand(ctest_t *test) {
    static const uint32_t specs[4][3] = {
        {SHOW_KIT_CHANGE_CAN_EDIT, VIEW_SAID_CHANGE_SWITCHED_OFF, VIEW_SAID_CHANGE_TAKING_DOWN},
        {SHOW_KIT_CHANGE_CAN_EDIT, VIEW_SAID_CHANGE_SWITCHED_OFF, VIEW_SAID_CHANGE_WANTED_AGAIN},
        {SHOW_KIT_POSTED_ADDRESS, VIEW_SAID_CHANGE_STOPPED, VIEW_SAID_CHANGE_TAKING_DOWN},
        {SHOW_KIT_POSTED_ADDRESS, VIEW_SAID_CHANGE_STOPPED, VIEW_SAID_CHANGE_WANTED_AGAIN}};
    memset(&a1_tally, 0, sizeof a1_tally);
    CHECK(test, a1_kit_open(&a1_bench));
    for (size_t idx = 0u; idx < 4u; idx++) {
        a1_probe_one(test, specs[idx][0], specs[idx][1], specs[idx][2]);
    }
    CHECK_EQ_U64(test, a1_tally.total_probed, 4u);
    a1_check_totals(test, 0u);
}

static void a1_check_slice_none(ctest_t *test, uint32_t start) {
    a1_run_slice(test, start, start + 40u);
    a1_check_totals(test, 0u);
}

static void a1_check_slice_count(ctest_t *test, uint32_t start, uint32_t want_show) {
    a1_run_slice(test, start, start + 40u);
    a1_check_totals(test, want_show);
}

static void t_a1_singles_00(ctest_t *test) { a1_check_slice_count(test, 0u, 1u); }
static void t_a1_singles_01(ctest_t *test) { a1_check_slice_none(test, 40u); }
static void t_a1_singles_02(ctest_t *test) { a1_check_slice_none(test, 80u); }
static void t_a1_singles_03(ctest_t *test) { a1_check_slice_none(test, 120u); }
static void t_a1_singles_04(ctest_t *test) { a1_check_slice_none(test, 160u); }
static void t_a1_singles_05(ctest_t *test) { a1_check_slice_none(test, 200u); }
static void t_a1_singles_06(ctest_t *test) { a1_check_slice_count(test, 240u, 12u); }
static void t_a1_singles_07(ctest_t *test) { a1_check_slice_count(test, 280u, 5u); }
static void t_a1_singles_08(ctest_t *test) { a1_check_slice_none(test, 320u); }
static void t_a1_singles_09(ctest_t *test) { a1_check_slice_none(test, 360u); }
static void t_a1_singles_10(ctest_t *test) { a1_check_slice_count(test, 400u, 1u); }
static void t_a1_singles_11(ctest_t *test) { a1_check_slice_count(test, 440u, 4u); }
static void t_a1_singles_12(ctest_t *test) { a1_check_slice_none(test, 480u); }
static void t_a1_singles_13(ctest_t *test) { a1_check_slice_count(test, 520u, 1u); }
static void t_a1_singles_14(ctest_t *test) { a1_check_slice_count(test, 560u, 3u); }

CTEST_SUITE("posting_view_a1",
            {"replay_cannot_edit_and_cancelled", t_a1_replay_cannot_edit_and_cancelled},
            {"replay_fail_no_edit", t_a1_replay_fail_no_edit},
            {"replay_fail_cancelled", t_a1_replay_fail_cancelled},
            {"replay_fail_can_edit", t_a1_replay_fail_can_edit},
            {"pairs_delete_by_hand", t_a1_pairs_delete_by_hand},
            {"singles_00", t_a1_singles_00},
            {"singles_01", t_a1_singles_01},
            {"singles_02", t_a1_singles_02},
            {"singles_03", t_a1_singles_03},
            {"singles_04", t_a1_singles_04},
            {"singles_05", t_a1_singles_05},
            {"singles_06", t_a1_singles_06},
            {"singles_07", t_a1_singles_07},
            {"singles_08", t_a1_singles_08},
            {"singles_09", t_a1_singles_09},
            {"singles_10", t_a1_singles_10},
            {"singles_11", t_a1_singles_11},
            {"singles_12", t_a1_singles_12},
            {"singles_13", t_a1_singles_13},
            {"singles_14", t_a1_singles_14})
