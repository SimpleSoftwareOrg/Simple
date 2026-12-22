#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

static calendar_event_set drafting_audit_withdraw_event(uint32_t number) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    drafting_audit_fill_id(event.event_id, number);
    return event;
}

static void drafting_audit_withdraw_seed_draft(ctest_t *test, const calendar_event_set *event,
                                               uint8_t post_id[16]) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    drafting_audit_bench_open(test);
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_event(event), EVTEST_OK);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    CHECK(test, drafting_post_id(event->event_id, 1, "en", post_id));
    drafting_bench_forget();
}

static void drafting_audit_withdraw_seed_live(ctest_t *test, const uint8_t post_id[16], uint32_t number) {
    editorial_pub_due due;
    editorial_pub_live live;
    memset(&due, 0, sizeof due);
    drafting_audit_fill_id(due.pub_id, number);
    memcpy(due.post_id, post_id, 16);
    due.revision = 1;
    due.channel = 1;
    due.mode = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_DUE, &due, sizeof due, true), EVTEST_OK);
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, due.pub_id, 16);
    live.channel = 1;
    live.actor = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_LIVE, &live, sizeof live, true), EVTEST_OK);
}

static void drafting_audit_withdraw_check(ctest_t *test, const uint8_t post_id[16], uint8_t reason,
                                          const char *note) {
    editorial_note_wanted event;
    const unsigned char *raw;
    uint32_t length = 0;
    size_t note_len = strlen(note);
    raw = drafting_bench_record(EDITORIAL_WITHDRAW_WANTED, 0, &length);
    CHECK(test, raw != NULL && length == EDITORIAL_NOTE_WANTED_BYTES + note_len);
    if (raw == NULL) return;
    memcpy(&event, raw, sizeof event);
    CHECK_EQ_MEM(test, event.post_id, 16, post_id, 16);
    CHECK_EQ_U64(test, event.revision, 1);
    CHECK_EQ_U64(test, event.reason, reason);
    CHECK_EQ_U64(test, event.actor, EDITORIAL_ORIGIN_SYSTEM);
    CHECK_EQ_U64(test, event.sender, EDITORIAL_ORIGIN_SYSTEM);
    CHECK_EQ_U64(test, event.note_bytes, note_len);
    CHECK_EQ_MEM(test, raw + sizeof event, note_len, note, note_len);
}

static void drafting_audit_withdraw_check_attention(ctest_t *test, const uint8_t post_id[16],
                                                    uint32_t number, uint8_t reason) {
    editorial_pub_attention attention;
    uint8_t expected[16];
    const unsigned char *raw;
    uint32_t length = 0;
    drafting_audit_fill_id(expected, number);
    raw = drafting_bench_record(EDITORIAL_PUB_ATTENTION_NEEDED, 0, &length);
    CHECK(test, raw != NULL && length == sizeof attention);
    if (raw == NULL) return;
    memcpy(&attention, raw, sizeof attention);
    CHECK_EQ_MEM(test, attention.pub_id, 16, expected, 16);
    CHECK_EQ_MEM(test, attention.post_id, 16, post_id, 16);
    CHECK_EQ_U64(test, attention.reason, reason);
}

static void t_cancelled_event_without_live_withdraws_cancelled(ctest_t *test) {
    calendar_event_set event = drafting_audit_withdraw_event(1);
    uint8_t post_id[16];
    drafting_audit_withdraw_seed_draft(test, &event, post_id);
    event.status = 3;
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 1);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0);
    drafting_audit_withdraw_check(test, post_id, 3, "event cancelled");
}

static void t_cancelled_event_with_live_withdraws_and_flags_attention(ctest_t *test) {
    calendar_event_set event = drafting_audit_withdraw_event(2);
    uint8_t post_id[16];
    drafting_audit_withdraw_seed_draft(test, &event, post_id);
    drafting_audit_withdraw_seed_live(test, post_id, 301);
    drafting_bench_forget();
    event.status = 3;
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 1);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    drafting_audit_withdraw_check(test, post_id, 3, "event cancelled");
    drafting_audit_withdraw_check_attention(test, post_id, 301, 3);
}

static void t_hidden_event_without_live_withdraws_removed_note_hidden(ctest_t *test) {
    calendar_event_set event = drafting_audit_withdraw_event(3);
    uint8_t post_id[16];
    drafting_audit_withdraw_seed_draft(test, &event, post_id);
    event.status = 4;
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 1);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0);
    drafting_audit_withdraw_check(test, post_id, 2, "event hidden");
}

static void t_hidden_event_with_live_emits_attention_only(ctest_t *test) {
    calendar_event_set event = drafting_audit_withdraw_event(4);
    uint8_t post_id[16];
    drafting_audit_withdraw_seed_draft(test, &event, post_id);
    drafting_audit_withdraw_seed_live(test, post_id, 304);
    drafting_bench_forget();
    event.status = 4;
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    drafting_audit_withdraw_check_attention(test, post_id, 304, 4);
}

static void t_removed_event_without_live_withdraws_removed(ctest_t *test) {
    calendar_event_set event = drafting_audit_withdraw_event(5);
    uint8_t post_id[16];
    drafting_audit_withdraw_seed_draft(test, &event, post_id);
    CHECK_EQ_I64(test, drafting_bench_remove_event(event.event_id), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 1);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0);
    drafting_audit_withdraw_check(test, post_id, 2, "event removed");
}

static void t_removed_event_with_live_withdraws_and_flags_attention(ctest_t *test) {
    calendar_event_set event = drafting_audit_withdraw_event(6);
    uint8_t post_id[16];
    drafting_audit_withdraw_seed_draft(test, &event, post_id);
    drafting_audit_withdraw_seed_live(test, post_id, 306);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_remove_event(event.event_id), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 1);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    drafting_audit_withdraw_check(test, post_id, 2, "event removed");
    drafting_audit_withdraw_check_attention(test, post_id, 306, 2);
}

CTEST_SUITE("drafting_audit_withdraw",
            {"cancelled_event_without_live_withdraws_cancelled",
             t_cancelled_event_without_live_withdraws_cancelled},
            {"cancelled_event_with_live_withdraws_and_flags_attention",
             t_cancelled_event_with_live_withdraws_and_flags_attention},
            {"hidden_event_without_live_withdraws_removed_note_hidden",
             t_hidden_event_without_live_withdraws_removed_note_hidden},
            {"hidden_event_with_live_emits_attention_only",
             t_hidden_event_with_live_emits_attention_only},
            {"removed_event_without_live_withdraws_removed",
             t_removed_event_without_live_withdraws_removed},
            {"removed_event_with_live_withdraws_and_flags_attention",
             t_removed_event_with_live_withdraws_and_flags_attention})
