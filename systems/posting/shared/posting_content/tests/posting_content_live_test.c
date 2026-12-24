#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

_Static_assert(offsetof(posting_book_sent, held_why) == 109 && offsetof(posting_book_sent, place) == 112, "the cause took a free byte of the row");

enum { ONLINE_START = 1800007200, ONLINE_CHANNEL = 3 };

static posting_content_state online_state;
static posting_content_approval online_found;
static posting_content_view online_view;
static _Alignas(8) unsigned char online_room[512];
static const uint8_t online_post[EDITORIAL_ID_BYTES] = {9};
static const uint8_t online_event[CALENDAR_ID_BYTES] = {7};
static bool online_has_event;

static void online_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&online_state, &head, payload);
    }
}

static void online_draft(uint32_t revision, uint8_t pictures) {
    editorial_post_drafted fact = {.event_start_utc = ONLINE_START, .revision = revision, .text_bytes = 4, .channel = ONLINE_CHANNEL,
                                   .brand = 1, .image_count = pictures, .lang = {'e', 'n'}, .origin = 1, .images = "square"};
    memcpy(fact.post_id, online_post, sizeof fact.post_id);
    if (online_has_event) memcpy(fact.event_id, online_event, sizeof fact.event_id);
    else posting_approval_mark_no_event(fact.event_id);
    memcpy(online_room, &fact, sizeof fact);
    memcpy(online_room + sizeof fact, "Text", 4);
    online_fold(EDITORIAL_POST_DRAFTED, online_room, (uint32_t)(sizeof fact + 4u));
}

static void online_publish(uint8_t number, uint32_t revision) {
    editorial_pub_due due = {.pub_id = {number}, .post_id = {9}, .revision = revision, .channel = ONLINE_CHANNEL, .mode = 1};
    editorial_pub_live live = {.pub_id = {number}};
    online_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    if (number > 1) {
        editorial_pub_follow_op follow = {.pub_id = {number}, .old_pub_id = {number - 1u}, .post_id = {9}, .revision = revision,
                                          .operation = EDITORIAL_FOLLOW_OP_EDIT, .channel = ONLINE_CHANNEL};
        online_fold(EDITORIAL_PUB_FOLLOW_OP, &follow, sizeof follow);
    }
    online_fold(EDITORIAL_PUB_LIVE, &live, sizeof live);
}

static void online_open(uint16_t flags, uint8_t pictures) {
    online_has_event = false;
    memset(&online_state, 0, sizeof online_state);
    online_state.channels[ONLINE_CHANNEL - 1] = (posting_content_channel){.has_desc = 1, .desc = {.service = 1, .flags = flags, .image_max = 1}};
    online_draft(1, pictures);
    online_publish(1, 1);
}

static bool online_look(void) {
    return posting_content_approval_of(&online_state, online_post, &online_found);
}

static uint8_t online_picture(uint8_t number) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {number};
    return posting_content_lookup(&online_state, pub_id, &online_view) ? online_view.live_picture : 255;
}

static void t_the_picture_online_is_the_one_that_was_sent(ctest_t *test) {
    for (uint8_t sent = 0; sent < 2; sent++) {
        online_open(EDITORIAL_CHAN_CAN_EDIT, sent);
        CHECK_EQ_U64(test, online_picture(1), sent);
        online_draft(2, 1u - sent);
        CHECK(test, online_look());
        CHECK_EQ_U64(test, online_found.live_picture, sent);
        CHECK_EQ_U64(test, online_found.edits_live, 1);
        online_publish(2, 2);
        CHECK_EQ_U64(test, online_picture(2), sent);
        online_draft(3, 1u - sent);
        online_publish(3, 3);
        CHECK_EQ_U64(test, online_picture(3), sent);
        CHECK(test, online_look());
        CHECK_EQ_U64(test, online_found.live_picture, sent);
    }
}

