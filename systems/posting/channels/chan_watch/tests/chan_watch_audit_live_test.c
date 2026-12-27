#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

static editorial_pub_live chan_watch_audit_make_live(uint32_t pub_num, uint8_t channel, uint16_t remote_bytes,
                                                     uint16_t url_bytes) {
    editorial_pub_live event;
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, pub_num);
    event.live_utc = CHAN_WATCH_BENCH_BASE_TIME_S;
    event.remote_id_bytes = remote_bytes;
    event.url_bytes = url_bytes;
    event.channel = channel;
    event.actor = EDITORIAL_PUB_ACTOR_SYSTEM;
    return event;
}

static editorial_post_withdrawn chan_watch_audit_make_withdrawn(uint32_t post_num, uint32_t revision) {
    editorial_post_withdrawn event;
    memset(&event, 0, sizeof event);
    if (post_num != 0) chan_watch_bench_make_id(event.post_id, post_num);
    event.revision = revision;
    event.reason = EDITORIAL_WITHDRAW_PERSON;
    event.actor = EDITORIAL_ORIGIN_SYSTEM;
    return event;
}

static bool chan_watch_audit_fold_live(const editorial_pub_live *event, const void *tail, uint32_t tail_len) {
    return chan_watch_audit_fold_event(CHAN_WATCH_BENCH_PUB_LIVE_KIND, event, tail, tail_len);
}

static bool chan_watch_audit_fold_withdrawn(const editorial_post_withdrawn *event) {
    return chan_watch_audit_fold_event(CHAN_WATCH_BENCH_POST_WITHDRAWN_KIND, event, NULL, 0);
}

static bool chan_watch_audit_setup_fold_channel(void) {
    if (!chan_watch_bench_open()) return false;
    return chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING);
}

static void chan_watch_audit_t_pub_live_channel_zero_refused(ctest_t *test) {
    editorial_pub_live event = chan_watch_audit_make_live(190, 0, 0, 0);
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_fold_live(&event, NULL, 0));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_pub_live_channel_17_refused(ctest_t *test) {
    editorial_pub_live event = chan_watch_audit_make_live(191, 17, 0, 0);
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_fold_live(&event, NULL, 0));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_pub_live_zero_remote_id_ignores_tail(ctest_t *test) {
    editorial_pub_live event = chan_watch_audit_make_live(192, 3, 0, 4);
    CHECK(test, chan_watch_audit_setup_fold_channel());
    CHECK(test, chan_watch_audit_fold_live(&event, "abcd", 4));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].remote_id_bytes, 0);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].remote_id[0], 0);
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_pub_live_remote_id_over_128_ignored(ctest_t *test) {
    static unsigned char tail[129];
    editorial_pub_live event = chan_watch_audit_make_live(193, 3, 129, 0);
    memset(tail, 'q', sizeof tail);
    CHECK(test, chan_watch_audit_setup_fold_channel());
    CHECK(test, chan_watch_audit_fold_live(&event, tail, sizeof tail));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].remote_id_bytes, 0);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].remote_id[0], 0);
}

static void chan_watch_audit_t_pub_live_url_over_512_ignored(ctest_t *test) {
    static unsigned char tail[517];
    editorial_pub_live event = chan_watch_audit_make_live(194, 3, 4, 513);
    memset(tail, 'u', sizeof tail);
    CHECK(test, chan_watch_audit_setup_fold_channel());
    CHECK(test, chan_watch_audit_fold_live(&event, tail, sizeof tail));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].remote_id_bytes, 0);
}

static void chan_watch_audit_t_pub_live_tail_mismatch_refused_by_layout(ctest_t *test) {
    editorial_pub_live event = chan_watch_audit_make_live(195, 3, 4, 2);
    static chan_watch_book before;
    CHECK(test, chan_watch_audit_setup_fold_channel());
    chan_watch_audit_snapshot(&before);
    CHECK(test, !chan_watch_audit_fold_live(&event, "abcde", 5));
    CHECK(test, chan_watch_audit_unchanged(&before));
}

