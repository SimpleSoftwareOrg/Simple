#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_a1_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_said_oracle.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

static const char view_older_settle_head[] =
    "settle first: an earlier change of this post has no answer yet; call resolve with pub_id=";
static const char view_older_settle_tail[] =
    ", then decide about the new text";
static const char view_older_look_rejected[] =
    "look first: the channel has rejected the message that is online "
    "and does not say whether an older version is there; "
    "open the channel and look, then decide about the new text";
static const char view_older_look_gone[] =
    "look first: a later look did not find the message on the channel; "
    "open the channel and look; only if the post is really gone: withdraw it, "
    "call edit, approve it and schedule it again; "
    "if it is there, call resolve with pub_id=30000000000000000000000000000009 and outcome online";
static const char view_older_look_closed[] =
    "look first: the service says that it no longer has the message, and Simple has closed it; "
    "the new text goes out as a new post; "
    "if you see the message on the channel all the same, delete it there by hand before you approve";
static const char view_older_missing_event[] =
    "The event of this post cannot be read here; look at the post before you decide.";

static posting_view_bench view_older_bench;
static _Alignas(16) unsigned char view_older_arena_mem[131072];
static char view_older_digits[ROWS_DIGITS_BYTES];
static char view_older_hash[128];
static char view_older_needs[1024];
static char view_older_step[512];
static char view_older_settle_line[256];
static char view_older_both_wait[512];
static char view_older_both_show[512];
static uint8_t view_older_change_pub[EDITORIAL_ID_BYTES];

static void view_older_build_settle_line(const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    char hex[33];
    size_t head_len = strlen(view_older_settle_head);
    size_t tail_len = strlen(view_older_settle_tail);
    posting_view_bench_hex(pub_id, EDITORIAL_ID_BYTES, hex);
    hex[32] = '\0';
    memcpy(view_older_settle_line, view_older_settle_head, head_len);
    memcpy(view_older_settle_line + head_len, hex, 32u);
    memcpy(view_older_settle_line + head_len + 32u, view_older_settle_tail, tail_len + 1u);
}

static void view_older_build_both(const char *look_line) {
    size_t settle_len = strlen(view_older_settle_line);
    size_t look_len = strlen(look_line);
    memcpy(view_older_both_wait, view_older_settle_line, settle_len);
    memcpy(view_older_both_wait + settle_len, "; ", 2u);
    memcpy(view_older_both_wait + settle_len + 2u, look_line, look_len + 1u);
    memcpy(view_older_both_show, view_older_settle_line, settle_len);
    view_older_both_show[settle_len] = '\n';
    memcpy(view_older_both_show + settle_len + 1u, look_line, look_len);
    view_older_both_show[settle_len + 1u + look_len] = '\n';
    view_older_both_show[settle_len + 2u + look_len] = '\0';
}

static void view_older_seed_base(ctest_t *test) {
    CHECK(test, a1_kit_open(&view_older_bench));
    a1_kit_seed_kind(&view_older_bench, SHOW_KIT_DRAFT_READY);
}

static void view_older_seed_change(uint8_t state, uint32_t post_num) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    publications_book *pubs = posting_view_bench_pubs();
    uint32_t slot = pubs->count;
    posting_view_bench_id(post_id, 0x10u, post_num);
    (void)publications_key(post_id, 2u, 1u, view_older_change_pub);
    pubs->records[slot] = (publications_record){
        .channel = 1u, .revision = 2u, .state = state, .mode = EDITORIAL_MODE_API,
        .reason = state == EDITORIAL_PUB_WAITS_PERSON_STATE ? EDITORIAL_WAIT_UNKNOWN : 0u,
        .due_utc = 0, .changed_us = POSTING_VIEW_BENCH_BASE_US};
    memcpy(pubs->records[slot].post_id, post_id, EDITORIAL_ID_BYTES);
    memcpy(pubs->records[slot].pub_id, view_older_change_pub, EDITORIAL_ID_BYTES);
    (void)posting_pub_index_insert(pubs->index, view_older_change_pub, slot);
    pubs->count = slot + 1u;
    view_older_build_settle_line(view_older_change_pub);
}