static void t_pictures_do_not_hold_up_the_edit_of_a_live_post(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_EDIT, 0);
    online_draft(2, 4);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.pictures_why, POSTING_APPROVAL_OK);
    CHECK_EQ_U64(test, online_found.picture_count, 4);
    online_open(0, 0);
    online_draft(2, 4);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.edits_live, 0);
    CHECK_EQ_U64(test, online_found.pictures_why, POSTING_APPROVAL_PICTURES_OVER);
}

static void online_withdraw(uint32_t revision) {
    editorial_post_withdrawn withdrawn = {.revision = revision, .reason = EDITORIAL_WITHDRAW_PERSON, .person = 9};
    memcpy(withdrawn.post_id, online_post, sizeof withdrawn.post_id);
    online_fold(EDITORIAL_POST_WITHDRAWN, &withdrawn, sizeof withdrawn);
}

static void t_a_withdrawn_post_stays_live_where_nothing_can_take_it_down(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_EDIT, 1);
    online_withdraw(1);
    online_draft(2, 1);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.older_live, POSTING_CONTENT_LIVE_KEPT);
    CHECK_EQ_U64(test, online_found.edits_live, 1);
    CHECK(test, posting_content_kit_approve(&online_state, online_post));
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_EDIT_ONLY);
    online_publish(2, 2);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.older_live, POSTING_CONTENT_LIVE_KEPT);
}

static void t_a_withdrawal_sends_no_new_text_where_nothing_can_be_deleted(ctest_t *test) {
    online_open(0, 0);
    online_withdraw(1);
    online_draft(2, 0);
    CHECK(test, posting_content_kit_approve(&online_state, online_post) && online_look());
    CHECK_EQ_U64(test, online_found.older_live, POSTING_CONTENT_LIVE_KEPT);
    CHECK_EQ_U64(test, online_found.edits_live, 0);
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OLD_ONLINE);
}

static void online_close(uint8_t number, uint8_t reason) {
    editorial_pub_follow_closed closed = {.pub_id = {number}, .post_id = {9}, .channel = ONLINE_CHANNEL, .reason = reason};
    online_fold(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed);
}

static void t_a_withdrawn_post_is_sent_as_new_where_it_was_taken_down(ctest_t *test) {
    static const uint16_t flags[2] = {EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, EDITORIAL_CHAN_CAN_DELETE};
    for (uint32_t index = 0; index < 2; index++) {
        online_open(flags[index], 0);
        online_withdraw(1);
        online_draft(2, 0);
        CHECK(test, posting_content_kit_approve(&online_state, online_post) && online_look());
        CHECK(test, online_found.older_live == POSTING_CONTENT_LIVE_LEAVING && online_found.edits_live == 0);
        CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OLD_ONLINE);
        online_close(1, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
        CHECK(test, online_look() && online_found.older_live == 0);
        CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OK);
    }
}

static void t_a_new_text_is_not_sent_while_the_old_post_is_online(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 0);
    online_draft(2, 0);
    online_state.channels[ONLINE_CHANNEL - 1].desc.flags = EDITORIAL_CHAN_CAN_DELETE;
    CHECK(test, posting_content_kit_approve(&online_state, online_post) && online_look());
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OLD_ONLINE);
    CHECK_EQ_U64(test, online_found.edits_live, 0);
    online_withdraw(2);
    online_draft(3, 0);
    online_close(1, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK(test, posting_content_kit_approve(&online_state, online_post) && online_look());
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OK);
}

static void online_delete(uint8_t number, uint32_t revision) {
    editorial_pub_follow_op follow = {.pub_id = {number}, .old_pub_id = {number}, .post_id = {9}, .revision = revision,
                                      .operation = EDITORIAL_FOLLOW_OP_DELETE, .channel = ONLINE_CHANNEL};
    online_fold(EDITORIAL_PUB_FOLLOW_OP, &follow, sizeof follow);
}

static void online_send(uint8_t number, uint32_t revision) {
    editorial_pub_due due = {.pub_id = {number}, .post_id = {9}, .revision = revision, .channel = ONLINE_CHANNEL, .mode = 1};
    editorial_pub_live live = {.pub_id = {number}};
    online_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    online_fold(EDITORIAL_PUB_LIVE, &live, sizeof live);
}

