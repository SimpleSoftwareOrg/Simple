#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

static calendar_event_set drafting_audit_change_event(uint32_t number) {
    calendar_event_set event = {.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                .end_utc = DRAFTING_BENCH_START_UTC + 96400,
                                .brand = 1, .status = 1, .kind = 0};
    drafting_audit_fill_id(event.event_id, number);
    return event;
}

static void drafting_audit_change_route(ctest_t *test, uint8_t channel) {
    drafting_bench_route route = {.route_id = 1, .channel = channel, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    CHECK_EQ_I64(test, drafting_bench_enable_channel(channel, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
}

static void drafting_audit_change_seed_draft(ctest_t *test, const calendar_event_set *event,
                                             uint8_t post_id[16]) {
    drafting_audit_bench_open(test);
    drafting_audit_change_route(test, 1);
    CHECK_EQ_I64(test, drafting_bench_put_event(event), EVTEST_OK);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    CHECK(test, drafting_post_id(event->event_id, 1, "en", post_id));
    drafting_bench_forget();
}

static void drafting_audit_change_seed_live(ctest_t *test, const uint8_t post_id[16],
                                            uint32_t number, uint32_t revision) {
    editorial_pub_due due;
    editorial_pub_live live;
    memset(&due, 0, sizeof due);
    drafting_audit_fill_id(due.pub_id, number);
    memcpy(due.post_id, post_id, 16);
    due.revision = revision;
    due.channel = 1;
    due.mode = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_DUE, &due, sizeof due, true), EVTEST_OK);
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, due.pub_id, 16);
    live.channel = 1;
    live.actor = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_LIVE, &live, sizeof live, true), EVTEST_OK);
}

static void drafting_audit_change_fold_stale(ctest_t *test, const uint8_t post_id[16], uint32_t revision) {
    editorial_post_stale stale;
    memset(&stale, 0, sizeof stale);
    memcpy(stale.post_id, post_id, 16);
    stale.revision = revision;
    stale.reason = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_STALE, &stale, sizeof stale, true), EVTEST_OK);
}

static void drafting_audit_change_fold_approved(ctest_t *test, const uint8_t post_id[16], uint32_t revision) {
    editorial_post_approved approved;
    memset(&approved, 0, sizeof approved);
    memcpy(approved.post_id, post_id, 16);
    approved.revision = revision;
    approved.person = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved, true), EVTEST_OK);
}

static void drafting_audit_change_fold_scheduled(ctest_t *test, const uint8_t post_id[16], uint32_t revision) {
    editorial_post_scheduled scheduled;
    memset(&scheduled, 0, sizeof scheduled);
    memcpy(scheduled.post_id, post_id, 16);
    scheduled.revision = revision;
    scheduled.channel = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_SCHEDULED, &scheduled, sizeof scheduled, true),
                 EVTEST_OK);
}

static void drafting_audit_change_fold_rejected(ctest_t *test, const uint8_t post_id[16], uint32_t revision) {
    editorial_post_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    memcpy(rejected.post_id, post_id, 16);
    rejected.revision = revision;
    rejected.reason = 1;
    rejected.actor = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_REJECTED, &rejected, sizeof rejected, true), EVTEST_OK);
}

static void drafting_audit_change_fold_withdrawn(ctest_t *test, const uint8_t post_id[16], uint32_t revision) {
    editorial_post_withdrawn withdrawn;
    memset(&withdrawn, 0, sizeof withdrawn);
    memcpy(withdrawn.post_id, post_id, 16);
    withdrawn.revision = revision;
    withdrawn.reason = 3;
    withdrawn.actor = 1;
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_WITHDRAWN, &withdrawn, sizeof withdrawn, true),
                 EVTEST_OK);
}