static void chan_watch_audit_t_pub_live_remote_id_128_stored(ctest_t *test) {
    static unsigned char tail[128];
    editorial_pub_live event = chan_watch_audit_make_live(196, 3, 128, 0);
    memset(tail, 'r', sizeof tail);
    CHECK(test, chan_watch_audit_setup_fold_channel());
    CHECK(test, chan_watch_audit_fold_live(&event, tail, sizeof tail));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].remote_id_bytes, 128);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].remote_id[0], 'r');
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].remote_id[127], 'r');
}

static void chan_watch_audit_t_remote_id_128_check_ref_clamped_31(ctest_t *test) {
    static unsigned char tail[128];
    editorial_pub_live event = chan_watch_audit_make_live(197, 3, 128, 0);
    outcall_want want;
    channels_call_arg arg;
    memset(tail, 'r', sizeof tail);
    CHECK(test, chan_watch_audit_setup_fold_channel());
    CHECK(test, chan_watch_audit_fold_live(&event, tail, sizeof tail));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(599));
    CHECK(test, chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    memcpy(&arg, want.arg, sizeof arg);
    CHECK_EQ_U64(test, arg.ref_bytes, 31);
    CHECK_EQ_U64(test, arg.ref[0], 'r');
    CHECK_EQ_U64(test, arg.ref[30], 'r');
}

static void chan_watch_audit_t_pub_failed_removes_unwatched_entry(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    chan_watch_unwatched_entry list[4];
    chan_watch_bench_make_id(pub_id, 200);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(1, 1, EDITORIAL_MODE_API, EDITORIAL_CLASS_RECORD_ONLY));
    CHECK(test, chan_watch_bench_pub_live(200, 1, CHAN_WATCH_BENCH_BASE_TIME_S, "x200"));
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 1, list, 4), 1);
    CHECK(test, chan_watch_bench_pub_failed(200, 1));
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 1, list, 4), 0);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_NONE);
}

static void chan_watch_audit_t_pub_failed_unknown_id_changes_nothing(ctest_t *test) {
    editorial_pub_failed event;
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(201, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x201"));
    chan_watch_audit_snapshot(&before);
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, 999);
    event.channel = 3;
    event.actor = EDITORIAL_PUB_ACTOR_SYSTEM;
    CHECK(test, chan_watch_audit_fold_event(CHAN_WATCH_BENCH_PUB_FAILED_KIND, &event, NULL, 0));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_post_withdrawn_zero_post_id_refused(ctest_t *test) {
    editorial_post_withdrawn event = chan_watch_audit_make_withdrawn(0, 1);
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_due(220, 2201, 1, 3));
    CHECK(test, chan_watch_bench_pub_live(220, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x220"));
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_fold_withdrawn(&event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_post_withdrawn_mismatched_post_id_refused(ctest_t *test) {
    editorial_post_withdrawn event = chan_watch_audit_make_withdrawn(9999, 1);
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_due(221, 2211, 1, 3));
    CHECK(test, chan_watch_bench_pub_live(221, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x221"));
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_fold_withdrawn(&event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_post_withdrawn_mismatched_revision_refused(ctest_t *test) {
    editorial_post_withdrawn event = chan_watch_audit_make_withdrawn(2221, 1);
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_due(222, 2221, 2, 3));
    CHECK(test, chan_watch_bench_pub_live(222, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x222"));
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_fold_withdrawn(&event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_post_withdrawn_with_a_newer_draft_ends_the_watch(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    editorial_post_withdrawn event = chan_watch_audit_make_withdrawn(2231, 2);
    chan_watch_bench_make_id(pub_id, 223);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_due(223, 2231, 1, 3));
    CHECK(test, chan_watch_bench_pub_live(223, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x223"));
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_WAITING);
    CHECK(test, chan_watch_audit_fold_withdrawn(&event));
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_NONE);
}

static void chan_watch_audit_t_post_withdrawn_removes_matching_unwatched(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    editorial_post_withdrawn event = chan_watch_audit_make_withdrawn(2301, 1);
    chan_watch_unwatched_entry list[4];
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(1, 1, EDITORIAL_MODE_API, EDITORIAL_CLASS_RECORD_ONLY));
    CHECK(test, chan_watch_bench_pub_due(230, 2301, 1, 1));
    CHECK(test, chan_watch_bench_pub_live(230, 1, CHAN_WATCH_BENCH_BASE_TIME_S, "x230"));
    chan_watch_bench_make_id(pub_id, 230);
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 1, list, 4), 1);
    CHECK(test, chan_watch_audit_fold_withdrawn(&event));
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 1, list, 4), 0);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_NONE);
}

static uint8_t chan_watch_audit_state_after(ctest_t *test, uint32_t due_revision, uint32_t withdrawn_revision, uint8_t outcome_class) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    editorial_post_withdrawn event = chan_watch_audit_make_withdrawn(2401, withdrawn_revision);
    chan_watch_bench_make_id(pub_id, 240);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, outcome_class));
    CHECK(test, chan_watch_bench_pub_due(240, 2401, due_revision, 3));
    CHECK(test, chan_watch_audit_fold_withdrawn(&event));
    CHECK(test, chan_watch_bench_pub_live(240, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x240"));
    return chan_watch_of_pub(chan_watch_bench_book(), pub_id).state;
}

static void chan_watch_audit_t_post_withdrawn_before_it_is_live_is_not_watched(ctest_t *test) {
    chan_watch_unwatched_entry list[4];
    CHECK_EQ_U64(test, chan_watch_audit_state_after(test, 1, 1, EDITORIAL_CLASS_LISTING), CHAN_WATCH_STATE_NONE);
    CHECK_EQ_U64(test, chan_watch_audit_state_after(test, 1, 2, EDITORIAL_CLASS_LISTING), CHAN_WATCH_STATE_NONE);
    CHECK_EQ_U64(test, chan_watch_audit_state_after(test, 1, 0, EDITORIAL_CLASS_LISTING), CHAN_WATCH_STATE_NONE);
    CHECK_EQ_U64(test, chan_watch_audit_state_after(test, 2, 1, EDITORIAL_CLASS_LISTING), CHAN_WATCH_STATE_WAITING);
    (void)chan_watch_audit_state_after(test, 1, 1, EDITORIAL_CLASS_RECORD_ONLY);
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 3, list, 4), 0);
}

