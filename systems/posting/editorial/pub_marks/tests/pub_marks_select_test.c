#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"

static pub_marks_state pub_marks_select_state;

static void pub_marks_select_id(uint8_t out_id[EDITORIAL_ID_BYTES], uint32_t num) {
    memset(out_id, 0, EDITORIAL_ID_BYTES);
    out_id[0] = 0x30u;
    out_id[12] = (uint8_t)(num >> 24);
    out_id[13] = (uint8_t)(num >> 16);
    out_id[14] = (uint8_t)(num >> 8);
    out_id[15] = (uint8_t)num;
}

static bool pub_marks_select_add(pub_marks_state *state, uint32_t num, uint8_t channel, int64_t gone_utc) {
    channels_gone event;
    ev_head head;
    memset(&event, 0, sizeof event);
    memset(&head, 0, sizeof head);
    pub_marks_select_id(event.pub_id, num);
    event.gone_utc = gone_utc;
    event.channel = channel;
    event.step = 1u;
    event.absent_count = 2u;
    head.kind = CHANNELS_GONE;
    head.len = (uint32_t)sizeof event;
    return pub_marks_fold(state, &head, &event);
}

static void t_pub_marks_select_empty_and_null_are_safe(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    int64_t gone_utc = 77;
    pub_marks_select_id(pub_id, 1u);
    pub_marks_init(&pub_marks_select_state);
    CHECK_EQ_U64(test, pub_marks_count(NULL), 0u);
    CHECK_EQ_U64(test, pub_marks_ignored(NULL), 0u);
    CHECK(test, pub_marks_at(NULL, 0u) == NULL);
    CHECK(test, pub_marks_at(&pub_marks_select_state, 0u) == NULL);
    CHECK(test, pub_marks_find(NULL, pub_id, 1u) == NULL);
    CHECK(test, pub_marks_find(&pub_marks_select_state, pub_id, 1u) == NULL);
    CHECK(test, !pub_marks_gone_utc(&pub_marks_select_state, pub_id, 1u, &gone_utc));
    CHECK_EQ_I64(test, gone_utc, 77);
    pub_marks_init(NULL);
    CHECK(test, !pub_marks_fold(NULL, NULL, NULL));
}

static void t_pub_marks_select_rejects_bad_arguments(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    int64_t gone_utc = 0;
    pub_marks_select_id(pub_id, 2u);
    pub_marks_init(&pub_marks_select_state);
    CHECK(test, pub_marks_select_add(&pub_marks_select_state, 2u, 3u, 42));
    CHECK(test, pub_marks_find(&pub_marks_select_state, NULL, 3u) == NULL);
    CHECK(test, pub_marks_find(&pub_marks_select_state, pub_id, 0u) == NULL);
    CHECK(test, pub_marks_find(&pub_marks_select_state, pub_id, 17u) == NULL);
    CHECK(test, pub_marks_find(&pub_marks_select_state, pub_id, 4u) == NULL);
    CHECK(test, pub_marks_find(&pub_marks_select_state, pub_id, 3u) != NULL);
    CHECK(test, pub_marks_gone_utc(&pub_marks_select_state, pub_id, 3u, &gone_utc));
    CHECK_EQ_I64(test, gone_utc, 42);
    gone_utc = 0;
    CHECK(test, pub_marks_gone_utc(&pub_marks_select_state, pub_id, 3u, NULL));
    CHECK(test, !pub_marks_gone_utc(&pub_marks_select_state, pub_id, 4u, &gone_utc));
    CHECK_EQ_I64(test, gone_utc, 0);
}

static void t_pub_marks_select_stores_extreme_times(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const pub_marks_record *record;
    pub_marks_init(&pub_marks_select_state);
    CHECK(test, pub_marks_select_add(&pub_marks_select_state, 1u, 1u, INT64_MIN));
    CHECK(test, pub_marks_select_add(&pub_marks_select_state, 2u, 16u, INT64_MAX));
    pub_marks_select_id(pub_id, 1u);
    record = pub_marks_find(&pub_marks_select_state, pub_id, 1u);
    CHECK(test, record != NULL && record->gone_utc == INT64_MIN);
    pub_marks_select_id(pub_id, 2u);
    record = pub_marks_find(&pub_marks_select_state, pub_id, 16u);
    CHECK(test, record != NULL && record->gone_utc == INT64_MAX);
}

static void t_pub_marks_select_finds_many_records(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const pub_marks_record *record;
    pub_marks_init(&pub_marks_select_state);
    for (uint32_t num = 1u; num <= 100u; num++) {
        CHECK(test, pub_marks_select_add(&pub_marks_select_state, num, (uint8_t)(1u + (num % 16u)),
                                         (int64_t)num * 1000));
    }
    CHECK_EQ_U64(test, pub_marks_count(&pub_marks_select_state), 100u);
    for (uint32_t num = 1u; num <= 100u; num++) {
        uint8_t channel = (uint8_t)(1u + (num % 16u));
        pub_marks_select_id(pub_id, num);
        record = pub_marks_find(&pub_marks_select_state, pub_id, channel);
        CHECK(test, record != NULL);
        if (record != NULL) CHECK_EQ_I64(test, record->gone_utc, (int64_t)num * 1000);
    }
    CHECK(test, pub_marks_at(&pub_marks_select_state, 99u) != NULL);
    CHECK(test, pub_marks_at(&pub_marks_select_state, 100u) == NULL);
}

static void t_pub_marks_limits_and_layout_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, PUB_MARKS_CAP, 4096);
    CHECK_EQ_U64(test, PUB_MARKS_INDEX_SLOTS, 8192);
    CHECK_EQ_U64(test, PUB_MARKS_RECORD_BYTES, 40);
    CHECK_EQ_U64(test, PUB_MARKS_STATE_BYTES, 180232);
    CHECK_EQ_U64(test, sizeof(pub_marks_record), 40);
    CHECK_EQ_U64(test, offsetof(pub_marks_record, gone_utc), 16);
    CHECK_EQ_U64(test, offsetof(pub_marks_record, seen_utc), 24);
    CHECK_EQ_U64(test, offsetof(pub_marks_record, seen_by), 32);
    CHECK_EQ_U64(test, offsetof(pub_marks_record, channel), 36);
    CHECK_EQ_U64(test, offsetof(pub_marks_record, used), 37);
    CHECK_EQ_U64(test, sizeof(pub_marks_state), 180232);
    CHECK_EQ_U64(test, offsetof(pub_marks_state, index), 163840);
    CHECK_EQ_U64(test, offsetof(pub_marks_state, count), 180224);
    CHECK_EQ_U64(test, offsetof(pub_marks_state, ignored), 180228);
    CHECK_EQ_U64(test, pub_marks_module.state_bytes, 180232);
    CHECK_EQ_U64(test, pub_marks_module.selector_count, 1);
    CHECK_EQ_STR(test, pub_marks_module.name, "editorial.pub_marks");
    CHECK_EQ_STR(test, pub_marks_module.selectors[0].name, "editorial.pub_marks");
    CHECK_EQ_U64(test, pub_marks_module.selectors[0].folds[0].kind, 8209);
}

CTEST_SUITE("pub_marks_select",
            {"empty_and_null_are_safe", t_pub_marks_select_empty_and_null_are_safe},
            {"rejects_bad_arguments", t_pub_marks_select_rejects_bad_arguments},
            {"stores_extreme_times", t_pub_marks_select_stores_extreme_times},
            {"finds_many_records", t_pub_marks_select_finds_many_records},
            {"limits_and_layout_are_pinned", t_pub_marks_limits_and_layout_are_pinned})