static void view_older_seed_after_alert(uint8_t kind, uint8_t active, bool typed) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_alert_record *rec = &posting_view_bench_alerts()->records[0];
    publications_book *pubs = posting_view_bench_pubs();
    memset(rec, 0, sizeof *rec);
    rec->active = active;
    rec->kind = kind;
    rec->channel = 1u;
    rec->count = 1u;
    rec->last_us = POSTING_VIEW_BENCH_BASE_US;
    memcpy(rec->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    posting_view_bench_id(rec->subject, 0x30u, 9u);
    if (!typed) return;
    pubs->records[pubs->count] = (publications_record){
        .channel = 1u, .revision = 1u, .state = EDITORIAL_PUB_LIVE_STATE,
        .mode = EDITORIAL_MODE_MANUAL, .actor = EDITORIAL_PUB_ACTOR_PERSON,
        .text_bytes = 0u, .remote_id_bytes = 2u, .is_number_typed = 1u,
        .changed_us = POSTING_VIEW_BENCH_BASE_US};
    memcpy(pubs->records[pubs->count].post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(pubs->records[pubs->count].pub_id, rec->subject, EDITORIAL_ID_BYTES);
    memcpy(pubs->remote_ids[pubs->count], "42", 2u);
    (void)posting_pub_index_insert(pubs->index, rec->subject, pubs->count);
    pubs->count += 1u;
}

static void view_older_render_text(ctest_t *test, uint8_t action) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1u, .person = 1u, .caller = 1u},
                                               .address = {.system = 1u, .slot = 1u}},
                                      .action = action, .outcome = 1u, .count = 16u};
    posting_view_bench_id(ans.post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_older_bench, &ans, NULL, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, view_older_bench.is_error, 0u);
}

static void view_older_check_show_page(ctest_t *test, const char *want_id, const char *want_text) {
    core_arena_t arena;
    view_said_row_info info;
    core_str_t hash;
    editorial_posting_answered ans = {0};
    (void)core_arena_init(&arena, view_older_arena_mem, sizeof view_older_arena_mem);
    CHECK(test, view_said_oracle_render(&view_older_bench, &arena, &info));
    CHECK_EQ_U64(test, info.can_approve, 1u);
    CHECK_EQ_U64(test, info.unread, 0u);
    CHECK(test, view_said_oracle_has_note(&info, want_id, want_text));
    hash = view_said_oracle_cell(&info, "hash");
    CHECK_EQ_U64(test, hash.len, 64u);
    memcpy(view_older_hash, hash.ptr, 64u);
    CHECK(test, a1_kit_call_approve((core_str_t){view_older_hash, 64u}, &ans));
    CHECK_EQ_U64(test, ans.outcome, POSTING_OUTCOME_OK);
}

static void view_older_check_wait_page(ctest_t *test, const char *want_needs) {
    const unsigned char *tail = NULL;
    uint32_t tail_bytes = 0u;
    rows_data data;
    rows_place place = {0};
    core_str_t got;
    CHECK(test, a1_kit_render_reply(&view_older_bench, POSTING_TOOL_WAITING, &tail, &tail_bytes));
    CHECK(test, rows_data_open(&data, tail, tail_bytes, &posting_columns_waiting_table));
    CHECK(test, rows_data_next(&data, &place));
    got = rows_data_text(&data, place, core_str_from_cstr("needs"), view_older_needs);
    CHECK(test, core_str_eq(got, core_str_from_cstr(want_needs)));
}

static void t_view_older_settle_alone(ctest_t *test) {
    const char *place;
    const char *proposed;
    view_older_seed_base(test);
    view_older_seed_change(EDITORIAL_PUB_WAITS_PERSON_STATE, 1u);
    view_older_render_text(test, POSTING_TOOL_SHOW);
    place = strstr(view_older_bench.rendered, view_older_settle_line);
    proposed = strstr(view_older_bench.rendered, "\nproposed: ");
    CHECK(test, place != NULL && proposed != NULL && place < proposed);
    CHECK_EQ_U64(test, (uint64_t)(proposed - place), strlen(view_older_settle_line));
    view_older_render_text(test, POSTING_TOOL_WAITING);
    CHECK(test, strstr(view_older_bench.rendered, " reason=settle first: ") != NULL);
    CHECK(test, strstr(view_older_bench.rendered, view_older_settle_line) != NULL);
    CHECK(test, strstr(view_older_bench.rendered, " action=approve") != NULL);
    view_older_check_wait_page(test, view_older_settle_line);
    view_older_check_show_page(test, "settle_first", view_older_settle_line);
}