static void chan_watch_audit_t_a_new_revision_after_a_withdrawal_is_watched(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    CHECK_EQ_U64(test, chan_watch_audit_state_after(test, 1, 1, EDITORIAL_CLASS_LISTING), CHAN_WATCH_STATE_NONE);
    CHECK(test, chan_watch_bench_pub_due(241, 2401, 2, 3));
    CHECK(test, chan_watch_bench_pub_live(241, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x241"));
    chan_watch_bench_make_id(pub_id, 241);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_WAITING);
}

static uint32_t chan_watch_audit_watched_after(ctest_t *test, uint8_t actor, const char *number) {
    editorial_pub_live event = chan_watch_audit_make_live(302, 3, 7, 0);
    uint32_t watched = 0;
    event.actor = actor;
    CHECK(test, chan_watch_audit_setup_fold_channel());
    CHECK(test, chan_watch_bench_pub_due(301, 310, 1, 3) && chan_watch_bench_pub_due(302, 310, 2, 3));
    CHECK(test, chan_watch_bench_pub_due(303, 311, 1, 3));
    CHECK(test, chan_watch_bench_pub_live(301, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "live0_9"));
    CHECK(test, chan_watch_bench_pub_live(303, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "live0_8"));
    CHECK(test, chan_watch_audit_fold_live(&event, number, 7));
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        if (chan_watch_bench_book()->items[index].state != CHAN_WATCH_STATE_NONE) watched += 1u;
    }
    return watched;
}

static void chan_watch_audit_t_the_right_number_ends_the_watch_of_the_mistyped_one(ctest_t *test) {
    CHECK_EQ_U64(test, chan_watch_audit_watched_after(test, EDITORIAL_PUB_ACTOR_PERSON, "live0_2"), 2);
    CHECK_EQ_U64(test, chan_watch_audit_watched_after(test, EDITORIAL_PUB_ACTOR_PERSON, "live0_9"), 3);
    CHECK_EQ_U64(test, chan_watch_audit_watched_after(test, EDITORIAL_PUB_ACTOR_SYSTEM, "live0_2"), 3);
}