static void t_a_post_whose_deletion_was_asked_waits_until_it_is_done(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 0);
    online_delete(1, 1);
    online_draft(2, 0);
    CHECK(test, posting_content_kit_approve(&online_state, online_post) && online_look());
    CHECK_EQ_U64(test, online_found.older_live, POSTING_CONTENT_LIVE_LEAVING);
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OLD_ONLINE);
    online_close(1, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.older_live, 0);
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OK);
}

static void online_call(uint16_t kind, uint16_t operation, uint8_t result) {
    const channels_started started = {.pub_id = {1}, .operation = operation, .channel = ONLINE_CHANNEL};
    const channels_ended ended = {.pub_id = {1}, .operation = operation, .channel = ONLINE_CHANNEL, .result = result};
    if (kind == CHANNELS_STARTED) online_fold(kind, &started, sizeof started);
    else online_fold(kind, &ended, sizeof ended);
}

static void online_plan_and_withdraw(ctest_t *test) {
    const editorial_pub_due due = {.pub_id = {1}, .post_id = {9}, .due_utc = 1800000060, .revision = 1, .channel = ONLINE_CHANNEL, .mode = 1};
    online_open(EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 0);
    memset(online_state.pubs, 0, sizeof online_state.pubs);
    memset(online_state.posts, 0, sizeof online_state.posts);
    online_draft(1, 0);
    online_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    online_withdraw(1);
    online_draft(2, 0);
    CHECK(test, posting_content_kit_approve(&online_state, online_post));
}

static void t_a_new_text_waits_for_a_withdrawn_send_on_its_way(ctest_t *test) {
    const editorial_pub_failed failed = {.pub_id = {1}};
    online_plan_and_withdraw(test);
    online_call(CHANNELS_STARTED, CHANNELS_OP_SEND, 0);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.older_live, POSTING_CONTENT_LIVE_LEAVING);
    CHECK_EQ_U64(test, online_found.edits_live, 0);
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OLD_ONLINE);
    online_fold(EDITORIAL_PUB_FAILED, &failed, sizeof failed);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.older_live, 0);
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OK);
}

static void t_a_withdrawn_send_without_an_open_call_holds_nothing_back(ctest_t *test) {
    online_plan_and_withdraw(test);
    CHECK(test, online_look() && online_found.send_why == POSTING_APPROVAL_OK);
    online_call(CHANNELS_STARTED, CHANNELS_OP_EDIT, 0);
    CHECK(test, online_look() && online_found.send_why == POSTING_APPROVAL_OK);
    online_call(CHANNELS_STARTED, CHANNELS_OP_SEND, 0);
    online_call(CHANNELS_ENDED, CHANNELS_OP_SEND, CHANNELS_RESULT_AUTH_REFUSED);
    CHECK(test, online_look() && online_found.send_why == POSTING_APPROVAL_OK);
    online_call(CHANNELS_STARTED, CHANNELS_OP_SEND, 0);
    online_call(CHANNELS_ENDED, CHANNELS_OP_SEND, CHANNELS_RESULT_LIVE);
    CHECK(test, online_look() && online_found.send_why == POSTING_APPROVAL_OLD_ONLINE);
}

static void t_a_deletion_asked_again_leaves_the_newer_post_online(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 0);
    online_delete(1, 1);
    online_draft(2, 0);
    online_send(2, 2);
    online_delete(1, 1);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.is_live, 1);
    online_draft(3, 0);
    CHECK(test, posting_content_kit_approve(&online_state, online_post));
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_EDIT_ONLY);
    online_delete(2, 2);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.older_live, POSTING_CONTENT_LIVE_LEAVING);
}

