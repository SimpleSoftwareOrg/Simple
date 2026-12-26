#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

static void offer_action_again(ev_out *out, const pub_follow_action *action) {
    editorial_pub_follow_op operation;
    unsigned char *tail;
    memset(&operation, 0, sizeof operation);
    memcpy(operation.pub_id, action->pub_id, EDITORIAL_ID_BYTES);
    memcpy(operation.old_pub_id, action->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(operation.post_id, action->post_id, EDITORIAL_ID_BYTES);
    operation.revision = action->revision;
    operation.operation = action->operation == CHANNELS_OP_EDIT ? EDITORIAL_FOLLOW_OP_EDIT : EDITORIAL_FOLLOW_OP_DELETE;
    operation.channel = action->channel;
    operation.remote_id_bytes = action->remote_id_bytes;
    tail = pub_follow_emit_pub_follow_op(out, &operation, action->remote_id_bytes);
    if (tail == NULL) return;
    if (action->remote_id_bytes > 0) memcpy(tail, action->remote_id, action->remote_id_bytes);
    ev_commit(out);
}

static pub_follow_hold hold_of_waiting(const ev_view *view, const pub_follow_action *action) {
    const publications_book *book = pub_follow_read_publications(view);
    const publications_record *record = publications_by_id(book, action->old_pub_id);
    if (record == NULL) return PUB_FOLLOW_HOLD_PLACE;
    if (action->operation == CHANNELS_OP_EDIT)
        return pub_follow_change_hold(book, pub_follow_read_content(view), record);
    return pub_follow_deletion_hold(book, pub_follow_read_content(view), record);
}

bool pub_follow_left_to_a_hand(pub_follow_hold hold) { return hold == PUB_FOLLOW_HOLD_TYPED || hold == PUB_FOLLOW_HOLD_HAND; }

uint8_t pub_follow_reason_of(uint8_t operation, pub_follow_hold hold) {
    if (operation == CHANNELS_OP_EDIT) return pub_follow_left_to_a_hand(hold) ? EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED : EDITORIAL_FOLLOW_ALERT_CHANGED;
    if (hold == PUB_FOLLOW_HOLD_CHANNEL) return EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE;
    return hold == PUB_FOLLOW_HOLD_TYPED ? EDITORIAL_FOLLOW_ALERT_PERSON : EDITORIAL_FOLLOW_ALERT_PLACE_MOVED;
}

bool pub_follow_text_is_late(const ev_view *view, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    if (!posting_content_approval_of(pub_follow_read_content(view), post_id, &found)) return false;
    return found.edits_live != 0 && found.route_why == POSTING_APPROVAL_EVENT_OVER;
}

bool pub_follow_is_replaced_or_withdrawn(const ev_view *view, const pub_follow_action *action) {
    const posts_state *posts = pub_follow_read_posts(view);
    const posts_entry *post = posts == NULL ? NULL : posts_find(posts, action->post_id);
    if (post == NULL || action->operation != CHANNELS_OP_EDIT) return false;
    if (post->state == EDITORIAL_POST_WITHDRAWN_STATE || post->state == EDITORIAL_POST_REJECTED_STATE) return true;
    if (post->state == EDITORIAL_POST_STALE_STATE) return true;
    return post->revision > action->revision;
}

static uint16_t pub_follow_words_bytes(const char *words) {
    const size_t bytes = strlen(words);
    uint16_t out = 0;
    if (bytes <= UINT16_MAX) memcpy(&out, &bytes, sizeof out);
    return out;
}

void pub_follow_give_up_change(ev_out *out, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel, const char *words) {
    const uint16_t bytes = pub_follow_words_bytes(words);
    editorial_pub_failed_report report = {.error_bytes = bytes, .channel = channel,
                                          .outcome = CHANNELS_RESULT_CONTENT_REFUSED, .actor = EDITORIAL_PUB_ACTOR_SYSTEM,
                                          .sender = EDITORIAL_PUB_ACTOR_SYSTEM};
    unsigned char *tail;
    memcpy(report.pub_id, pub_id, EDITORIAL_ID_BYTES);
    tail = pub_follow_emit_pub_failed_report(out, &report, bytes);
    if (tail == NULL) return;
    memcpy(tail, words, bytes);
    ev_commit(out);
}

static void leave_to_a_person(const ev_view *view, ev_out *out, const pub_follow_action *action, pub_follow_hold hold) {
    const posts_state *posts = pub_follow_read_posts(view);
    const posts_entry *post = posts == NULL ? NULL : posts_find(posts, action->post_id);
    editorial_pub_follow_alert alert = {.revision = action->revision, .channel = action->channel, .reason = pub_follow_reason_of(action->operation, hold)};
    memcpy(alert.pub_id, action->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, action->post_id, EDITORIAL_ID_BYTES);
    if (post != NULL) memcpy(alert.event_id, post->event_id, EDITORIAL_ID_BYTES);
    (void)pub_follow_emit_pub_follow_alert(out, &alert);
}

bool pub_follow_place_holds(const ev_view *view, const pub_follow_action *action) {
    const publications_record *record = publications_by_id(pub_follow_read_publications(view), action->old_pub_id);
    return sent_place_holds(&(sent_place_source){.content = pub_follow_read_content(view)}, record);
}

bool pub_follow_channel_can(const ev_view *view, const pub_follow_action *action) {
    const uint16_t flag = action->operation == CHANNELS_OP_EDIT ? EDITORIAL_CHAN_CAN_EDIT : EDITORIAL_CHAN_CAN_DELETE;
    return sent_place_channel_can(pub_follow_read_content(view), action->channel, flag);
}

const char *pub_follow_words_of_hold(pub_follow_hold hold) {
    if (hold == PUB_FOLLOW_HOLD_NONE) return "the post was withdrawn, lost its approval or has a newer text";
    if (hold == PUB_FOLLOW_HOLD_TYPED) return "the number of the message was typed by hand";
    if (hold == PUB_FOLLOW_HOLD_HAND) return "this channel is worked by hand";
    if (hold == PUB_FOLLOW_HOLD_POSTED) return "a person posted it by hand";
    if (hold == PUB_FOLLOW_HOLD_CHANNEL) return "this channel can no longer change a message";
    return "this channel has another destination since then";
}

static bool offer_or_leave(const ev_view *view, ev_out *out, const pub_follow_action *action, bool has_given_up) {
    const pub_follow_hold hold = hold_of_waiting(view, action);
    const bool is_late = action->operation == CHANNELS_OP_EDIT && pub_follow_text_is_late(view, action->post_id);
    const bool is_dead = is_late || pub_follow_is_replaced_or_withdrawn(view, action);
    if (hold == PUB_FOLLOW_HOLD_NONE && !is_dead) {
        offer_action_again(out, action);
        return has_given_up;
    }
    if (!is_dead) leave_to_a_person(view, out, action, hold);
    if (action->operation != CHANNELS_OP_EDIT || has_given_up) return has_given_up;
    pub_follow_give_up_change(out, action->pub_id, action->channel,
                              is_late ? "the event is over" : pub_follow_words_of_hold(is_dead ? PUB_FOLLOW_HOLD_NONE : hold));
    return true;
}

void pub_follow_offer_again(const ev_view *view, uint8_t channel, ev_out *out) {
    const pub_follow_state *follow = pub_follow_read_follow(view);
    uint32_t count = pub_follow_count(follow);
    uint32_t offered = 0;
    bool has_given_up = false;
    for (uint32_t index = 0; index < count && offered < PUB_FOLLOW_OFFERS_MAX; index++) {
        const pub_follow_action *action = &follow->actions[index];
        if (action->channel != channel || action->status != PUB_FOLLOW_STATUS_PENDING) continue;
        offered++;
        has_given_up = offer_or_leave(view, out, action, has_given_up);
    }
}
