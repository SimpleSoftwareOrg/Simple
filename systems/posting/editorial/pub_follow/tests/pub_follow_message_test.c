#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"

static pub_follow_state message_follow;
static publications_book message_pubs;
static posting_content_state message_content;
static posts_entry message_entry;

static void message_rights(uint16_t flags) {
    message_content.channels[0].has_desc = 1u;
    message_content.channels[0].desc = (editorial_channel_desc){.channel = 1u, .mode = EDITORIAL_MODE_API, .flags = flags};
}

static pub_follow_left message_open(uint8_t status, uint8_t post_state) {
    memset(&message_follow, 0, sizeof message_follow);
    memset(&message_pubs, 0, sizeof message_pubs);
    memset(&message_content, 0, sizeof message_content);
    message_entry = (posts_entry){.post_id = {1}, .revision = 1, .channel = 1, .state = post_state};
    message_pubs.count = 1;
    message_pubs.records[0] = (publications_record){.pub_id = {3}, .post_id = {1}, .due_utc = 1800000000, .revision = 1, .channel = 1,
                                                    .state = EDITORIAL_PUB_LIVE_STATE, .mode = EDITORIAL_MODE_API, .remote_id_bytes = 2};
    memcpy(message_pubs.remote_ids[0], "42", 2);
    message_follow.action_count = 1;
    message_follow.actions[0] = (pub_follow_action){.pub_id = {3}, .old_pub_id = {3}, .post_id = {1}, .channel = 1,
                                                    .operation = EDITORIAL_FOLLOW_OP_DELETE, .status = status};
    return (pub_follow_left){.facts = {.follow = &message_follow, .pubs = &message_pubs, .content = &message_content}, .entry = &message_entry,
                             .record = &message_pubs.records[0]};
}

static void t_message_a_deletion_that_ended_badly_waits_for_the_hand(ctest_t *test) {
    static const uint8_t ENDED[] = {PUB_FOLLOW_STATUS_FAILED, PUB_FOLLOW_STATUS_UNKNOWN, PUB_FOLLOW_STATUS_MANUAL};
    pub_follow_left item = message_open(PUB_FOLLOW_STATUS_IN_FLIGHT, EDITORIAL_POST_WITHDRAWN_STATE);
    CHECK(test, !pub_follow_left_to_the_hand(&item));
    for (size_t index = 0; index < sizeof ENDED; index++) {
        item = message_open(ENDED[index], EDITORIAL_POST_WITHDRAWN_STATE);
        CHECK(test, pub_follow_left_to_the_hand(&item) && !pub_follow_left_spares_new(&item));
    }
}

static void t_message_spares_a_text_that_was_approved(ctest_t *test) {
    static const uint8_t STATES[] = {EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_SCHEDULED_STATE};
    pub_follow_left item = message_open(PUB_FOLLOW_STATUS_FAILED, EDITORIAL_POST_DRAFT);
    CHECK(test, !pub_follow_left_spares_new(&item));
    for (size_t index = 0; index < 2u; index++) {
        item = message_open(PUB_FOLLOW_STATUS_FAILED, STATES[index]);
        CHECK(test, pub_follow_left_spares_new(&item));
    }
}

static void t_message_without_a_number_is_settled_as_such(ctest_t *test) {
    const pub_follow_left item = message_open(PUB_FOLLOW_STATUS_MANUAL, EDITORIAL_POST_WITHDRAWN_STATE);
    message_rights(EDITORIAL_CHAN_CAN_DELETE);
    CHECK(test, pub_follow_left_to_the_hand(&item) && !pub_follow_left_unnumbered(&item));
    message_pubs.records[0].remote_id_bytes = 0;
    CHECK(test, pub_follow_left_to_the_hand(&item) && pub_follow_left_unnumbered(&item));
    message_pubs.records[0].mode = EDITORIAL_MODE_MANUAL;
    CHECK(test, !pub_follow_left_unnumbered(&item));
}

static void t_message_is_left_to_a_word_until_it_is_proven_gone(ctest_t *test) {
    const pub_follow_left item = message_open(PUB_FOLLOW_STATUS_MANUAL, EDITORIAL_POST_WITHDRAWN_STATE);
    CHECK(test, pub_follow_left_needs_word(&item.facts, item.record) && pub_follow_left_by_word(&item));
    message_pubs.records[0].remote_id_bytes = 0;
    CHECK(test, pub_follow_left_by_word(&item) && pub_follow_left_to_the_hand(&item));
}

static void t_message_of_a_withdrawn_post_is_left_to_a_word_without_a_note(ctest_t *test) {
    const pub_follow_left item = message_open(PUB_FOLLOW_STATUS_MANUAL, EDITORIAL_POST_WITHDRAWN_STATE);
    message_follow.action_count = 0;
    memset(message_follow.actions, 0, sizeof message_follow.actions);
    CHECK(test, pub_follow_left_by_word(&item) && pub_follow_left_to_the_hand(&item));
    message_entry.state = EDITORIAL_POST_DRAFT;
    CHECK(test, !pub_follow_left_by_word(&item));
}