static void t_an_approval_for_a_new_post_ends_when_an_older_message_comes(ctest_t *test) {
    editorial_post_stale stale = {.post_id = {9}, .revision = 2, .reason = EDITORIAL_STALE_EVENT_CHANGED};
    online_open(EDITORIAL_CHAN_CAN_EDIT, 0);
    memset(online_state.pubs, 0, sizeof online_state.pubs);
    memset(online_state.posts, 0, sizeof online_state.posts);
    online_draft(1, 0);
    online_draft(2, 0);
    CHECK(test, posting_content_kit_approve(&online_state, online_post) && online_look());
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OK);
    online_send(1, 1);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OLD_CAME);
    CHECK_EQ_U64(test, online_found.approve_again, 0);
    online_fold(EDITORIAL_POST_STALE, &stale, sizeof stale);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.lost_why, POSTING_APPROVAL_OLD_CAME);
    CHECK_EQ_U64(test, online_found.approve_again, 1);
    CHECK_EQ_U64(test, online_found.edits_live, 1);
}

static void t_a_message_a_person_removed_is_no_longer_online(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_EDIT, 0);
    online_withdraw(1);
    online_draft(2, 0);
    CHECK(test, posting_content_without_number(&online_state, online_post) != NULL);
    online_close(1, EDITORIAL_FOLLOW_CLOSED_SUPERSEDED);
    CHECK(test, online_look() && online_found.without_number == 1 && online_found.edits_live == 1);
    online_close(1, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK(test, online_look() && online_found.without_number == 0 && online_found.edits_live == 0);
    CHECK(test, posting_content_kit_approve(&online_state, online_post));
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_OK);
}

static void t_a_newer_message_stays_online_when_the_old_one_is_removed(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_EDIT, 0);
    online_draft(2, 0);
    online_publish(2, 2);
    online_close(1, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK(test, online_look() && online_found.is_live == 1);
    online_close(7, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK(test, online_look() && online_found.is_live == 1);
    online_close(2, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK(test, online_look() && online_found.is_live == 0);
}

static void t_a_change_of_a_message_that_goes_down_is_not_online(ctest_t *test) {
    editorial_pub_follow_op change = {.pub_id = {2}, .old_pub_id = {1}, .post_id = {9}, .revision = 2, .remote_id_bytes = 2,
                                      .operation = EDITORIAL_FOLLOW_OP_EDIT, .channel = ONLINE_CHANNEL};
    const editorial_pub_due due = {.pub_id = {2}, .post_id = {9}, .revision = 2, .channel = ONLINE_CHANNEL, .mode = 1};
    const editorial_pub_live live = {.pub_id = {2}};
    online_open(EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 0);
    online_draft(2, 0);
    online_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    memcpy(online_room, &change, sizeof change);
    memcpy(online_room + sizeof change, "77", 2);
    online_fold(EDITORIAL_PUB_FOLLOW_OP, online_room, (uint32_t)(sizeof change + 2u));
    online_delete(1, 1);
    online_fold(EDITORIAL_PUB_LIVE, &live, sizeof live);
    online_close(2, EDITORIAL_FOLLOW_CLOSED_SUPERSEDED);
    CHECK(test, online_look() && online_found.is_live == 0 && online_found.older_live == POSTING_CONTENT_LIVE_LEAVING);
    online_draft(3, 0);
    CHECK(test, online_look() && online_found.older_live == POSTING_CONTENT_LIVE_LEAVING && online_found.edits_live == 0);
}

static void t_only_a_channel_that_can_edit_asks_for_the_number(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_DELETE, 0);
    online_draft(2, 0);
    CHECK(test, posting_content_without_number(&online_state, online_post) == NULL);
    CHECK(test, online_look() && online_found.without_number == 0);
    CHECK(test, posting_content_without_number(NULL, online_post) == NULL);
}

static void online_report(uint8_t actor, uint8_t confirmed) {
    editorial_pub_live live = {.pub_id = {1}, .channel = ONLINE_CHANNEL, .actor = actor, .confirmed = confirmed};
    online_fold(EDITORIAL_PUB_LIVE, &live, sizeof live);
}

static void t_only_a_find_by_the_system_opens_a_closed_message_again(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_EDIT, 0);
    online_draft(2, 0);
    online_close(1, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    online_report(EDITORIAL_PUB_ACTOR_PERSON, 1);
    CHECK(test, online_look() && online_found.without_number == 0);
    online_report(EDITORIAL_PUB_ACTOR_SYSTEM, 0);
    CHECK(test, online_look() && online_found.without_number == 0);
    online_report(EDITORIAL_PUB_ACTOR_SYSTEM, 1);
    CHECK(test, online_look() && online_found.without_number == 1);
}

static bool online_at(int64_t now_utc) {
    online_state.times.has_newest = 1;
    online_state.times.newest_us = now_utc * 1000000;
    return online_look();
}

static void t_a_correction_without_an_event_goes_out_at_any_later_time(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_EDIT, 0);
    online_draft(2, 0);
    CHECK(test, posting_content_kit_approve(&online_state, online_post) && online_at(ONLINE_START + 2 * POSTING_PHASE_UNKNOWN_END_S));
    CHECK_EQ_U64(test, online_found.phase, POSTING_PHASE_AHEAD);
    CHECK_EQ_U64(test, online_found.edit_why, POSTING_APPROVAL_OK);
}

