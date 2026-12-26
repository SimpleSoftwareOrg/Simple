#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"

static pub_marks_state pub_test_marks;
static pub_follow_state pub_test_follow;
static publications_book pub_test_pubs;

static void pub_test_reset(void) {
    pub_marks_init(&pub_test_marks);
    memset(&pub_test_follow, 0, sizeof pub_test_follow);
    memset(&pub_test_pubs, 0, sizeof pub_test_pubs);
}

static void pub_test_add_gone(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel, uint8_t absent_count) {
    channels_gone event;
    ev_head head;
    memset(&event, 0, sizeof event);
    memset(&head, 0, sizeof head);
    memcpy(event.pub_id, pub_id, EDITORIAL_ID_BYTES);
    event.gone_utc = 1700000100;
    event.channel = channel;
    event.step = 1u;
    event.absent_count = absent_count;
    head.kind = CHANNELS_GONE;
    head.len = (uint32_t)sizeof event;
    (void)pub_marks_fold(&pub_test_marks, &head, &event);
}

static void pub_test_add_mark(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel, uint8_t state) {
    pub_follow_mark *mark = &pub_test_follow.marks[pub_test_follow.mark_count];
    memcpy(mark->pub_id, pub_id, EDITORIAL_ID_BYTES);
    mark->channel = channel;
    mark->state = state;
    mark->used = 1u;
    pub_test_follow.mark_count += 1u;
}

static void pub_test_add_action(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel, uint8_t operation,
                                uint8_t status) {
    pub_follow_action *action = &pub_test_follow.actions[pub_test_follow.action_count];
    memcpy(action->pub_id, pub_id, EDITORIAL_ID_BYTES);
    action->channel = channel;
    action->operation = operation;
    action->status = status;
    pub_test_follow.action_count += 1u;
}

typedef struct pub_test_spec {
    const uint8_t *pub_id;
    const char *remote_id;
    uint8_t channel;
    uint8_t state;
    uint8_t actor;
    uint8_t reserved[5];
} pub_test_spec;

static void pub_test_add_pub(const pub_test_spec *spec) {
    uint32_t slot = pub_test_pubs.count;
    publications_record *record = &pub_test_pubs.records[slot];
    memcpy(record->pub_id, spec->pub_id, EDITORIAL_ID_BYTES);
    record->channel = spec->channel;
    record->state = spec->state;
    record->actor = spec->actor;
    record->is_number_typed = spec->actor == EDITORIAL_PUB_ACTOR_PERSON ? 1u : 0u;
    if (spec->remote_id != NULL) {
        size_t len = strlen(spec->remote_id);
        memcpy(pub_test_pubs.remote_ids[slot], spec->remote_id, len);
        record->remote_id_bytes = (uint16_t)len;
    }
    (void)posting_pub_index_insert(pub_test_pubs.index, spec->pub_id, slot);
    pub_test_pubs.count = slot + 1u;
}

static void t_pub_marks_typed(ctest_t *test) {
    static const uint8_t first_id[EDITORIAL_ID_BYTES] = {0x11u};
    static const uint8_t second_id[EDITORIAL_ID_BYTES] = {0x12u};
    pub_marks_books books = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_marks_books no_pubs = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = NULL};
    pub_test_spec first = {first_id, "42", 2u, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_ACTOR_PERSON, {0}};
    pub_test_spec second = {second_id, "43", 2u, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_ACTOR_SYSTEM, {0}};
    pub_test_reset();
    pub_test_add_pub(&first);
    pub_test_add_pub(&second);
    CHECK(test, pub_marks_is_typed(&books, &pub_test_pubs.records[0]));
    CHECK(test, pub_marks_is_typed(&no_pubs, &pub_test_pubs.records[0]));
    CHECK(test, !pub_marks_is_typed(NULL, &pub_test_pubs.records[0]));
    CHECK(test, !pub_marks_is_typed(&books, NULL));
    CHECK(test, !pub_marks_is_typed(&books, &pub_test_pubs.records[1]));
}

static void t_pub_marks_not_found(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x11u};
    pub_marks_books books = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_marks_books no_marks = {.marks = NULL, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_test_spec spec = {pub_id, "42", 2u, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_ACTOR_PERSON, {0}};
    pub_test_reset();
    pub_test_add_pub(&spec);
    CHECK(test, !pub_marks_was_not_found(&books, &pub_test_pubs.records[0]));
    pub_test_add_gone(pub_id, 2u, 2u);
    CHECK(test, pub_marks_was_not_found(&books, &pub_test_pubs.records[0]));
    CHECK(test, !pub_marks_was_not_found(&no_marks, &pub_test_pubs.records[0]));
    CHECK(test, !pub_marks_was_not_found(NULL, &pub_test_pubs.records[0]));
    CHECK(test, !pub_marks_was_not_found(&books, NULL));
}