static void chan_watch_audit_setup_gone_item(ctest_t *test, uint32_t pub_num, uint32_t repeat_s) {
    channels_gone gone;
    CHECK(test, chan_watch_audit_setup_fold_channel());
    CHECK(test, chan_watch_bench_set_config(120u, repeat_s, 14u));
    CHECK(test, chan_watch_bench_pub_due(pub_num, pub_num + 100u, 3u, 3u));
    CHECK(test, chan_watch_bench_pub_live(pub_num, 3u, CHAN_WATCH_BENCH_BASE_TIME_S, "live_keep"));
    memset(&gone, 0, sizeof gone);
    chan_watch_bench_make_id(gone.pub_id, pub_num);
    gone.gone_utc = CHAN_WATCH_BENCH_BASE_TIME_S + 200;
    gone.channel = 3u;
    gone.absent_count = 2u;
    CHECK(test, chan_watch_audit_fold_event(CHANNELS_GONE, &gone, NULL, 0u));
}

static void chan_watch_audit_t_person_live_restarts_gone_with_repeat_s(ctest_t *test) {
    editorial_pub_live sys_live = chan_watch_audit_make_live(401u, 3u, 0u, 0u);
    editorial_pub_live person_live = chan_watch_audit_make_live(401u, 3u, 0u, 0u);
    static chan_watch_book preset;
    const chan_watch_item *item;
    int64_t expected_until;
    chan_watch_audit_setup_gone_item(test, 401u, 1800u);
    chan_watch_audit_snapshot(&preset);
    preset.items[0].alert_sent = 1u;
    CHECK(test, chan_watch_bench_preset(&preset));
    person_live.actor = EDITORIAL_PUB_ACTOR_PERSON;
    person_live.live_utc = CHAN_WATCH_BENCH_BASE_TIME_S + 900;
    expected_until = chan_watch_bench_book()->items[0].until_utc;
    CHECK(test, chan_watch_audit_fold_live(&sys_live, NULL, 0u));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].state, CHAN_WATCH_STATE_GONE);
    CHECK(test, chan_watch_audit_fold_live(&person_live, NULL, 0u));
    item = &chan_watch_bench_book()->items[0];
    CHECK_EQ_U64(test, item->state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, item->wait_s, 1800u);
    CHECK_EQ_U64(test, item->absent_count, 0u);
    CHECK_EQ_U64(test, item->alert_sent, 0u);
    CHECK_EQ_I64(test, item->live_utc, CHAN_WATCH_BENCH_BASE_TIME_S);
    CHECK_EQ_I64(test, item->until_utc, expected_until);
    CHECK_EQ_U64(test, item->revision, 3u);
    CHECK_EQ_U64(test, item->remote_id_bytes, 9u);
    CHECK_EQ_STR(test, item->remote_id, "live_keep");
}

static void chan_watch_audit_t_person_live_gone_over_or_unwatched_stays(ctest_t *test) {
    editorial_pub_live person_live = chan_watch_audit_make_live(402u, 3u, 0u, 0u);
    static chan_watch_book preset;
    channels_gone gone;
    person_live.actor = EDITORIAL_PUB_ACTOR_PERSON;
    chan_watch_audit_setup_gone_item(test, 402u, 1800u);
    chan_watch_audit_snapshot(&preset);
    preset.items[0].until_utc = CHAN_WATCH_BENCH_BASE_TIME_S;
    CHECK(test, chan_watch_bench_preset(&preset));
    CHECK(test, chan_watch_audit_fold_live(&person_live, NULL, 0u));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].state, CHAN_WATCH_STATE_GONE);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3u, 3u, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(403u, 3u, CHAN_WATCH_BENCH_BASE_TIME_S, "live_wait"));
    person_live = chan_watch_audit_make_live(403u, 3u, 0u, 0u);
    person_live.actor = EDITORIAL_PUB_ACTOR_PERSON;
    CHECK(test, chan_watch_audit_fold_live(&person_live, NULL, 0u));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].wait_s, 600u);
    memset(&gone, 0, sizeof gone);
    chan_watch_bench_make_id(gone.pub_id, 403u);
    gone.gone_utc = CHAN_WATCH_BENCH_BASE_TIME_S + 200;
    gone.channel = 3u;
    gone.absent_count = 2u;
    CHECK(test, chan_watch_audit_fold_event(CHANNELS_GONE, &gone, NULL, 0u));
    CHECK(test, chan_watch_bench_add_channel(3u, 3u, EDITORIAL_MODE_MANUAL, EDITORIAL_CLASS_MANUAL));
    CHECK(test, chan_watch_audit_fold_live(&person_live, NULL, 0u));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].state, CHAN_WATCH_STATE_GONE);
}

