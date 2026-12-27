#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"

static pub_marks_state pub_marks_fold_state;
static pub_marks_state pub_marks_fold_other;

static void pub_marks_fold_id(uint8_t out_id[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num) {
    memset(out_id, 0, EDITORIAL_ID_BYTES);
    out_id[0] = tag;
    out_id[12] = (uint8_t)(num >> 24);
    out_id[13] = (uint8_t)(num >> 16);
    out_id[14] = (uint8_t)(num >> 8);
    out_id[15] = (uint8_t)num;
}

static channels_gone pub_marks_fold_make(uint32_t num, uint8_t channel, int64_t gone_utc) {
    channels_gone event;
    memset(&event, 0, sizeof event);
    pub_marks_fold_id(event.pub_id, 0x30u, num);
    event.gone_utc = gone_utc;
    event.channel = channel;
    event.step = 1u;
    event.absent_count = 2u;
    return event;
}

static ev_head pub_marks_fold_head(uint16_t kind, uint32_t len) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = len;
    return head;
}

static bool pub_marks_fold_add(pub_marks_state *state, const channels_gone *event) {
    ev_head head = pub_marks_fold_head(CHANNELS_GONE, (uint32_t)sizeof *event);
    return pub_marks_fold(state, &head, event);
}

static void t_pub_marks_fold_stores_gone_time(ctest_t *test) {
    channels_gone event = pub_marks_fold_make(1u, 3u, 12345);
    const pub_marks_record *record;
    pub_marks_init(&pub_marks_fold_state);
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &event));
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 1u);
    CHECK_EQ_U64(test, pub_marks_ignored(&pub_marks_fold_state), 0u);
    record = pub_marks_find(&pub_marks_fold_state, event.pub_id, 3u);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_I64(test, record->gone_utc, 12345);
    CHECK_EQ_U64(test, record->channel, 3u);
    CHECK_EQ_U64(test, record->used, 1u);
    CHECK(test, memcmp(record->pub_id, event.pub_id, EDITORIAL_ID_BYTES) == 0);
    CHECK(test, pub_marks_at(&pub_marks_fold_state, 0u) == record);
}

static void t_pub_marks_duplicate_keeps_first_time(ctest_t *test) {
    channels_gone first = pub_marks_fold_make(2u, 4u, 1000);
    channels_gone second = pub_marks_fold_make(2u, 4u, 9000);
    const pub_marks_record *record;
    pub_marks_init(&pub_marks_fold_state);
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &first));
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &second));
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 1u);
    CHECK_EQ_U64(test, pub_marks_ignored(&pub_marks_fold_state), 0u);
    record = pub_marks_find(&pub_marks_fold_state, first.pub_id, 4u);
    CHECK(test, record != NULL);
    if (record != NULL) CHECK_EQ_I64(test, record->gone_utc, 1000);
}

static void t_pub_marks_same_id_other_channel_is_distinct(ctest_t *test) {
    channels_gone first = pub_marks_fold_make(3u, 5u, 1000);
    channels_gone second = pub_marks_fold_make(3u, 6u, 2000);
    pub_marks_init(&pub_marks_fold_state);
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &first));
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &second));
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 2u);
    CHECK_EQ_I64(test, pub_marks_find(&pub_marks_fold_state, first.pub_id, 5u)->gone_utc, 1000);
    CHECK_EQ_I64(test, pub_marks_find(&pub_marks_fold_state, first.pub_id, 6u)->gone_utc, 2000);
}

static void t_pub_marks_present_again_keeps_gone(ctest_t *test) {
    channels_gone gone = pub_marks_fold_make(4u, 7u, 3000);
    channels_confirmed confirmed;
    ev_head head;
    pub_marks_init(&pub_marks_fold_state);
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &gone));
    memset(&confirmed, 0, sizeof confirmed);
    memcpy(confirmed.pub_id, gone.pub_id, EDITORIAL_ID_BYTES);
    confirmed.channel = 7u;
    confirmed.confirmed_utc = 4000;
    head = pub_marks_fold_head(CHANNELS_CONFIRMED, (uint32_t)sizeof confirmed);
    CHECK(test, !pub_marks_fold(&pub_marks_fold_state, &head, &confirmed));
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 1u);
    CHECK_EQ_U64(test, pub_marks_ignored(&pub_marks_fold_state), 1u);
    CHECK_EQ_I64(test, pub_marks_find(&pub_marks_fold_state, gone.pub_id, 7u)->gone_utc, 3000);
}