static void t_message_that_a_correction_changes_is_not_left_to_a_word(ctest_t *test) {
    const pub_follow_left item = message_open(PUB_FOLLOW_STATUS_MANUAL, EDITORIAL_POST_DRAFT);
    message_follow.action_count = 0;
    memset(message_follow.actions, 0, sizeof message_follow.actions);
    message_content.posts[0] = (posting_content_post){.post_id = {1}, .revision = 2, .channel = 1, .used = 1, .older_live = POSTING_CONTENT_LIVE_KEPT};
    message_rights(0);
    CHECK(test, pub_follow_left_by_word(&item));
    message_rights(EDITORIAL_CHAN_CAN_EDIT);
    CHECK(test, !pub_follow_left_by_word(&item));
}

static void t_message_that_can_be_deleted_is_left_to_a_word_too(ctest_t *test) {
    const pub_follow_left item = message_open(PUB_FOLLOW_STATUS_MANUAL, EDITORIAL_POST_WITHDRAWN_STATE);
    message_pubs.records[0].remote_id_bytes = 0;
    message_rights(EDITORIAL_CHAN_CAN_DELETE);
    CHECK(test, pub_follow_left_needs_word(&item.facts, item.record) && pub_follow_left_by_word(&item));
    message_follow.actions[0].status = PUB_FOLLOW_STATUS_IN_FLIGHT;
    CHECK(test, !pub_follow_left_needs_word(&item.facts, item.record) && !pub_follow_left_by_word(&item));
    message_follow.actions[0].status = PUB_FOLLOW_STATUS_UNKNOWN;
    CHECK(test, pub_follow_left_by_word(&item));
    message_pubs.records[0].state = EDITORIAL_PUB_FAILED_STATE;
    CHECK(test, !pub_follow_left_needs_word(&item.facts, item.record));
}

static void t_message_knows_a_refused_change(ctest_t *test) {
    const pub_follow_left item = message_open(PUB_FOLLOW_STATUS_FAILED, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK(test, !pub_follow_left_unchanged(&item));
    message_pubs.records[0].state = EDITORIAL_PUB_FAILED_STATE;
    message_pubs.records[0].due_utc = 0;
    message_follow.actions[0].operation = EDITORIAL_FOLLOW_OP_EDIT;
    message_follow.actions[0].old_pub_id[0] = 2;
    message_follow.actions[0].reason = 1;
    CHECK(test, pub_follow_left_unchanged(&item));
    message_entry.state = EDITORIAL_POST_STALE_STATE;
    CHECK(test, pub_follow_left_unchanged(&item));
    message_entry.state = EDITORIAL_POST_REJECTED_STATE;
    CHECK(test, !pub_follow_left_unchanged(&item));
    message_entry.state = EDITORIAL_POST_STALE_STATE;
    message_entry.revision = 2;
    CHECK(test, !pub_follow_left_unchanged(&item));
}

static void t_message_that_nobody_asked_to_delete(ctest_t *test) {
    const pub_follow_left item = message_open(PUB_FOLLOW_STATUS_FAILED, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK(test, pub_follow_left_of_post(item.record, item.entry) && !pub_follow_left_not_asked(&item.facts, item.record));
    message_follow.actions[0].operation = EDITORIAL_FOLLOW_OP_EDIT;
    CHECK(test, pub_follow_left_not_asked(&item.facts, item.record));
    message_entry.post_id[0] = 9;
    CHECK(test, !pub_follow_left_of_post(item.record, item.entry) && !pub_follow_left_of_post(NULL, item.entry));
}

CTEST_SUITE("pub_follow_message",
            {"is_left_to_a_word_until_it_is_proven_gone", t_message_is_left_to_a_word_until_it_is_proven_gone},
            {"of_a_withdrawn_post_is_left_to_a_word_without_a_note", t_message_of_a_withdrawn_post_is_left_to_a_word_without_a_note},
            {"that_a_correction_changes_is_not_left_to_a_word", t_message_that_a_correction_changes_is_not_left_to_a_word},
            {"message_that_can_be_deleted_is_left_to_a_word_too", t_message_that_can_be_deleted_is_left_to_a_word_too},
            {"a_deletion_that_ended_badly_waits_for_the_hand", t_message_a_deletion_that_ended_badly_waits_for_the_hand},
            {"spares_a_text_that_was_approved", t_message_spares_a_text_that_was_approved},
            {"without_a_number_is_settled_as_such", t_message_without_a_number_is_settled_as_such},
            {"knows_a_refused_change", t_message_knows_a_refused_change},
            {"that_nobody_asked_to_delete", t_message_that_nobody_asked_to_delete})
