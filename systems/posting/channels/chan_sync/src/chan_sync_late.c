#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

_Static_assert((int)CHAN_SYNC_ASKS_PICTURE == (int)EDITORIAL_CHAN_ASKS_PICTURE, "the base names the flag of the catalog");

static const char unable_text[] = "not done: this channel can no longer do that to a message";
static const char not_free_text[] = "not sent: an older message of this post is online or could be";
static const char no_room_text[] = "not sent: Simple has no room for another message";
static const char late_text[] = "not sent: its time passed too long ago; to send it, schedule it again";
static const char quiet_text[] = "not sent: its day was made a quiet day while it waited to leave";
static const char online_text[] = "not sent: this post is online already";
static const char hand_post_text[] = "not sent: this channel was set to be worked by hand";
static const char hand_change_text[] = "not done: this channel was set to be worked by hand";
static const char replaced_text[] = "not sent: its picture was replaced since it was written; look at it, edit the post, approve again";
static const char gone_text[] = "not sent: its picture is gone from the store; edit the post";
static const char unchecked_text[] =
    "not sent: the picture store gave no answer, so nobody knows whether the picture is the approved one";

typedef enum refused_why {
    REFUSED_NOT = 0,
    REFUSED_UNABLE = 1,
    REFUSED_NOT_FREE = 2,
    REFUSED_NO_ROOM = 3,
    REFUSED_LATE = 4,
    REFUSED_BY_HAND_POST = 5,
    REFUSED_BY_HAND_CHANGE = 6,
    REFUSED_QUIET = 7,
    REFUSED_ONLINE = 8,
    REFUSED_REPLACED = 9,
    REFUSED_GONE = 10,
    REFUSED_UNCHECKED = 11,
    REFUSED_WHYS = 12
} refused_why;

static const core_str_t refused_text[REFUSED_WHYS] = {
    [REFUSED_UNABLE] = {unable_text, sizeof unable_text - 1},
    [REFUSED_NOT_FREE] = {not_free_text, sizeof not_free_text - 1},
    [REFUSED_NO_ROOM] = {no_room_text, sizeof no_room_text - 1},
    [REFUSED_LATE] = {late_text, sizeof late_text - 1},
    [REFUSED_QUIET] = {quiet_text, sizeof quiet_text - 1},
    [REFUSED_ONLINE] = {online_text, sizeof online_text - 1},
    [REFUSED_BY_HAND_POST] = {hand_post_text, sizeof hand_post_text - 1},
    [REFUSED_BY_HAND_CHANGE] = {hand_change_text, sizeof hand_change_text - 1},
    [REFUSED_REPLACED] = {replaced_text, sizeof replaced_text - 1},
    [REFUSED_GONE] = {gone_text, sizeof gone_text - 1},
    [REFUSED_UNCHECKED] = {unchecked_text, sizeof unchecked_text - 1},
};

_Static_assert(sizeof unchecked_text - 1 <= CHANNELS_REFUSAL_TEXT_MAX, "the longest refusal fits its text");
_Static_assert(sizeof replaced_text <= sizeof unchecked_text && sizeof gone_text <= sizeof unchecked_text, "so do the pictures' own");
_Static_assert(sizeof late_text <= sizeof unchecked_text, "and the late one");
_Static_assert(sizeof not_free_text <= sizeof late_text && sizeof no_room_text <= sizeof late_text, "the other refusals fit as well");
_Static_assert(sizeof unable_text <= sizeof late_text && sizeof quiet_text <= sizeof late_text, "the shortest one too");
_Static_assert(sizeof online_text <= sizeof late_text, "and what is online");
_Static_assert(sizeof hand_post_text <= sizeof late_text && sizeof hand_change_text <= sizeof late_text, "and what is left to a person");