static void t_pub_marks_invalid_fields_are_ignored(ctest_t *test) {
    channels_gone good = pub_marks_fold_make(5u, 2u, 5000);
    channels_gone bad;
    ev_head head;
    pub_marks_init(&pub_marks_fold_state);
    head = pub_marks_fold_head(CHANNELS_GONE, 31u);
    CHECK(test, !pub_marks_fold(&pub_marks_fold_state, &head, &good));
    bad = good; bad.channel = 0u;
    CHECK(test, !pub_marks_fold_add(&pub_marks_fold_state, &bad));
    bad = good; bad.channel = 17u;
    CHECK(test, !pub_marks_fold_add(&pub_marks_fold_state, &bad));
    bad = good; bad.absent_count = 0u;
    CHECK(test, !pub_marks_fold_add(&pub_marks_fold_state, &bad));
    bad = good; bad.absent_count = 17u;
    CHECK(test, !pub_marks_fold_add(&pub_marks_fold_state, &bad));
    bad = good; bad.reserved[0] = 1u;
    CHECK(test, !pub_marks_fold_add(&pub_marks_fold_state, &bad));
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 0u);
    CHECK_EQ_U64(test, pub_marks_ignored(&pub_marks_fold_state), 6u);
}

static void t_pub_marks_zero_id_is_ignored(ctest_t *test) {
    channels_gone bad = pub_marks_fold_make(6u, 2u, 6000);
    memset(bad.pub_id, 0, EDITORIAL_ID_BYTES);
    pub_marks_init(&pub_marks_fold_state);
    CHECK(test, !pub_marks_fold_add(&pub_marks_fold_state, &bad));
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 0u);
    CHECK_EQ_U64(test, pub_marks_ignored(&pub_marks_fold_state), 1u);
}

static void t_pub_marks_capacity_drops_extra(ctest_t *test) {
    channels_gone event;
    channels_gone extra;
    pub_marks_init(&pub_marks_fold_state);
    for (uint32_t num = 1u; num <= 4096u; num++) {
        event = pub_marks_fold_make(num, (uint8_t)(1u + (num % 16u)), (int64_t)num * 10);
        CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &event));
    }
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 4096u);
    CHECK_EQ_U64(test, pub_marks_ignored(&pub_marks_fold_state), 0u);
    extra = pub_marks_fold_make(4097u, 1u, 99999);
    CHECK(test, !pub_marks_fold_add(&pub_marks_fold_state, &extra));
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 4096u);
    CHECK_EQ_U64(test, pub_marks_ignored(&pub_marks_fold_state), 1u);
    CHECK(test, pub_marks_at(&pub_marks_fold_state, 4096u) == NULL);
}

static void t_pub_marks_replay_folds_the_same_state(ctest_t *test) {
    channels_gone event;
    pub_marks_init(&pub_marks_fold_state);
    pub_marks_init(&pub_marks_fold_other);
    for (uint32_t num = 1u; num <= 64u; num++) {
        event = pub_marks_fold_make(num, (uint8_t)(1u + (num % 16u)), (int64_t)num * 100);
        CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &event));
        CHECK(test, pub_marks_fold_add(&pub_marks_fold_other, &event));
    }
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 64u);
    CHECK(test, memcmp(&pub_marks_fold_state, &pub_marks_fold_other, sizeof pub_marks_fold_other) == 0);
}

static bool pub_marks_fold_live_event(pub_marks_state *state, const editorial_pub_live *event, uint32_t len) {
    ev_head head = pub_marks_fold_head(EDITORIAL_PUB_LIVE, len);
    return pub_marks_fold(state, &head, event);
}

static editorial_pub_live pub_marks_fold_make_live(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel,
                                                   uint8_t actor) {
    editorial_pub_live event;
    memset(&event, 0, sizeof event);
    memcpy(event.pub_id, pub_id, EDITORIAL_ID_BYTES);
    event.channel = channel;
    event.actor = actor;
    return event;
}