static void t_pub_marks_message_there(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x21u};
    pub_marks_books books = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_marks_books no_marks = {.marks = NULL, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_marks_books no_follow = {.marks = &pub_test_marks, .follow = NULL, .pubs = &pub_test_pubs};
    pub_test_spec spec = {pub_id, "100", 3u, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_ACTOR_SYSTEM, {0}};
    pub_test_reset();
    pub_test_add_pub(&spec);
    CHECK(test, pub_marks_message_is_there(&books, &pub_test_pubs.records[0]));
    CHECK(test, pub_marks_message_is_there(&no_marks, &pub_test_pubs.records[0]));
    CHECK(test, pub_marks_message_is_there(&no_follow, &pub_test_pubs.records[0]));
    CHECK(test, !pub_marks_message_is_there(NULL, &pub_test_pubs.records[0]));
    CHECK(test, !pub_marks_message_is_there(&books, NULL));
    pub_test_add_gone(pub_id, 3u, 3u);
    CHECK(test, !pub_marks_message_is_there(&books, &pub_test_pubs.records[0]));
}

static void t_pub_marks_pub_service_has_no_cases(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x21u};
    pub_marks_books books = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_marks_books no_marks = {.marks = NULL, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_marks_books no_follow = {.marks = &pub_test_marks, .follow = NULL, .pubs = &pub_test_pubs};
    pub_test_reset();
    pub_test_add_gone(pub_id, 3u, 3u);
    CHECK(test, !pub_marks_pub_service_has_no(&books, pub_id, 3u));
    pub_test_add_mark(pub_id, 3u, PUB_FOLLOW_MARK_WITHDRAWN);
    CHECK(test, pub_marks_pub_service_has_no(&books, pub_id, 3u));
    CHECK(test, !pub_marks_pub_service_has_no(&no_marks, pub_id, 3u));
    CHECK(test, !pub_marks_pub_service_has_no(&no_follow, pub_id, 3u));
    CHECK(test, !pub_marks_pub_service_has_no(NULL, pub_id, 3u));
    CHECK(test, !pub_marks_pub_service_has_no(&books, NULL, 3u));
}

static void t_pub_marks_message_there_when_typed_and_gone(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x22u};
    pub_marks_books books = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_test_spec spec = {pub_id, "55", 4u, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_ACTOR_PERSON, {0}};
    pub_test_reset();
    pub_test_add_pub(&spec);
    pub_test_add_gone(pub_id, 4u, 2u);
    CHECK(test, pub_marks_message_is_there(&books, &pub_test_pubs.records[0]));
    pub_test_pubs.records[0].state = EDITORIAL_PUB_FAILED_STATE;
    CHECK(test, !pub_marks_message_is_there(&books, &pub_test_pubs.records[0]));
}

static void t_pub_marks_left_words_variants(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x31u};
    pub_marks_books books = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_marks_books no_follow = {.marks = &pub_test_marks, .follow = NULL, .pubs = &pub_test_pubs};
    pub_test_spec spec = {pub_id, "7", 5u, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_ACTOR_SYSTEM, {0}};
    pub_test_reset();
    pub_test_add_pub(&spec);
    CHECK_EQ_STR(test, pub_marks_left_words(&books, &pub_test_pubs.records[0]),
                 ", the message is still on the channel");
    CHECK_EQ_STR(test, pub_marks_left_words(NULL, &pub_test_pubs.records[0]),
                 ", the message is still on the channel");
    CHECK_EQ_STR(test, pub_marks_left_words(&books, NULL), ", the message is still on the channel");
    pub_test_add_action(pub_id, 5u, EDITORIAL_FOLLOW_OP_DELETE, PUB_FOLLOW_STATUS_UNKNOWN);
    CHECK_EQ_STR(test, pub_marks_left_words(&books, &pub_test_pubs.records[0]),
                 ", it is not known whether the message is still on the channel");
    CHECK_EQ_STR(test, pub_marks_left_words(&no_follow, &pub_test_pubs.records[0]),
                 ", the message is still on the channel");
}