static bool emit_refusal(const chan_sync_item *item, refused_why why, ev_out *out) {
    const core_str_t text = refused_text[why];
    channels_refusal_text refusal;
    unsigned char *tail;
    memset(&refusal, 0, sizeof refusal);
    memcpy(refusal.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    refusal.channel = item->channel;
    refusal.text_bytes = core_at_most_u8(text.len, CHANNELS_REFUSAL_TEXT_MAX);
    tail = chan_sync_emit_refusal_text(out, &refusal, refusal.text_bytes);
    if (tail == NULL) return false;
    memcpy(tail, text.ptr, text.len);
    ev_commit(out);
    return true;
}

static void emit_ended_in_tick(chan_sync_after *after, const channels_ended *ended, ev_out *out) {
    ev_bytes none = {.bytes = NULL, .len = 0};
    if (chan_sync_emit_ended(out, ended, 0) == NULL) return;
    ev_commit(out);
    chan_sync_book_on_ended(&after->book, &after->head, ended, none);
}

static bool has_lost_the_right(const chan_sync_after *after, const chan_sync_item *item) {
    const uint16_t flags = after->book.channels[item->channel - 1].flags;
    if (item->operation == CHANNELS_OP_EDIT) return (flags & EDITORIAL_CHAN_CAN_EDIT) == 0;
    return item->operation == CHANNELS_OP_DELETE && (flags & EDITORIAL_CHAN_CAN_DELETE) == 0;
}

static refused_why other_message_why(const chan_sync_after *after, const chan_sync_item *item) {
    posting_book_answer answer;
    if (item->operation != CHANNELS_OP_SEND && item->operation != CHANNELS_OP_PUBLISH_STEP) return REFUSED_NOT;
    answer = posting_content_out_of_pub(after->content, item->pub_id);
    if (answer.has_own_row == 0) return REFUSED_NO_ROOM;
    return answer.out == POSTING_BOOK_OUT_NONE ? REFUSED_NOT : REFUSED_NOT_FREE;
}

static refused_why last_look_why(const chan_sync_after *after, const chan_sync_item *item) {
    const posting_content_call call = {.pub_id = item->pub_id, .time_us = after->head.time_us, .operation = item->operation};
    const posting_stay why = posting_content_stays(after->content, &call);
    if (why == POSTING_STAY_ONLINE) return REFUSED_ONLINE;
    if (why == POSTING_STAY_LATE) return REFUSED_LATE;
    return why == POSTING_STAY_QUIET ? REFUSED_QUIET : REFUSED_NOT;
}

static bool asks_picture(const chan_sync_after *after, const chan_sync_item *item) {
    posting_content_pictures found = {0};
    if (!chan_sync_is_send(item) || (after->book.channels[item->channel - 1].flags & EDITORIAL_CHAN_ASKS_PICTURE) == 0) return false;
    return posting_content_picture_count(after->content, item->post_id, &found) && found.ready > 0;
}

chan_sync_picture_step chan_sync_picture_of(const chan_sync_after *after, const chan_sync_item *item) {
    if (!asks_picture(after, item)) return CHAN_PICTURE_GO;
    if (posting_content_since(after->content, item->post_id) <= 0) return CHAN_PICTURE_UNCHECKED;
    return chan_sync_picture_gate(&after->book.pictures[item->channel - 1], item->pub_id, after->head.time_us);
}

static refused_why picture_why(const chan_sync_after *after, const chan_sync_item *item) {
    const chan_sync_picture_step step = chan_sync_picture_of(after, item);
    if (step == CHAN_PICTURE_REPLACED) return REFUSED_REPLACED;
    if (step == CHAN_PICTURE_GONE) return REFUSED_GONE;
    return step == CHAN_PICTURE_UNCHECKED ? REFUSED_UNCHECKED : REFUSED_NOT;
}

static refused_why refusal_of(const chan_sync_after *after, const chan_sync_item *item) {
    const refused_why why = other_message_why(after, item);
    if (why == REFUSED_NOT_FREE) return why;
    if (chan_sync_is_for_a_hand(&after->book, item)) return chan_sync_is_send(item) ? REFUSED_BY_HAND_POST : REFUSED_BY_HAND_CHANGE;
    if (has_lost_the_right(after, item)) return REFUSED_UNABLE;
    if (why != REFUSED_NOT) return why;
    if (chan_sync_too_late(&after->book, item, posting_media_time_utc(after->head.time_us))) return REFUSED_LATE;
    const refused_why stays = last_look_why(after, item);
    return stays != REFUSED_NOT ? stays : picture_why(after, item);
}

static void fill_ended(channels_ended *ended, const chan_sync_item *item, refused_why why) {
    memset(ended, 0, sizeof *ended);
    memcpy(ended->pub_id, item->pub_id, CHANNELS_ID_BYTES);
    ended->operation = item->operation;
    ended->attempt = item->attempt <= CHANNELS_ATTEMPTS_MAX ? item->attempt : CHANNELS_ATTEMPTS_MAX;
    ended->channel = item->channel;
    ended->result = CHANNELS_RESULT_CONTENT_REFUSED;
    ended->reason = why == REFUSED_NOT_FREE ? CHANNELS_REFUSED_NOT_FREE : 0;
    ended->step = item->step;
    if (why == REFUSED_BY_HAND_CHANGE) ended->outcall_outcome = OUTCALL_OUTCOME_REFUSED;
}

void chan_sync_tell_refusal(chan_sync_after *after, uint32_t index, ev_out *out) {
    const chan_sync_item *item = &after->book.items[index];
    const refused_why why = refusal_of(after, item);
    channels_ended ended;
    if (why == REFUSED_NOT || after->refused_late) return;
    after->refused_late = true;
    if (!emit_refusal(item, why, out)) return;
    fill_ended(&ended, item, why);
    emit_ended_in_tick(after, &ended, out);
}

bool chan_sync_refuse_unsent(chan_sync_after *after, uint32_t index, ev_out *out) {
    if (refusal_of(after, &after->book.items[index]) == REFUSED_NOT) return false;
    chan_sync_tell_refusal(after, index, out);
    return true;
}

static void give_up_the_look(chan_sync_after *after, uint32_t index, ev_out *out) {
    const chan_sync_item *item = &after->book.items[index];
    channels_alert alert;
    if (after->refused_late) return;
    after->refused_late = true;
    memset(&alert, 0, sizeof alert);
    memcpy(alert.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    alert.failure_count = item->checks_done;
    alert.channel = item->channel;
    alert.reason = CHANNELS_ALERT_UNKNOWN_GAVE_UP;
    if (chan_sync_emit_alert(out, &alert)) chan_sync_book_on_alert(&after->book, &after->head, &alert);
}

bool chan_sync_hand_over(chan_sync_after *after, uint8_t channel, ev_out *out) {
    const uint32_t index = chan_sync_pick_waiting(&after->book, channel);
    if (index == CHAN_SYNC_QUEUE_CAP) return false;
    if (after->book.items[index].phase == CHAN_PHASE_UNKNOWN_WAIT) give_up_the_look(after, index, out);
    else chan_sync_tell_refusal(after, index, out);
    return true;
}

static bool room_due(const chan_sync_book *book, uint8_t channel) {
    return chan_sync_room_for(book, channel) != 0 && book->channels[channel - 1].room_hold_s == 0;
}

void chan_sync_tell_room(chan_sync_after *after, ev_out *out) {
    uint8_t channel = 1;
    uint8_t kind;
    channels_ended ended;
    while (channel <= CHANNELS_CHANNELS_MAX && !room_due(&after->book, channel)) channel++;
    if (channel > CHANNELS_CHANNELS_MAX) return;
    kind = chan_sync_room_for(&after->book, channel);
    memset(&ended, 0, sizeof ended);
    ended.operation = kind == CHAN_NO_ROOM_FOLLOW ? CHANNELS_OP_EDIT : CHANNELS_OP_SEND;
    ended.channel = channel;
    ended.result = CHANNELS_RESULT_QUEUE_BUSY;
    emit_ended_in_tick(after, &ended, out);
}

uint32_t chan_sync_room_need(const chan_sync_book *book, uint8_t channel, bool *ready) {
    if (chan_sync_room_for(book, channel) == 0) return UINT32_MAX;
    if (book->channels[channel - 1].room_hold_s != 0) return book->channels[channel - 1].room_hold_s;
    *ready = true;
    return UINT32_MAX;
}
