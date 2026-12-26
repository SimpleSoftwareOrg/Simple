#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { OUT_START = 1800007200, OUT_DUE = 1800003600, OUT_CHANNEL = 3, OUT_OLD = 1, OUT_NEW = 2 };

static posting_content_state out_state;
static const uint8_t OUT_POST[EDITORIAL_ID_BYTES] = {9};

static void out_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&out_state, &head, payload);
    }
}

static void out_text(ctest_t *test, uint32_t revision) {
    const editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = OUT_START, .revision = revision,
                                         .text_bytes = 4, .channel = OUT_CHANNEL, .brand = 1, .lang = {'e', 'n'}};
    CHECK(test, posting_content_kit_post(&out_state, &fact, "Text"));
}

static void out_approve(ctest_t *test, uint32_t revision) {
    editorial_post_approved event = {.post_id = {9}, .revision = revision, .person = 9};
    CHECK(test, posting_content_kit_hash(&out_state, OUT_POST, event.content_hash));
    out_fold(EDITORIAL_POST_APPROVED, &event, sizeof event);
}

static void out_due(uint8_t number, int64_t due_utc) {
    const editorial_pub_due due = {.pub_id = {number}, .post_id = {9}, .due_utc = due_utc, .revision = number, .channel = OUT_CHANNEL,
                                   .mode = EDITORIAL_MODE_API};
    out_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static void out_live(uint8_t number) {
    const editorial_pub_live event = {.pub_id = {number}, .channel = OUT_CHANNEL, .confirmed = 1, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    out_fold(EDITORIAL_PUB_LIVE, &event, sizeof event);
}

static void out_call(uint8_t number, uint16_t operation, uint8_t result) {
    const channels_started started = {.pub_id = {number}, .channel = OUT_CHANNEL, .operation = operation, .call = 1, .attempt = 1};
    const channels_ended ended = {.pub_id = {number}, .channel = OUT_CHANNEL, .operation = operation, .result = result, .call = 1};
    out_fold(CHANNELS_STARTED, &started, sizeof started);
    if (result != 0) out_fold(CHANNELS_ENDED, &ended, sizeof ended);
}

static void out_open(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES] = {7};
    memset(&out_state, 0, sizeof out_state);
    CHECK(test, posting_content_kit_event(&out_state, event_id, OUT_START));
    out_state.channels[OUT_CHANNEL - 1u].has_desc = 1;
    out_state.channels[OUT_CHANNEL - 1u].desc.flags = EDITORIAL_CHAN_CAN_EDIT;
    out_state.channels[OUT_CHANNEL - 1u].desc.mode = EDITORIAL_MODE_API;
    out_text(test, OUT_OLD);
    out_approve(test, OUT_OLD);
}

static void out_two_texts(ctest_t *test) {
    out_open(test);
    out_due(OUT_OLD, OUT_DUE);
    out_live(OUT_OLD);
    out_text(test, OUT_NEW);
    out_approve(test, OUT_NEW);
}

static posting_out_own out_own(void) {
    return posting_out_text_of(&out_state, OUT_POST).own;
}

static void t_out_the_own_message_goes_through_its_states(ctest_t *test) {
    out_open(test);
    CHECK_EQ_U64(test, out_own(), POSTING_OUT_OWN_NONE);
    out_due(OUT_OLD, OUT_DUE);
    CHECK_EQ_U64(test, out_own(), POSTING_OUT_OWN_OPEN);
    out_call(OUT_OLD, CHANNELS_OP_SEND, 0);
    CHECK_EQ_U64(test, out_own(), POSTING_OUT_OWN_WENT);
    out_live(OUT_OLD);
    CHECK_EQ_U64(test, out_own(), POSTING_OUT_OWN_LIVE);
    out_open(test);
    out_due(OUT_OLD, OUT_DUE);
    out_call(OUT_OLD, CHANNELS_OP_SEND, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, out_own(), POSTING_OUT_OWN_UNSENT);
}

static void t_out_a_text_beside_a_live_post_may_be_dropped(ctest_t *test) {
    posting_out_text text;
    out_two_texts(test);
    text = posting_out_text_of(&out_state, OUT_POST);
    CHECK_EQ_U64(test, text.out, POSTING_BOOK_OUT_ONLINE);
    CHECK_EQ_U64(test, text.is_change, 1);
    CHECK_EQ_U64(test, text.can_edit, 1);
    CHECK_EQ_U64(test, text.can_delete, 0);
    CHECK(test, text.old_pub_id != NULL && text.old_pub_id[0] == OUT_OLD);
    CHECK(test, posting_out_may_drop_text(&out_state, OUT_POST));
    out_due(OUT_NEW, 0);
    CHECK(test, !posting_out_may_drop_text(&out_state, OUT_POST));
    out_call(OUT_NEW, CHANNELS_OP_EDIT, CHANNELS_RESULT_UNKNOWN);
    CHECK(test, !posting_out_may_drop_text(&out_state, OUT_POST));
}

static void t_out_a_change_nobody_sent_may_be_dropped(ctest_t *test) {
    out_two_texts(test);
    out_due(OUT_NEW, 0);
    out_call(OUT_NEW, CHANNELS_OP_EDIT, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, out_own(), POSTING_OUT_OWN_UNSENT);
    CHECK(test, posting_out_may_drop_text(&out_state, OUT_POST));
    out_state.pubs[1].is_lost = 1;
    CHECK(test, !posting_out_may_drop_text(&out_state, OUT_POST));
}

static void t_out_only_an_approved_text_beside_a_wanted_post_is_dropped(ctest_t *test) {
    out_open(test);
    CHECK(test, !posting_out_may_drop_text(&out_state, OUT_POST));
    out_two_texts(test);
    out_state.pubs[0].deletion = POSTING_BOOK_DELETION_REFUSED;
    CHECK_EQ_U64(test, posting_out_text_of(&out_state, OUT_POST).is_unwanted, 1);
    CHECK(test, !posting_out_may_drop_text(&out_state, OUT_POST));
    out_two_texts(test);
    out_text(test, OUT_NEW + 1u);
    CHECK(test, !posting_out_may_drop_text(&out_state, OUT_POST));
}

static void t_out_the_near_row_is_only_a_hint(ctest_t *test) {
    out_two_texts(test);
    CHECK(test, posting_out_is_held_back(&out_state, OUT_POST, 0));
    CHECK(test, posting_out_is_held_back(&out_state, OUT_POST, 1));
    CHECK(test, posting_out_is_held_back(&out_state, OUT_POST, POSTING_CONTENT_POSTS_CAP));
    out_open(test);
    CHECK(test, !posting_out_is_held_back(&out_state, OUT_POST, 0));
    CHECK(test, !posting_out_is_held_back(&out_state, OUT_POST, 1));
    CHECK(test, !posting_out_is_held_back(NULL, OUT_POST, 0));
}

static void t_out_a_full_store_lets_only_its_own_rows_go(ctest_t *test) {
    out_open(test);
    CHECK(test, posting_out_way_is_free(&out_state, OUT_POST));
    for (uint32_t slot = 0; slot < POSTING_CONTENT_PUBS_CAP; slot++) out_state.pubs[slot].used = 1;
    CHECK(test, !posting_out_way_is_free(&out_state, OUT_POST));
    CHECK_EQ_U64(test, posting_out_text_of(&out_state, OUT_POST).has_room, 0);
    memset(&out_state.pubs[5], 0, sizeof out_state.pubs[5]);
    out_due(OUT_OLD, OUT_DUE);
    CHECK(test, posting_out_way_is_free(&out_state, OUT_POST));
}

static void t_out_only_the_text_of_now_is_online(ctest_t *test) {
    out_open(test);
    out_due(OUT_OLD, OUT_DUE);
    CHECK(test, !posting_out_is_online(&out_state, OUT_POST));
    out_live(OUT_OLD);
    CHECK(test, posting_out_is_online(&out_state, OUT_POST));
    out_state.pubs[0].is_closed = 1;
    CHECK(test, !posting_out_is_online(&out_state, OUT_POST));
    out_two_texts(test);
    CHECK(test, !posting_out_is_online(&out_state, OUT_POST));
    CHECK(test, !posting_out_is_online(NULL, OUT_POST));
}

CTEST_SUITE("posting_out",
            {"the_own_message_goes_through_its_states", t_out_the_own_message_goes_through_its_states},
            {"only_the_text_of_now_is_online", t_out_only_the_text_of_now_is_online},
            {"a_text_beside_a_live_post_may_be_dropped", t_out_a_text_beside_a_live_post_may_be_dropped},
            {"a_change_nobody_sent_may_be_dropped", t_out_a_change_nobody_sent_may_be_dropped},
            {"only_an_approved_text_beside_a_wanted_post_is_dropped", t_out_only_an_approved_text_beside_a_wanted_post_is_dropped},
            {"the_near_row_is_only_a_hint", t_out_the_near_row_is_only_a_hint},
            {"a_full_store_lets_only_its_own_rows_go", t_out_a_full_store_lets_only_its_own_rows_go})