static void drafting_audit_change_check_attention(ctest_t *test, uint8_t reason, uint32_t pub_number) {
    editorial_pub_attention attention;
    uint8_t expected[16];
    const unsigned char *raw;
    uint32_t length = 0;
    drafting_audit_fill_id(expected, pub_number);
    raw = drafting_bench_record(EDITORIAL_PUB_ATTENTION_NEEDED, 0, &length);
    CHECK(test, raw != NULL && length == sizeof attention);
    if (raw == NULL) return;
    memcpy(&attention, raw, sizeof attention);
    CHECK_EQ_U64(test, attention.reason, reason);
    CHECK_EQ_MEM(test, attention.pub_id, 16, expected, 16);
}

static void drafting_audit_change_fold_attention(ctest_t *test) {
    editorial_pub_attention attention;
    const unsigned char *raw;
    uint32_t length = 0;
    raw = drafting_bench_record(EDITORIAL_PUB_ATTENTION_NEEDED, 0, &length);
    CHECK(test, raw != NULL && length == sizeof attention);
    if (raw == NULL) return;
    memcpy(&attention, raw, sizeof attention);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention, true),
                 EVTEST_OK);
}

static void t_changed_live_post_emits_attention_reason_changed(ctest_t *test) {
    calendar_event_set event = drafting_audit_change_event(1);
    static const drafting_bench_content content = {.description_en = "Changed live body"};
    drafting_bench_draft_view edit_view;
    uint8_t post_id[16];
    drafting_audit_change_seed_draft(test, &event, post_id);
    drafting_audit_change_seed_live(test, post_id, 77, 1);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    drafting_audit_change_check_attention(test, 1, 77);
    CHECK_EQ_U64(test, drafting_live_changed_count(drafting_bench_state(), drafting_bench_places()), 1);
    CHECK(test, !drafting_bench_read_draft(EDITORIAL_EDIT_WANTED, 0, &edit_view));
}

static void t_changed_withdrawn_post_that_is_online_asks_nobody(ctest_t *test) {
    calendar_event_set event = drafting_audit_change_event(1);
    drafting_bench_content content = {.description_en = "Changed live body"};
    uint8_t post_id[16];
    drafting_audit_change_seed_draft(test, &event, post_id);
    drafting_audit_change_seed_live(test, post_id, 77, 1);
    drafting_audit_change_fold_withdrawn(test, post_id, 1);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0);
    CHECK_EQ_U64(test, drafting_live_changed_count(drafting_bench_state(), drafting_bench_places()), 0);
}

static void t_changed_stale_post_gets_edit_wanted(ctest_t *test) {
    calendar_event_set event = drafting_audit_change_event(2);
    drafting_bench_content content = {.description_en = "Changed stale body"};
    drafting_bench_draft_view edit_view;
    uint8_t post_id[16];
    drafting_audit_change_seed_draft(test, &event, post_id);
    drafting_audit_change_fold_stale(test, post_id, 1);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 1);
    CHECK(test, drafting_bench_read_draft(EDITORIAL_EDIT_WANTED, 0, &edit_view));
    CHECK_EQ_U64(test, edit_view.req.revision, 2);
}

static void t_changed_rejected_post_gets_edit_wanted(ctest_t *test) {
    calendar_event_set event = drafting_audit_change_event(3);
    drafting_bench_content content = {.description_en = "Changed rejected body"};
    uint8_t post_id[16];
    drafting_audit_change_seed_draft(test, &event, post_id);
    drafting_audit_change_fold_rejected(test, post_id, 1);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 1);
}

static void t_changed_scheduled_post_gets_stale_wanted(ctest_t *test) {
    calendar_event_set event = drafting_audit_change_event(4);
    drafting_bench_content content = {.description_en = "Changed scheduled body"};
    editorial_stale_wanted stale;
    const unsigned char *raw;
    uint32_t length = 0;
    uint8_t post_id[16];
    drafting_audit_change_seed_draft(test, &event, post_id);
    drafting_audit_change_fold_approved(test, post_id, 1);
    drafting_audit_change_fold_scheduled(test, post_id, 1);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_content(event.event_id, &content), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 1);
    raw = drafting_bench_record(EDITORIAL_STALE_WANTED, 0, &length);
    CHECK(test, raw != NULL && length == sizeof stale);
    if (raw != NULL) {
        memcpy(&stale, raw, sizeof stale);
        CHECK_EQ_U64(test, stale.reason, 1);
    }
}

