#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_a1_kit.h"

static posting_view_bench frep_bench;
static posting_view_scratch frep_scratch;
static posting_parts frep_parts;
static char frep_sheet[POSTING_VIEW_SHOW_MAX];
static char frep_step[512];
static char frep_needs[512];
static char frep_hash[128];
static char frep_digits[ROWS_DIGITS_BYTES];
static char frep_unread[ROWS_DIGITS_BYTES];

static posting_view_facts frep_facts(void) {
    return (posting_view_facts){
        .posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
        .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
        .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
        .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
        .week_batch = posting_view_bench_week_batch(), .order = &frep_scratch.order,
        .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
}

static bool frep_render_sheet(void) {
    posting_view_facts facts = frep_facts();
    posting_view_buf buf = {.data = frep_sheet, .cap = sizeof frep_sheet - 1u, .parts = &frep_parts};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    frep_parts = (posting_parts){0};
    posting_view_bench_id(post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    if (!posting_view_show_sheet(&facts, &frep_scratch, post_id, &buf)) return false;
    frep_sheet[buf.used] = '\0';
    return true;
}

static void frep_open_clean(ctest_t *test) {
    CHECK(test, a1_kit_open(&frep_bench));
    posting_view_show_kit_again(&frep_bench);
}

static bool frep_approve_is_ok(ctest_t *test, const rows_data *data, rows_place place) {
    core_str_t hash = rows_data_text(data, place, core_str_from_cstr("hash"), frep_hash);
    editorial_posting_answered ans = {0};
    if (hash.len != 64u) return false;
    CHECK(test, a1_kit_call_approve(hash, &ans));
    return ans.outcome == POSTING_OUTCOME_OK;
}

static void frep_assert_denied_reason(ctest_t *test, const rows_data *data, rows_place place) {
    core_str_t can = rows_data_text(data, place, core_str_from_cstr("can_approve"), frep_digits);
    core_str_t unread = rows_data_text(data, place, core_str_from_cstr("unread"), frep_unread);
    core_str_t step_col = rows_data_text(data, place, core_str_from_cstr("step"), frep_step);
    core_str_t needs_col = rows_data_text(data, place, core_str_from_cstr("needs"), frep_needs);
    bool step_against = step_col.len > 0u && frep_parts.against_yes != POSTING_STEP_FOR_YES;
    bool needs_says = needs_col.len > 0u && !core_str_eq(needs_col, core_str_from_cstr("Waits for a yes"));
    CHECK(test, core_str_eq(can, core_str_from_cstr("0")));
    CHECK(test, !core_str_eq(unread, core_str_from_cstr("0")) || step_against || needs_says);
}

static void frep_fold_live_pub(const posts_entry *entry) {
    editorial_pub_due due = {.revision = 1u, .channel = 1u, .due_utc = POSTING_VIEW_SHOW_KIT_NOW + 600};
    editorial_pub_live live = {.channel = 1u, .remote_id_bytes = 2u};
    ev_head head = {.kind = EDITORIAL_PUB_DUE, .len = sizeof due, .time_us = POSTING_VIEW_BENCH_BASE_US};
    memcpy(due.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    (void)publications_key(entry->post_id, 1u, 1u, due.pub_id);
    (void)publications_key(entry->post_id, 1u, 1u, live.pub_id);
    (void)posting_alerts_fold(posting_view_bench_alerts(), &head, &due);
    head.kind = EDITORIAL_PUB_LIVE;
    head.len = sizeof live;
    (void)posting_alerts_fold(posting_view_bench_alerts(), &head, &live);
}

static void frep_fold_follow_alert(ctest_t *test, const posts_entry *entry, uint8_t reason) {
    editorial_pub_follow_alert alert = {.channel = 1u, .reason = reason};
    ev_head head = {.kind = EDITORIAL_PUB_FOLLOW_ALERT, .len = sizeof alert,
                    .time_us = POSTING_VIEW_BENCH_BASE_US + 10};
    memcpy(alert.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(alert.pub_id, posting_view_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    CHECK(test, pub_follow_fold(posting_view_bench_follow(), &head, &alert));
    CHECK(test, posting_alerts_fold(posting_view_bench_alerts(), &head, &alert));
}

static void frep_fold_follow_op_delete(ctest_t *test, const posts_entry *entry) {
    editorial_pub_follow_op follow_op = {.channel = 1u, .revision = 1u, .operation = EDITORIAL_FOLLOW_OP_DELETE};
    ev_head head = {.kind = EDITORIAL_PUB_FOLLOW_OP, .len = sizeof follow_op,
                    .time_us = POSTING_VIEW_BENCH_BASE_US + 8};
    memcpy(follow_op.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(follow_op.pub_id, posting_view_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    memcpy(follow_op.old_pub_id, posting_view_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    CHECK(test, editorial_pub_follow_op_valid(&follow_op, sizeof follow_op, NULL, 0u));
    CHECK(test, pub_follow_fold(posting_view_bench_follow(), &head, &follow_op));
}

static void frep_fold_follow_closed(ctest_t *test, const posts_entry *entry) {
    editorial_pub_follow_closed closed = {.channel = 1u, .reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN};
    ev_head head = {.kind = EDITORIAL_PUB_FOLLOW_CLOSED, .len = sizeof closed,
                    .time_us = POSTING_VIEW_BENCH_BASE_US + 15};
    memcpy(closed.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(closed.pub_id, posting_view_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    CHECK(test, pub_follow_fold(posting_view_bench_follow(), &head, &closed));
}

static void frep_fold_draft_rev(ctest_t *test, uint32_t rev) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    unsigned char raw[EDITORIAL_POST_DRAFTED_BYTES + 4u];
    editorial_post_drafted draft = {
        .revision = rev, .channel = 1u, .brand = 1u, .lang = {'e', 'n'},
        .origin = EDITORIAL_ORIGIN_PERSON, .editor = 9u, .text_bytes = 4u,
        .event_start_utc = entry->event_start_utc};
    ev_head head = {.kind = EDITORIAL_POST_DRAFTED, .len = sizeof raw,
                    .time_us = POSTING_VIEW_BENCH_BASE_US + 20};
    memcpy(draft.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(draft.event_id, entry->event_id, EDITORIAL_ID_BYTES);
    memcpy(raw, &draft, sizeof draft);
    memcpy(raw + sizeof draft, "Text", 4u);
    CHECK(test, posts_fold(posting_view_bench_posts(), &head, raw));
    CHECK(test, posting_alerts_fold(posting_view_bench_alerts(), &head, raw));
    posting_view_bench_content()->posts[0].revision = rev;
    posting_view_bench_content()->posts[0].state = EDITORIAL_POST_DRAFT;
    posting_view_bench_content()->posts[0].text_bytes = 4u;
    memcpy(posting_view_bench_content()->posts[0].text, "Text", 4u);
    CHECK(test, posts_post_content_hash(posting_view_bench_posts(), entry->post_id, entry->content_hash));
}

static void frep_fold_withdraw(ctest_t *test, uint8_t reason) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    editorial_post_withdrawn gone = {.revision = 2u, .person = 9u, .actor = EDITORIAL_ORIGIN_PERSON,
                                     .reason = reason};
    ev_head head = {.kind = EDITORIAL_POST_WITHDRAWN, .len = sizeof gone,
                    .time_us = POSTING_VIEW_BENCH_BASE_US + 5};
    memcpy(gone.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    CHECK(test, posts_fold(posting_view_bench_posts(), &head, &gone));
    CHECK(test, posting_alerts_fold(posting_view_bench_alerts(), &head, &gone));
}

static void frep_replay_withdraw_reason(ctest_t *test, uint8_t withdraw_reason, uint8_t alert_reason) {
    rows_data data;
    rows_place place;
    posts_entry *entry;
    posting_view_show_kit_again(&frep_bench);
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_CAN_EDIT);
    entry = &posting_view_bench_posts()->entries[0];
    frep_fold_live_pub(entry);
    frep_fold_withdraw(test, withdraw_reason);
    frep_fold_follow_alert(test, entry, alert_reason);
    frep_fold_draft_rev(test, 3u);
    CHECK(test, frep_render_sheet());
    CHECK(test, strstr(frep_sheet, "To end it, ") != NULL);
    CHECK(test, (frep_parts.flags & POSTING_PARTS_FLAG_ONLINE_AGAINST) != 0u);
    CHECK(test, a1_kit_open_show(&frep_bench, &data, &place));
    frep_assert_denied_reason(test, &data, place);
    CHECK(test, frep_approve_is_ok(test, &data, place));
}

static void t_real_folds_change_delete_withdrawn(ctest_t *test) {
    rows_data data;
    rows_place place;
    frep_open_clean(test);
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_CAN_EDIT);
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_STALE_STATE;
    frep_fold_live_pub(&posting_view_bench_posts()->entries[0]);
    frep_fold_follow_alert(test, &posting_view_bench_posts()->entries[0], EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED);
    frep_fold_draft_rev(test, 3u);
    CHECK(test, a1_kit_open_show(&frep_bench, &data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("can_approve"), frep_digits),
                            core_str_from_cstr("1")));
    posting_view_show_kit_again(&frep_bench);
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_CAN_EDIT);
    frep_fold_live_pub(&posting_view_bench_posts()->entries[0]);
    frep_fold_withdraw(test, EDITORIAL_WITHDRAW_PERSON);
    frep_fold_follow_alert(test, &posting_view_bench_posts()->entries[0], EDITORIAL_FOLLOW_ALERT_FAILED);
    frep_fold_draft_rev(test, 3u);
    CHECK(test, a1_kit_open_show(&frep_bench, &data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("can_approve"), frep_digits),
                            core_str_from_cstr("0")));
}

static void t_real_folds_withdrawn_online_new_draft(ctest_t *test) {
    rows_data data;
    rows_place place;
    posts_entry *entry;
    frep_open_clean(test);
    frep_replay_withdraw_reason(test, EDITORIAL_WITHDRAW_PERSON, EDITORIAL_FOLLOW_ALERT_PERSON);
    frep_replay_withdraw_reason(test, EDITORIAL_WITHDRAW_EVENT_CANCELLED, EDITORIAL_FOLLOW_ALERT_CANCELLED);
    frep_replay_withdraw_reason(test, EDITORIAL_WITHDRAW_EVENT_REMOVED, EDITORIAL_FOLLOW_ALERT_REMOVED);
    posting_view_show_kit_again(&frep_bench);
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_CAN_EDIT);
    entry = &posting_view_bench_posts()->entries[0];
    frep_fold_live_pub(entry);
    frep_fold_withdraw(test, EDITORIAL_WITHDRAW_PERSON);
    frep_fold_follow_alert(test, entry, EDITORIAL_FOLLOW_ALERT_CHANGED);
    frep_fold_draft_rev(test, 3u);
    CHECK_EQ_U64(test, pub_follow_withdrawn_for(posting_view_bench_follow(),
                                                posting_view_bench_pubs()->records[0].pub_id, 1u), 0u);
    CHECK(test, frep_render_sheet());
    CHECK(test, strstr(frep_sheet, "To end it, ") == NULL);
    CHECK(test, a1_kit_open_show(&frep_bench, &data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("can_approve"), frep_digits),
                            core_str_from_cstr("1")));
}

static void t_real_folds_follow_clears_withdrawal(ctest_t *test) {
    posts_entry *entry;
    const uint8_t *pub_id;
    frep_open_clean(test);
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_CAN_EDIT);
    entry = &posting_view_bench_posts()->entries[0];
    pub_id = posting_view_bench_pubs()->records[0].pub_id;
    frep_fold_live_pub(entry);
    frep_fold_withdraw(test, EDITORIAL_WITHDRAW_PERSON);
    frep_fold_follow_op_delete(test, entry);
    frep_fold_follow_alert(test, entry, EDITORIAL_FOLLOW_ALERT_PERSON);
    CHECK_EQ_U64(test, pub_follow_withdrawn_for(posting_view_bench_follow(), pub_id, 1u), 0u);
    posting_view_show_kit_again(&frep_bench);
    posting_view_show_kit_seed(SHOW_KIT_CHANGE_CAN_EDIT);
    entry = &posting_view_bench_posts()->entries[0];
    pub_id = posting_view_bench_pubs()->records[0].pub_id;
    frep_fold_live_pub(entry);
    frep_fold_withdraw(test, EDITORIAL_WITHDRAW_PERSON);
    frep_fold_follow_alert(test, entry, EDITORIAL_FOLLOW_ALERT_PERSON);
    CHECK_EQ_U64(test, pub_follow_withdrawn_for(posting_view_bench_follow(), pub_id, 1u),
                 EDITORIAL_FOLLOW_ALERT_PERSON);
    frep_fold_follow_closed(test, entry);
    CHECK_EQ_U64(test, pub_follow_withdrawn_for(posting_view_bench_follow(), pub_id, 1u), 0u);
}

CTEST_SUITE("posting_view_follow_replay",
            {"real_folds_change_delete_withdrawn", t_real_folds_change_delete_withdrawn},
            {"real_folds_withdrawn_online_new_draft", t_real_folds_withdrawn_online_new_draft},
            {"real_folds_follow_clears_withdrawal", t_real_folds_follow_clears_withdrawal})