static void t_view_older_rejected_alone(ctest_t *test) {
    const char *place;
    const char *proposed;
    view_older_seed_base(test);
    view_older_seed_after_alert(POSTING_ALERT_REJECTED_AFTER, 1u, false);
    view_older_render_text(test, POSTING_TOOL_SHOW);
    place = strstr(view_older_bench.rendered, view_older_look_rejected);
    proposed = strstr(view_older_bench.rendered, "\nproposed: ");
    CHECK(test, place != NULL && proposed != NULL && place < proposed);
    CHECK_EQ_U64(test, (uint64_t)(proposed - place), strlen(view_older_look_rejected));
    view_older_render_text(test, POSTING_TOOL_WAITING);
    CHECK(test, strstr(view_older_bench.rendered, " reason=look first: ") != NULL);
    CHECK(test, strstr(view_older_bench.rendered, view_older_look_rejected) != NULL);
    view_older_check_wait_page(test, view_older_look_rejected);
    view_older_check_show_page(test, "look_first", view_older_look_rejected);
}

static void view_older_seed_service_closed(ctest_t *test) {
    channels_gone gone = {.channel = 1u, .absent_count = 3u,
                          .gone_utc = POSTING_VIEW_SHOW_KIT_NOW};
    editorial_pub_follow_closed closed = {.channel = 1u, .reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN};
    ev_head head = {.kind = CHANNELS_GONE, .len = sizeof gone};
    posting_view_bench_id(gone.pub_id, 0x30u, 9u);
    CHECK(test, pub_marks_fold(posting_view_bench_marks(), &head, &gone));
    memcpy(closed.pub_id, gone.pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES);
    head = (ev_head){.kind = EDITORIAL_PUB_FOLLOW_CLOSED, .len = sizeof closed};
    CHECK(test, pub_follow_fold(posting_view_bench_follow(), &head, &closed));
}

static void t_view_older_service_closed_ahead_and_begun(ctest_t *test) {
    view_older_seed_base(test);
    view_older_seed_after_alert(POSTING_ALERT_POST_GONE, 1u, false);
    view_older_seed_service_closed(test);
    view_older_render_text(test, POSTING_TOOL_SHOW);
    CHECK(test, strstr(view_older_bench.rendered, view_older_look_closed) != NULL);
    view_older_render_text(test, POSTING_TOOL_WAITING);
    CHECK(test, strstr(view_older_bench.rendered, view_older_look_closed) != NULL);
    CHECK(test, strstr(view_older_bench.rendered, " action=approve") != NULL);
    view_older_check_wait_page(test, view_older_look_closed);
    view_older_check_show_page(test, "look_first", view_older_look_closed);
    posting_view_bench_posts()->entries[0].event_start_utc = POSTING_VIEW_SHOW_KIT_NOW - 60;
    posting_view_bench_content()->events[0].start_utc = POSTING_VIEW_SHOW_KIT_NOW - 60;
    posting_view_bench_content()->events[0].end_utc = POSTING_VIEW_SHOW_KIT_NOW + 3600;
    view_older_render_text(test, POSTING_TOOL_SHOW);
    CHECK(test, strstr(view_older_bench.rendered, "do: the event has begun, nothing to do\n") != NULL);
    CHECK(test, strstr(view_older_bench.rendered, "goes out as a new post") == NULL);
    view_older_render_text(test, POSTING_TOOL_WAITING);
    CHECK(test, strstr(view_older_bench.rendered, "goes out as a new post") == NULL);
}

static void t_view_older_gone_alone(ctest_t *test) {
    view_older_seed_base(test);
    view_older_seed_after_alert(POSTING_ALERT_POST_GONE, 1u, false);
    view_older_render_text(test, POSTING_TOOL_SHOW);
    CHECK(test, strstr(view_older_bench.rendered, view_older_look_gone) != NULL);
    view_older_render_text(test, POSTING_TOOL_WAITING);
    CHECK(test, strstr(view_older_bench.rendered, " reason=look first: ") != NULL);
    CHECK(test, strstr(view_older_bench.rendered, view_older_look_gone) != NULL);
    view_older_check_wait_page(test, view_older_look_gone);
    view_older_check_show_page(test, "look_first", view_older_look_gone);
}