static void t_same_cancel_twice_after_folding_emits_once(ctest_t *test) {
    calendar_event_set event = drafting_audit_change_event(5);
    uint8_t post_id[16];
    drafting_audit_change_seed_draft(test, &event, post_id);
    drafting_audit_change_seed_live(test, post_id, 78, 1);
    drafting_bench_forget();
    event.status = 3;
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 1);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    drafting_audit_change_fold_attention(test);
    drafting_audit_change_fold_withdrawn(test, post_id, 1);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 0);
}

static void t_published_event_for_off_or_unset_channel_emits_no_draft(ctest_t *test) {
    calendar_event_set event = drafting_audit_change_event(6);
    drafting_bench_route route_two = {.route_id = 1, .channel = 2, .brand = 1, .kind_mask = 1,
                                      .enabled = 1, .lang = "en"};
    drafting_bench_route route_three = {.route_id = 2, .channel = 3, .brand = 1, .kind_mask = 1,
                                        .enabled = 1, .lang = "en"};
    drafting_bench_draft_view view;
    drafting_audit_bench_open(test);
    CHECK_EQ_I64(test, drafting_bench_enable_channel(2, 0, "two"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route_two), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route_three), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_enable_channel(2, 1, "two"), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_state()->wake_s, 1);
    CHECK_EQ_I64(test, drafting_bench_tick(DRAFTING_BENCH_START_UTC), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1);
    CHECK(test, drafting_bench_read_draft(EDITORIAL_DRAFT_WANTED, 0, &view));
    CHECK_EQ_U64(test, view.req.channel, 2);
}

static void t_same_route_and_channel_twice_no_duplicate_draft(ctest_t *test) {
    calendar_event_set event = drafting_audit_change_event(7);
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    drafting_audit_bench_open(test);
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_I64(test, drafting_bench_tick(DRAFTING_BENCH_START_UTC), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
}

static void t_same_remove_twice_after_folding_emits_once(ctest_t *test) {
    calendar_event_set event = drafting_audit_change_event(8);
    uint8_t post_id[16];
    drafting_audit_change_seed_draft(test, &event, post_id);
    CHECK_EQ_I64(test, drafting_bench_remove_event(event.event_id), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 1);
    drafting_audit_change_fold_withdrawn(test, post_id, 1);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_remove_event(event.event_id), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), 0);
}

CTEST_SUITE("drafting_audit_change",
            {"changed_live_post_emits_attention_reason_changed",
             t_changed_live_post_emits_attention_reason_changed},
            {"changed_withdrawn_post_that_is_online_asks_nobody", t_changed_withdrawn_post_that_is_online_asks_nobody},
            {"changed_stale_post_gets_edit_wanted", t_changed_stale_post_gets_edit_wanted},
            {"changed_rejected_post_gets_edit_wanted", t_changed_rejected_post_gets_edit_wanted},
            {"changed_scheduled_post_gets_stale_wanted", t_changed_scheduled_post_gets_stale_wanted},
            {"same_cancel_twice_after_folding_emits_once",
             t_same_cancel_twice_after_folding_emits_once},
            {"published_event_for_off_or_unset_channel_emits_no_draft",
             t_published_event_for_off_or_unset_channel_emits_no_draft},
            {"same_route_and_channel_twice_no_duplicate_draft",
             t_same_route_and_channel_twice_no_duplicate_draft},
            {"same_remove_twice_after_folding_emits_once",
             t_same_remove_twice_after_folding_emits_once})