static void chan_watch_audit_t_person_live_rejected_after_and_confirmed_stay(ctest_t *test) {
    editorial_pub_live person_live = chan_watch_audit_make_live(404u, 3u, 0u, 0u);
    static chan_watch_book preset;
    person_live.actor = EDITORIAL_PUB_ACTOR_PERSON;
    CHECK(test, chan_watch_audit_setup_fold_channel());
    CHECK(test, chan_watch_bench_pub_live(404u, 3u, CHAN_WATCH_BENCH_BASE_TIME_S, "live_conf"));
    chan_watch_audit_snapshot(&preset);
    preset.items[0].state = CHAN_WATCH_STATE_CONFIRMED;
    preset.items[0].wait_s = 777u;
    CHECK(test, chan_watch_bench_preset(&preset));
    CHECK(test, chan_watch_audit_fold_live(&person_live, NULL, 0u));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].state, CHAN_WATCH_STATE_CONFIRMED);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].wait_s, 777u);
    preset.items[0].state = CHAN_WATCH_STATE_REJECTED_AFTER;
    preset.items[0].wait_s = 0u;
    CHECK(test, chan_watch_bench_preset(&preset));
    CHECK(test, chan_watch_audit_fold_live(&person_live, NULL, 0u));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].state, CHAN_WATCH_STATE_REJECTED_AFTER);
}

CTEST_SUITE("chan_watch_audit_live",
            {"person_live_restarts_gone_with_repeat_s", chan_watch_audit_t_person_live_restarts_gone_with_repeat_s},
            {"person_live_gone_over_or_unwatched_stays", chan_watch_audit_t_person_live_gone_over_or_unwatched_stays},
            {"person_live_rejected_after_and_confirmed_stay",
             chan_watch_audit_t_person_live_rejected_after_and_confirmed_stay},
            {"post_withdrawn_before_it_is_live_is_not_watched", chan_watch_audit_t_post_withdrawn_before_it_is_live_is_not_watched},
            {"a_new_revision_after_a_withdrawal_is_watched", chan_watch_audit_t_a_new_revision_after_a_withdrawal_is_watched},
            {"pub_live_channel_zero_refused", chan_watch_audit_t_pub_live_channel_zero_refused},
            {"pub_live_channel_17_refused", chan_watch_audit_t_pub_live_channel_17_refused},
            {"pub_live_zero_remote_id_ignores_tail", chan_watch_audit_t_pub_live_zero_remote_id_ignores_tail},
            {"pub_live_remote_id_over_128_ignored", chan_watch_audit_t_pub_live_remote_id_over_128_ignored},
            {"pub_live_url_over_512_ignored", chan_watch_audit_t_pub_live_url_over_512_ignored},
            {"pub_live_tail_mismatch_refused_by_layout", chan_watch_audit_t_pub_live_tail_mismatch_refused_by_layout},
            {"pub_live_remote_id_128_stored", chan_watch_audit_t_pub_live_remote_id_128_stored},
            {"remote_id_128_check_ref_clamped_31", chan_watch_audit_t_remote_id_128_check_ref_clamped_31},
            {"the_right_number_ends_the_watch_of_the_mistyped_one", chan_watch_audit_t_the_right_number_ends_the_watch_of_the_mistyped_one},
            {"pub_failed_removes_unwatched_entry", chan_watch_audit_t_pub_failed_removes_unwatched_entry},
            {"pub_failed_unknown_id_changes_nothing", chan_watch_audit_t_pub_failed_unknown_id_changes_nothing},
            {"post_withdrawn_zero_post_id_refused", chan_watch_audit_t_post_withdrawn_zero_post_id_refused},
            {"post_withdrawn_mismatched_post_id_refused", chan_watch_audit_t_post_withdrawn_mismatched_post_id_refused},
            {"post_withdrawn_mismatched_revision_refused", chan_watch_audit_t_post_withdrawn_mismatched_revision_refused},
            {"post_withdrawn_with_a_newer_draft_ends_the_watch", chan_watch_audit_t_post_withdrawn_with_a_newer_draft_ends_the_watch},
            {"post_withdrawn_removes_matching_unwatched", chan_watch_audit_t_post_withdrawn_removes_matching_unwatched})