static void t_pub_marks_pub_word_state_names(ctest_t *test) {
    static const char *const expected[8] = {
        "none", "due", "in_flight", "live", "failed", "unknown", "waits_person", "none"};
    pub_marks_books books = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    publications_channel_view view = {.channel = 1u};
    pub_test_reset();
    for (uint8_t state = 0u; state <= 7u; state++) {
        view.state = state;
        CHECK_EQ_STR(test, pub_marks_pub_word(&books, &view), expected[state]);
    }
    view.state = EDITORIAL_PUB_LIVE_STATE;
    CHECK_EQ_STR(test, pub_marks_pub_word(NULL, &view), "live");
    CHECK_EQ_STR(test, pub_marks_pub_word(&books, NULL), "none");
}

static void t_pub_marks_pub_word_special_cases(ctest_t *test) {
    static const uint8_t gone_id[EDITORIAL_ID_BYTES] = {0x41u};
    static const uint8_t old_id[EDITORIAL_ID_BYTES] = {0x42u};
    static const uint8_t moot_id[EDITORIAL_ID_BYTES] = {0x43u};
    pub_marks_books books = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_marks_books no_marks = {.marks = NULL, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_marks_books no_follow = {.marks = &pub_test_marks, .follow = NULL, .pubs = &pub_test_pubs};
    pub_marks_books no_pubs = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = NULL};
    publications_channel_view gone_view = {.channel = 6u, .state = EDITORIAL_PUB_LIVE_STATE};
    publications_channel_view moot_view = {.channel = 6u, .state = EDITORIAL_PUB_UNKNOWN_STATE};
    memcpy(gone_view.pub_id, gone_id, EDITORIAL_ID_BYTES);
    memcpy(moot_view.pub_id, moot_id, EDITORIAL_ID_BYTES);
    pub_test_reset();
    pub_test_add_mark(gone_id, 6u, PUB_FOLLOW_MARK_WITHDRAWN);
    pub_test_add_gone(gone_id, 6u, 3u);
    CHECK_EQ_STR(test, pub_marks_pub_word(&books, &gone_view), "gone, the service no longer has the post");
    CHECK_EQ_STR(test, pub_marks_pub_word(&no_marks, &gone_view), "withdrawn");
    CHECK_EQ_STR(test, pub_marks_pub_word(&no_follow, &gone_view), "live");
    pub_test_spec moot_spec = {moot_id, "9", 6u, EDITORIAL_PUB_UNKNOWN_STATE, EDITORIAL_PUB_ACTOR_SYSTEM, {0}};
    pub_test_add_pub(&moot_spec);
    pub_test_add_mark(old_id, 6u, PUB_FOLLOW_MARK_WITHDRAWN);
    pub_test_add_action(moot_id, 6u, EDITORIAL_FOLLOW_OP_EDIT, PUB_FOLLOW_STATUS_UNKNOWN);
    memcpy(pub_test_follow.actions[0].old_pub_id, old_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_STR(test, pub_marks_pub_word(&books, &moot_view), "withdrawn");
    CHECK_EQ_STR(test, pub_marks_pub_word(&no_pubs, &moot_view), "unknown");
    CHECK_EQ_STR(test, pub_marks_pub_word(&no_follow, &moot_view), "unknown");
}

static void t_pub_marks_word_kinds_and_mismatch(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x51u};
    static const uint8_t other_id[EDITORIAL_ID_BYTES] = {0x52u};
    pub_marks_books books = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_marks_books no_marks = {.marks = NULL, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_marks_books no_follow = {.marks = &pub_test_marks, .follow = NULL, .pubs = &pub_test_pubs};
    pub_test_spec spec = {pub_id, "77", 2u, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_ACTOR_SYSTEM, {0}};
    publications_channel_view view = {.channel = 2u, .state = EDITORIAL_PUB_LIVE_STATE};
    memcpy(view.pub_id, pub_id, EDITORIAL_ID_BYTES);
    pub_test_reset();
    pub_test_add_pub(&spec);
    pub_test_add_gone(other_id, 2u, 3u);
    pub_test_add_gone(pub_id, 3u, 3u);
    pub_test_add_mark(other_id, 2u, PUB_FOLLOW_MARK_WITHDRAWN);
    pub_test_add_mark(pub_id, 3u, PUB_FOLLOW_MARK_WITHDRAWN);
    CHECK_EQ_U64(test, pub_marks_pub_word_kind(&books, &view), PUB_MARKS_WORD_STORED);
    CHECK_EQ_U64(test, pub_marks_gone_word_kind(&books, &pub_test_pubs.records[0]), PUB_MARKS_WORD_STORED);
    pub_test_add_gone(pub_id, 2u, 1u);
    CHECK_EQ_U64(test, pub_marks_gone_word_kind(&books, &pub_test_pubs.records[0]), PUB_MARKS_WORD_GONE_CHANNEL);
    CHECK_EQ_U64(test, pub_marks_gone_word_kind(&no_marks, &pub_test_pubs.records[0]), PUB_MARKS_WORD_STORED);
    pub_test_pubs.records[0].is_number_typed = 1u;
    CHECK_EQ_U64(test, pub_marks_gone_word_kind(&books, &pub_test_pubs.records[0]), PUB_MARKS_WORD_TYPED_UNSEEN);
    CHECK_EQ_U64(test, pub_marks_pub_word_kind(&books, &view), PUB_MARKS_WORD_STORED);
    pub_test_add_mark(pub_id, 2u, PUB_FOLLOW_MARK_WITHDRAWN);
    CHECK_EQ_U64(test, pub_marks_pub_word_kind(&books, &view), PUB_MARKS_WORD_WITHDRAWN);
    CHECK_EQ_U64(test, pub_marks_pub_word_kind(&no_follow, &view), PUB_MARKS_WORD_STORED);
}

static void t_pub_marks_missing_only_while_nothing_else_stands(ctest_t *test) {
    static const uint8_t pub_id[EDITORIAL_ID_BYTES] = {0x61u};
    static const uint8_t standing[2] = {PUB_FOLLOW_MARK_SUPERSEDED, PUB_FOLLOW_MARK_WITHDRAWN};
    static const uint8_t waiting[2] = {PUB_FOLLOW_STATUS_PENDING, PUB_FOLLOW_STATUS_IN_FLIGHT};
    pub_marks_books books = {.marks = &pub_test_marks, .follow = &pub_test_follow, .pubs = &pub_test_pubs};
    pub_test_spec spec = {pub_id, "77", 2u, EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_ACTOR_SYSTEM, {0}};
    pub_test_reset();
    pub_test_add_pub(&spec);
    pub_test_add_gone(pub_id, 2u, 2u);
    CHECK_EQ_U64(test, pub_marks_missing_kind(&books, &pub_test_pubs.records[0]), PUB_MARKS_WORD_GONE_CHANNEL);
    pub_test_add_mark(pub_id, 2u, PUB_FOLLOW_MARK_SEEN);
    CHECK_EQ_U64(test, pub_marks_missing_kind(&books, &pub_test_pubs.records[0]), PUB_MARKS_WORD_GONE_CHANNEL);
    for (uint32_t index = 0; index < 2u; index++) {
        pub_test_follow.marks[0].state = standing[index];
        CHECK_EQ_U64(test, pub_marks_gone_word_kind(&books, &pub_test_pubs.records[0]), PUB_MARKS_WORD_GONE_CHANNEL);
        CHECK_EQ_U64(test, pub_marks_missing_kind(&books, &pub_test_pubs.records[0]), PUB_MARKS_WORD_STORED);
    }
    pub_test_follow.marks[0].state = PUB_FOLLOW_MARK_SEEN;
    pub_test_add_action(pub_id, 2u, EDITORIAL_FOLLOW_OP_DELETE, PUB_FOLLOW_STATUS_FAILED);
    CHECK_EQ_U64(test, pub_marks_missing_kind(&books, &pub_test_pubs.records[0]), PUB_MARKS_WORD_GONE_CHANNEL);
    for (uint32_t index = 0; index < 2u; index++) {
        pub_test_follow.actions[0].status = waiting[index];
        CHECK_EQ_U64(test, pub_marks_missing_kind(&books, &pub_test_pubs.records[0]), PUB_MARKS_WORD_STORED);
    }
}

CTEST_SUITE("pub_marks_pub",
            {"missing_only_while_nothing_else_stands", t_pub_marks_missing_only_while_nothing_else_stands},
            {"typed", t_pub_marks_typed},
            {"not_found", t_pub_marks_not_found},
            {"message_there", t_pub_marks_message_there},
            {"pub_service_has_no_cases", t_pub_marks_pub_service_has_no_cases},
            {"message_there_when_typed_and_gone", t_pub_marks_message_there_when_typed_and_gone},
            {"left_words_variants", t_pub_marks_left_words_variants},
            {"pub_word_state_names", t_pub_marks_pub_word_state_names},
            {"pub_word_special_cases", t_pub_marks_pub_word_special_cases},
            {"word_kinds_and_mismatch", t_pub_marks_word_kinds_and_mismatch})