static void pub_marks_fold_check_absent(ctest_t *test, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    int64_t out_utc = 0;
    CHECK(test, pub_marks_find(&pub_marks_fold_state, pub_id, channel) == NULL);
    CHECK(test, !pub_marks_gone_utc(&pub_marks_fold_state, pub_id, channel, &out_utc));
    CHECK(test, !pub_marks_service_has_no(&pub_marks_fold_state, pub_id, channel));
    CHECK(test, pub_marks_at(&pub_marks_fold_state, 0u) == NULL);
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 1u);
}

static void t_pub_marks_only_a_person_live_clears(ctest_t *test) {
    channels_gone gone = pub_marks_fold_make(9u, 3u, 5000);
    editorial_pub_live sys_live = pub_marks_fold_make_live(gone.pub_id, 3u, EDITORIAL_PUB_ACTOR_SYSTEM);
    editorial_pub_live worker_live = pub_marks_fold_make_live(gone.pub_id, 3u, EDITORIAL_PUB_ACTOR_WORKER);
    editorial_pub_live person_live = pub_marks_fold_make_live(gone.pub_id, 3u, EDITORIAL_PUB_ACTOR_PERSON);
    int64_t out_utc = 0;
    gone.absent_count = 3u;
    pub_marks_init(&pub_marks_fold_state);
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &gone));
    CHECK(test, pub_marks_service_has_no(&pub_marks_fold_state, gone.pub_id, 3u));
    CHECK(test, pub_marks_fold_live_event(&pub_marks_fold_state, &sys_live, EDITORIAL_PUB_LIVE_BYTES));
    CHECK(test, pub_marks_fold_live_event(&pub_marks_fold_state, &worker_live, EDITORIAL_PUB_LIVE_BYTES));
    CHECK(test, pub_marks_gone_utc(&pub_marks_fold_state, gone.pub_id, 3u, &out_utc));
    CHECK_EQ_I64(test, out_utc, 5000);
    CHECK(test, pub_marks_fold_live_event(&pub_marks_fold_state, &person_live, EDITORIAL_PUB_LIVE_BYTES));
    pub_marks_fold_check_absent(test, gone.pub_id, 3u);
    CHECK(test, pub_marks_fold_live_event(&pub_marks_fold_state, &person_live, EDITORIAL_PUB_LIVE_BYTES));
    CHECK(test, pub_marks_find(&pub_marks_fold_state, gone.pub_id, 3u) == NULL);
}

static void pub_marks_fold_nobody_saw(ctest_t *test, const uint8_t *pub_id, uint8_t channel) {
    CHECK(test, pub_marks_seen(&pub_marks_fold_state, pub_id, channel) == NULL);
}

static void pub_marks_fold_word(ctest_t *test, const editorial_pub_live *live) {
    const ev_head head = {.kind = EDITORIAL_PUB_LIVE, .len = EDITORIAL_PUB_LIVE_BYTES, .time_us = 6000999999};
    CHECK(test, pub_marks_fold(&pub_marks_fold_state, &head, live));
}

static void t_pub_marks_keeps_who_saw_it_and_when(ctest_t *test) {
    channels_gone gone = pub_marks_fold_make(9u, 3u, 5000);
    editorial_pub_live live = pub_marks_fold_make_live(gone.pub_id, 3u, EDITORIAL_PUB_ACTOR_PERSON);
    const pub_marks_record *seen;
    live.person = 31u;
    pub_marks_init(&pub_marks_fold_state);
    pub_marks_fold_word(test, &live);
    pub_marks_fold_nobody_saw(test, gone.pub_id, 3u);
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &gone));
    pub_marks_fold_nobody_saw(test, gone.pub_id, 3u);
    pub_marks_fold_word(test, &live);
    seen = pub_marks_seen(&pub_marks_fold_state, gone.pub_id, 3u);
    CHECK(test, seen != NULL && seen->seen_by == 31u && seen->seen_utc == 6000);
    pub_marks_fold_nobody_saw(test, gone.pub_id, 4u);
    CHECK(test, pub_marks_seen(NULL, gone.pub_id, 3u) == NULL);
    pub_marks_fold_nobody_saw(test, NULL, 3u);
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &gone));
    pub_marks_fold_nobody_saw(test, gone.pub_id, 3u);
}

