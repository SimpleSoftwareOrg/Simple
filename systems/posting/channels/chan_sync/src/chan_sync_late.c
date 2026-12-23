#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

static const char unable_text[] = "not done: this channel can no longer do that to a message";
static const char late_text[] = "not sent: its time passed too long ago; to send it, schedule it again";

_Static_assert(sizeof unable_text <= sizeof late_text, "the shorter refusal fits as well");
_Static_assert(sizeof late_text - 1 <= CHANNELS_REFUSAL_TEXT_MAX, "the refusal fits its text");

static bool emit_refusal(const chan_sync_item *item, bool is_unable, ev_out *out) {
    const uint8_t bytes = is_unable ? sizeof unable_text - 1 : sizeof late_text - 1;
    channels_refusal_text refusal;
    unsigned char *tail;
    memset(&refusal, 0, sizeof refusal);
    memcpy(refusal.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    refusal.channel = item->channel;
    refusal.text_bytes = bytes;
    tail = chan_sync_emit_refusal_text(out, &refusal, bytes);
    if (tail == NULL) return false;
    memcpy(tail, is_unable ? unable_text : late_text, bytes);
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

bool chan_sync_refuse_unsent(chan_sync_after *after, uint32_t index, ev_out *out) {
    const chan_sync_item *item = &after->book.items[index];
    channels_ended ended;
    const bool is_unable = has_lost_the_right(after, item);
    if (!is_unable && !chan_sync_too_late(&after->book, item, posting_media_time_utc(after->head.time_us))) return false;
    if (after->refused_late) return true;
    after->refused_late = true;
    if (!emit_refusal(item, is_unable, out)) return true;
    memset(&ended, 0, sizeof ended);
    memcpy(ended.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    ended.operation = item->operation;
    ended.attempt = item->attempt <= CHANNELS_ATTEMPTS_MAX ? item->attempt : CHANNELS_ATTEMPTS_MAX;
    ended.channel = item->channel;
    ended.result = CHANNELS_RESULT_CONTENT_REFUSED;
    ended.step = item->step;
    emit_ended_in_tick(after, &ended, out);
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