static void t_view_older_both_in_order(ctest_t *test) {
    core_arena_t arena;
    view_said_row_info info;
    view_older_seed_base(test);
    view_older_seed_change(EDITORIAL_PUB_WAITS_PERSON_STATE, 1u);
    view_older_seed_after_alert(POSTING_ALERT_POST_GONE, 1u, false);
    view_older_build_both(view_older_look_gone);
    view_older_render_text(test, POSTING_TOOL_SHOW);
    CHECK(test, strstr(view_older_bench.rendered, view_older_both_show) != NULL);
    view_older_render_text(test, POSTING_TOOL_WAITING);
    CHECK(test, strstr(view_older_bench.rendered, view_older_both_wait) != NULL);
    view_older_check_wait_page(test, view_older_both_wait);
    (void)core_arena_init(&arena, view_older_arena_mem, sizeof view_older_arena_mem);
    CHECK(test, view_said_oracle_render(&view_older_bench, &arena, &info));
    CHECK_EQ_U64(test, info.can_approve, 1u);
    CHECK_EQ_U64(test, info.unread, 0u);
    CHECK(test, view_said_oracle_has_note(&info, "settle_first", view_older_settle_line));
    CHECK(test, view_said_oracle_has_note(&info, "look_first", view_older_look_gone));
}

static void t_view_older_with_existing_reason_and_do(ctest_t *test) {
    const char *settle_at;
    const char *do_at;
    view_older_seed_base(test);
    posting_view_bench_posts()->entries[0].text_bytes = 0u;
    posting_view_bench_content()->posts[0].text_bytes = 0u;
    view_older_seed_change(EDITORIAL_PUB_WAITS_PERSON_STATE, 1u);
    view_older_seed_after_alert(POSTING_ALERT_REJECTED_AFTER, 1u, false);
    view_older_build_both(view_older_look_rejected);
    view_older_render_text(test, POSTING_TOOL_SHOW);
    settle_at = strstr(view_older_bench.rendered, view_older_both_show);
    do_at = strstr(view_older_bench.rendered, "\ndo: ");
    CHECK(test, strstr(view_older_bench.rendered, "needs: ") < settle_at);
    CHECK(test, settle_at != NULL && do_at != NULL && settle_at < do_at);
    view_older_render_text(test, POSTING_TOOL_WAITING);
    CHECK(test, strstr(view_older_bench.rendered, "; settle first: ") != NULL);
    CHECK(test, strstr(view_older_bench.rendered, view_older_both_wait) != NULL);
}

static void view_older_check_absent(ctest_t *test) {
    view_older_render_text(test, POSTING_TOOL_SHOW);
    CHECK(test, strstr(view_older_bench.rendered, "settle first: ") == NULL);
    CHECK(test, strstr(view_older_bench.rendered, "look first: ") == NULL);
    view_older_render_text(test, POSTING_TOOL_WAITING);
    CHECK(test, strstr(view_older_bench.rendered, "settle first: ") == NULL);
    CHECK(test, strstr(view_older_bench.rendered, "look first: ") == NULL);
}

static void t_view_older_negative_cases(ctest_t *test) {
    view_older_seed_base(test);
    view_older_check_absent(test);
    view_older_seed_after_alert(POSTING_ALERT_POST_GONE, 0u, false);
    view_older_check_absent(test);
    view_older_seed_base(test);
    view_older_seed_after_alert(POSTING_ALERT_POST_GONE, 1u, true);
    view_older_check_absent(test);
    view_older_seed_base(test);
    view_older_seed_change(EDITORIAL_PUB_UNKNOWN_STATE, 1u);
    view_older_check_absent(test);
    view_older_seed_base(test);
    view_older_seed_change(EDITORIAL_PUB_WAITS_PERSON_STATE, 2u);
    view_older_check_absent(test);
    view_older_seed_base(test);
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_APPROVED_STATE;
    view_older_seed_change(EDITORIAL_PUB_WAITS_PERSON_STATE, 1u);
    view_older_seed_after_alert(POSTING_ALERT_POST_GONE, 1u, false);
    view_older_check_absent(test);
}