static void t_pub_marks_later_gone_restores_mark(ctest_t *test) {
    channels_gone first = pub_marks_fold_make(10u, 4u, 2000);
    channels_gone second = pub_marks_fold_make(10u, 4u, 8000);
    editorial_pub_live live = pub_marks_fold_make_live(first.pub_id, 4u, EDITORIAL_PUB_ACTOR_PERSON);
    const pub_marks_record *record;
    pub_marks_init(&pub_marks_fold_state);
    first.absent_count = 3u;
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &first));
    CHECK(test, pub_marks_fold_live_event(&pub_marks_fold_state, &live, EDITORIAL_PUB_LIVE_BYTES));
    CHECK(test, pub_marks_find(&pub_marks_fold_state, first.pub_id, 4u) == NULL);
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &second));
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 1u);
    record = pub_marks_find(&pub_marks_fold_state, first.pub_id, 4u);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_I64(test, record->gone_utc, 8000);
    CHECK_EQ_U64(test, record->is_certain, 0u);
    CHECK(test, !pub_marks_service_has_no(&pub_marks_fold_state, first.pub_id, 4u));
}

static void t_pub_marks_live_invalid_and_full_table(ctest_t *test) {
    channels_gone event = pub_marks_fold_make(1u, 2u, 10);
    editorial_pub_live bad = pub_marks_fold_make_live(event.pub_id, 2u, EDITORIAL_PUB_ACTOR_PERSON);
    pub_marks_init(&pub_marks_fold_state);
    CHECK(test, !pub_marks_fold_live_event(&pub_marks_fold_state, &bad, EDITORIAL_PUB_LIVE_BYTES - 1u));
    CHECK(test, !pub_marks_fold_live_event(&pub_marks_fold_state, &bad, EDITORIAL_PUB_LIVE_BYTES + 1u));
    bad.channel = 0u;
    CHECK(test, !pub_marks_fold_live_event(&pub_marks_fold_state, &bad, EDITORIAL_PUB_LIVE_BYTES));
    bad.channel = 2u;
    memset(bad.pub_id, 0, EDITORIAL_ID_BYTES);
    CHECK(test, !pub_marks_fold_live_event(&pub_marks_fold_state, &bad, EDITORIAL_PUB_LIVE_BYTES));
    CHECK_EQ_U64(test, pub_marks_ignored(&pub_marks_fold_state), 4u);
    for (uint32_t num = 1u; num <= 4096u; num++) {
        event = pub_marks_fold_make(num, (uint8_t)(1u + (num % 16u)), (int64_t)num * 10);
        CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &event));
    }
    bad = pub_marks_fold_make_live(event.pub_id, event.channel, EDITORIAL_PUB_ACTOR_PERSON);
    CHECK(test, pub_marks_fold_live_event(&pub_marks_fold_state, &bad, EDITORIAL_PUB_LIVE_BYTES));
    CHECK(test, pub_marks_find(&pub_marks_fold_state, event.pub_id, event.channel) == NULL);
    event.gone_utc = 99999;
    CHECK(test, pub_marks_fold_add(&pub_marks_fold_state, &event));
    CHECK_EQ_I64(test, pub_marks_find(&pub_marks_fold_state, event.pub_id, event.channel)->gone_utc, 99999);
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_fold_state), 4096u);
}

CTEST_SUITE("pub_marks_fold",
            {"stores_gone_time", t_pub_marks_fold_stores_gone_time},
            {"duplicate_keeps_first_time", t_pub_marks_duplicate_keeps_first_time},
            {"same_id_other_channel_is_distinct", t_pub_marks_same_id_other_channel_is_distinct},
            {"present_again_keeps_gone", t_pub_marks_present_again_keeps_gone},
            {"invalid_fields_are_ignored", t_pub_marks_invalid_fields_are_ignored},
            {"zero_id_is_ignored", t_pub_marks_zero_id_is_ignored},
            {"capacity_drops_extra", t_pub_marks_capacity_drops_extra},
            {"replay_folds_the_same_state", t_pub_marks_replay_folds_the_same_state},
            {"only_a_person_live_clears", t_pub_marks_only_a_person_live_clears},
            {"keeps_who_saw_it_and_when", t_pub_marks_keeps_who_saw_it_and_when},
            {"later_gone_restores_mark", t_pub_marks_later_gone_restores_mark},
            {"live_invalid_and_full_table", t_pub_marks_live_invalid_and_full_table})