static void t_a_correction_goes_out_until_the_event_is_over(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_EDIT, 0);
    online_has_event = true;
    CHECK(test, posting_content_kit_event(&online_state, online_event, ONLINE_START));
    CHECK(test, posting_content_kit_rule(&online_state, ONLINE_CHANNEL, "en"));
    online_draft(1, 0);
    online_draft(2, 0);
    CHECK(test, online_at(ONLINE_START - 1));
    CHECK_EQ_U64(test, online_found.phase, POSTING_PHASE_AHEAD);
    CHECK(test, posting_content_kit_approve(&online_state, online_post) && online_at(ONLINE_START - 1));
    CHECK_EQ_U64(test, online_found.edit_why, POSTING_APPROVAL_OK);
    CHECK(test, online_at(ONLINE_START + 1));
    CHECK_EQ_U64(test, online_found.edit_why, POSTING_APPROVAL_OK);
    CHECK_EQ_U64(test, online_found.phase, POSTING_PHASE_BEGUN);
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_EDIT_ONLY);
    CHECK(test, online_at(ONLINE_START + 2 * POSTING_PHASE_UNKNOWN_END_S));
    CHECK_EQ_U64(test, online_found.phase, POSTING_PHASE_OVER);
    CHECK_EQ_U64(test, online_found.route_why, POSTING_APPROVAL_EVENT_OVER);
    CHECK_EQ_U64(test, online_found.edit_why, POSTING_APPROVAL_EVENT_OVER);
    online_publish(2, 2);
    CHECK(test, online_look() && online_found.route_why != POSTING_APPROVAL_EVENT_OVER);
}

typedef struct online_ask {
    uint16_t flags;
    uint8_t has_event;
    uint8_t change;
} online_ask;

static bool online_open_new_text(const online_ask *ask) {
    const editorial_pub_due due = {.pub_id = {2}, .post_id = {9}, .revision = 2, .channel = ONLINE_CHANNEL, .mode = 1};
    online_open(EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 0);
    memset(online_state.pubs, 0, sizeof online_state.pubs);
    memset(online_state.posts, 0, sizeof online_state.posts);
    online_has_event = ask->has_event != 0;
    if (online_has_event && !posting_content_kit_event(&online_state, online_event, ONLINE_START)) return false;
    if (!posting_content_kit_rule(&online_state, ONLINE_CHANNEL, "en")) return false;
    online_draft(2, 0);
    if (!posting_content_kit_approve(&online_state, online_post)) return false;
    online_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    online_state.channels[ONLINE_CHANNEL - 1].desc.flags = ask->flags;
    return true;
}

static void online_change(uint8_t change) {
    posting_content_event *event = &online_state.events[0];
    posting_content_post *post = &online_state.posts[posting_book_find_post(online_state.posts, online_post)];
    if (change == 1u) event->start_utc += 3600;
    if (change == 2u) event->status = POSTING_CONTENT_STATUS_CANCELLED;
    if (change == 3u) event->status = 0;
    if (change == 4u) post->sent_again = 1u;
    if (change >= 5u) post->approval_form = (uint8_t)(change - 5u);
}