static void view_older_seed_own_unclear(void) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    publications_book *pubs = posting_view_bench_pubs();
    posting_content_pub *pub_copy = &posting_view_bench_content()->pubs[0];
    pubs->records[0] = (publications_record){
        .channel = 1u, .revision = 1u, .state = EDITORIAL_PUB_WAITS_PERSON_STATE,
        .reason = EDITORIAL_WAIT_UNKNOWN,
        .mode = EDITORIAL_MODE_API, .due_utc = POSTING_VIEW_SHOW_KIT_NOW + 600,
        .changed_us = POSTING_VIEW_BENCH_BASE_US};
    memcpy(pubs->records[0].post_id, entry->post_id, EDITORIAL_ID_BYTES);
    (void)publications_key(entry->post_id, 1u, 1u, pubs->records[0].pub_id);
    (void)posting_pub_index_insert(pubs->index, pubs->records[0].pub_id, 0u);
    pubs->count = 1u;
    *pub_copy = (posting_content_pub){.used = 1u, .channel = 1u, .revision = 1u,
                                      .state = EDITORIAL_PUB_UNKNOWN_STATE,
                                      .due_utc = POSTING_VIEW_SHOW_KIT_NOW + 600,
                                      .mode = POSTING_BOOK_MODE_API};
    memcpy(pub_copy->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(pub_copy->pub_id, pubs->records[0].pub_id, EDITORIAL_ID_BYTES);
}

static void t_view_older_own_resolve_suppresses_note(ctest_t *test) {
    rows_data data;
    rows_place place;
    view_older_seed_base(test);
    view_older_seed_own_unclear();
    view_older_seed_change(EDITORIAL_PUB_WAITS_PERSON_STATE, 1u);
    view_older_check_absent(test);
    CHECK(test, a1_kit_open_show(&view_older_bench, &data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("can_approve"),
                                           view_older_digits), core_str_from_cstr("0")));
}

static void t_view_older_show_missing_event_live_change(ctest_t *test) {
    rows_data data;
    rows_place place;
    core_str_t got;
    CHECK(test, a1_kit_open(&view_older_bench));
    a1_kit_seed_kind(&view_older_bench, SHOW_KIT_CHANGE_CAN_EDIT);
    posting_view_bench_content()->events[0].used = 0u;
    CHECK(test, a1_kit_open_show(&view_older_bench, &data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("can_approve"),
                                           view_older_digits), core_str_from_cstr("0")));
    memset(view_older_needs, 0, sizeof view_older_needs);
    got = rows_data_text(&data, place, core_str_from_cstr("needs"), view_older_needs);
    if (got.len < sizeof view_older_needs && got.ptr != NULL) {
        memmove(view_older_needs, got.ptr, got.len);
        view_older_needs[got.len] = '\0';
    }
    CHECK_EQ_STR(test, view_older_needs, view_older_missing_event);
    CHECK_EQ_U64(test, rows_data_text(&data, place, core_str_from_cstr("step"),
                                      view_older_step).len, 0u);
}

static void t_view_older_show_missing_event_after_refused_change(ctest_t *test) {
    rows_data data;
    rows_place place;
    CHECK(test, a1_kit_open(&view_older_bench));
    a1_kit_seed_kind(&view_older_bench, A1_KIND_FAIL_CAN_EDIT);
    posting_view_bench_content()->events[0].used = 0u;
    CHECK(test, a1_kit_open_show(&view_older_bench, &data, &place));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("can_approve"),
                                           view_older_digits), core_str_from_cstr("0")));
    CHECK(test, core_str_eq(rows_data_text(&data, place, core_str_from_cstr("needs"),
                                           view_older_needs),
                            core_str_from_cstr(view_older_missing_event)));
    CHECK_EQ_U64(test, rows_data_text(&data, place, core_str_from_cstr("step"),
                                      view_older_step).len, 0u);
}

CTEST_SUITE("posting_view_older_note",
            {"settle_alone", t_view_older_settle_alone},
            {"rejected_alone", t_view_older_rejected_alone},
            {"gone_alone", t_view_older_gone_alone},
            {"service_closed_ahead_and_begun", t_view_older_service_closed_ahead_and_begun},
            {"both_in_order", t_view_older_both_in_order},
            {"with_existing_reason_and_do", t_view_older_with_existing_reason_and_do},
            {"negative_cases", t_view_older_negative_cases},
            {"own_resolve_suppresses_note", t_view_older_own_resolve_suppresses_note},
            {"show_missing_event_live_change", t_view_older_show_missing_event_live_change},
            {"show_missing_event_after_refused_change",
             t_view_older_show_missing_event_after_refused_change})
