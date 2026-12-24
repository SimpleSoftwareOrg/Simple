#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

typedef enum late_why {
    LATE_NONE = 0,
    LATE_PASSED = 1,
    LATE_UNABLE = 2,
    LATE_BY_HAND_POST = 3,
    LATE_BY_HAND_CHANGE = 4
} late_why;

static const char *const late_texts[] = {
    "", "not sent: its time passed too long ago; to send it, schedule it again",
    "not done: this channel can no longer do that to a message",
    "not sent: this channel was set to be worked by hand",
    "not done: this channel was set to be worked by hand"};

static bool emit_refusal(const chan_sync_item *item, late_why why, ev_out *out) {
    const char *text = late_texts[why];
    const size_t length = strlen(text);
    channels_refusal_text refusal;
    unsigned char *tail;
    if (length > CHANNELS_REFUSAL_TEXT_MAX) return false;
    memset(&refusal, 0, sizeof refusal);
    memcpy(refusal.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    refusal.channel = item->channel;
    memcpy(&refusal.text_bytes, &length, sizeof refusal.text_bytes);
    tail = chan_sync_emit_refusal_text(out, &refusal, refusal.text_bytes);
    if (tail == NULL) return false;
    memcpy(tail, text, length);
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

static late_why why_unsent(const chan_sync_after *after, const chan_sync_item *item) {
    if (chan_sync_is_for_a_hand(&after->book, item)) {
        return chan_sync_is_send(item) ? LATE_BY_HAND_POST : LATE_BY_HAND_CHANGE;
    }
    if (has_lost_the_right(after, item)) return LATE_UNABLE;
    return chan_sync_too_late(&after->book, item, posting_media_time_utc(after->head.time_us)) ? LATE_PASSED : LATE_NONE;
}

static void fill_ended(channels_ended *ended, const chan_sync_item *item, late_why why) {
    memset(ended, 0, sizeof *ended);
    memcpy(ended->pub_id, item->pub_id, CHANNELS_ID_BYTES);
    ended->operation = item->operation;
    ended->attempt = item->attempt <= CHANNELS_ATTEMPTS_MAX ? item->attempt : CHANNELS_ATTEMPTS_MAX;
    ended->channel = item->channel;
    ended->result = CHANNELS_RESULT_CONTENT_REFUSED;
    ended->step = item->step;
    if (why == LATE_BY_HAND_CHANGE) ended->outcall_outcome = OUTCALL_OUTCOME_REFUSED;
}

bool chan_sync_refuse_unsent(chan_sync_after *after, uint32_t index, ev_out *out) {
    const chan_sync_item *item = &after->book.items[index];
    const late_why why = why_unsent(after, item);
    channels_ended ended;
    if (why == LATE_NONE) return false;
    if (after->refused_late) return true;
    after->refused_late = true;
    if (!emit_refusal(item, why, out)) return true;
    fill_ended(&ended, item, why);
    emit_ended_in_tick(after, &ended, out);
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
    else (void)chan_sync_refuse_unsent(after, index, out);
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