static bool online_new_text_may_go(void) {
    const uint8_t pub_id[EDITORIAL_ID_BYTES] = {2};
    if (!online_look() || !posting_content_lookup(&online_state, pub_id, &online_view)) return true;
    return online_found.send_why == POSTING_APPROVAL_OK || online_view.approved != 0;
}

static uint8_t online_why_after(const editorial_pub_failed *failed) {
    online_fold(EDITORIAL_PUB_FAILED, failed, sizeof *failed);
    return posting_content_held_why(&online_state, failed->pub_id);
}

static void t_a_send_that_simple_held_back_keeps_the_cause(ctest_t *test) {
    const editorial_pub_due due = {.pub_id = {2}, .post_id = {9}, .due_utc = 1800000060, .revision = 2, .channel = ONLINE_CHANNEL, .mode = 1};
    editorial_pub_failed failed = {.pub_id = {2}, .channel = ONLINE_CHANNEL, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .outcome = OUTCALL_OUTCOME_REFUSED};
    online_open(0, 0);
    online_withdraw(1);
    online_draft(2, 0);
    CHECK(test, posting_content_kit_approve(&online_state, online_post));
    CHECK_EQ_U64(test, posting_content_held_why(&online_state, failed.pub_id), POSTING_CONTENT_NOT_HELD);
    online_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    CHECK_EQ_U64(test, online_why_after(&failed), POSTING_APPROVAL_OLD_ONLINE);
    failed.http_status = 400;
    CHECK_EQ_U64(test, online_why_after(&failed), POSTING_CONTENT_NOT_HELD);
    failed.http_status = 0;
    failed.outcome = OUTCALL_OUTCOME_OK;
    CHECK_EQ_U64(test, online_why_after(&failed), POSTING_CONTENT_NOT_HELD);
    failed.outcome = OUTCALL_OUTCOME_REFUSED;
    online_close(1, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK_EQ_U64(test, online_why_after(&failed), POSTING_CONTENT_HELD_UNKNOWN);
}

static void online_check_the_rule(ctest_t *test, const online_ask *ask) {
    CHECK(test, online_open_new_text(ask));
    CHECK(test, ask->change != 0 || online_new_text_may_go());
    online_change(ask->change);
    for (uint8_t older = 1; older <= POSTING_CONTENT_LIVE_LEAVING; older++) {
        online_state.posts[posting_book_find_post(online_state.posts, online_post)].older_live = older;
        CHECK(test, !online_new_text_may_go());
    }
}

static void t_no_new_text_goes_out_while_an_older_message_may_be_online(ctest_t *test) {
    static const uint16_t FLAGS[] = {0, EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_CHAN_CAN_DELETE, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE};
    for (uint8_t flags = 0; flags < 4u; flags++) {
        for (uint8_t change = 0; change < 18u; change++) {
            const online_ask ask = {.flags = FLAGS[flags], .has_event = change % 2u, .change = (uint8_t)(change / 2u)};
            online_check_the_rule(test, &ask);
        }
    }
}

static void online_fill_with_others(void) {
    editorial_pub_due due = {.pub_id = {0xBB}, .post_id = {0xCC}, .revision = 1, .channel = ONLINE_CHANNEL, .mode = 1};
    for (uint32_t number = 0; number < POSTING_CONTENT_PUBS_CAP; number++) {
        memcpy(due.pub_id + 4, &number, sizeof number);
        memcpy(due.post_id + 4, &number, sizeof number);
        online_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    }
}

static void t_a_full_table_still_knows_the_message_of_a_new_text(ctest_t *test) {
    online_open(EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 0);
    online_fill_with_others();
    CHECK_EQ_U64(test, online_state.pubs_dropped, 1);
    online_draft(2, 0);
    CHECK(test, posting_content_kit_approve(&online_state, online_post) && online_look());
    CHECK_EQ_U64(test, online_found.edits_live, 1);
    CHECK_EQ_U64(test, online_found.send_why, POSTING_APPROVAL_EDIT_ONLY);
    CHECK(test, posting_book_online(online_state.pubs, online_post) != NULL);
    online_delete(1, 1);
    CHECK(test, online_look());
    CHECK_EQ_U64(test, online_found.older_live, POSTING_CONTENT_LIVE_LEAVING);
}

static void t_a_closed_message_keeps_its_row_in_a_full_table(ctest_t *test) {
    uint32_t slot;
    online_open(EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 0);
    online_delete(1, 1);
    online_close(1, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    online_fill_with_others();
    slot = posting_book_find_pub(online_state.pubs, (const uint8_t[EDITORIAL_ID_BYTES]){1});
    CHECK(test, slot < POSTING_CONTENT_PUBS_CAP);
    CHECK(test, slot < POSTING_CONTENT_PUBS_CAP && online_state.pubs[slot].is_closed == 1);
    CHECK(test, posting_book_online(online_state.pubs, online_post) == NULL);
}

CTEST_SUITE("posting_content_live",
            {"no_new_text_goes_out_while_an_older_message_may_be_online", t_no_new_text_goes_out_while_an_older_message_may_be_online},
            {"a_send_that_simple_held_back_keeps_the_cause", t_a_send_that_simple_held_back_keeps_the_cause},
            {"a_full_table_still_knows_the_message_of_a_new_text", t_a_full_table_still_knows_the_message_of_a_new_text},
            {"a_closed_message_keeps_its_row_in_a_full_table", t_a_closed_message_keeps_its_row_in_a_full_table},
            {"an_approval_for_a_new_post_ends_when_an_older_message_comes", t_an_approval_for_a_new_post_ends_when_an_older_message_comes},
            {"a_withdrawal_sends_no_new_text_where_nothing_can_be_deleted", t_a_withdrawal_sends_no_new_text_where_nothing_can_be_deleted},
            {"a_new_text_is_not_sent_while_the_old_post_is_online", t_a_new_text_is_not_sent_while_the_old_post_is_online},
            {"a_correction_without_an_event_goes_out_at_any_later_time", t_a_correction_without_an_event_goes_out_at_any_later_time},
            {"a_correction_goes_out_until_the_event_is_over", t_a_correction_goes_out_until_the_event_is_over},
            {"only_a_find_by_the_system_opens_a_closed_message_again", t_only_a_find_by_the_system_opens_a_closed_message_again},
            {"a_change_of_a_message_that_goes_down_is_not_online", t_a_change_of_a_message_that_goes_down_is_not_online},
            {"only_a_channel_that_can_edit_asks_for_the_number", t_only_a_channel_that_can_edit_asks_for_the_number},
            {"a_newer_message_stays_online_when_the_old_one_is_removed", t_a_newer_message_stays_online_when_the_old_one_is_removed},
            {"a_message_a_person_removed_is_no_longer_online", t_a_message_a_person_removed_is_no_longer_online},
            {"the_picture_online_is_the_one_that_was_sent", t_the_picture_online_is_the_one_that_was_sent},
            {"pictures_do_not_hold_up_the_edit_of_a_live_post", t_pictures_do_not_hold_up_the_edit_of_a_live_post},
            {"a_withdrawn_post_stays_live_where_nothing_can_take_it_down", t_a_withdrawn_post_stays_live_where_nothing_can_take_it_down},
            {"a_withdrawn_post_is_sent_as_new_where_it_was_taken_down", t_a_withdrawn_post_is_sent_as_new_where_it_was_taken_down},
            {"a_post_whose_deletion_was_asked_waits_until_it_is_done", t_a_post_whose_deletion_was_asked_waits_until_it_is_done},
            {"a_withdrawn_send_without_an_open_call_holds_nothing_back", t_a_withdrawn_send_without_an_open_call_holds_nothing_back},
            {"a_new_text_waits_for_a_withdrawn_send_on_its_way", t_a_new_text_waits_for_a_withdrawn_send_on_its_way},
            {"a_deletion_asked_again_leaves_the_newer_post_online", t_a_deletion_asked_again_leaves_the_newer_post_online})
