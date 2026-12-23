#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

static uint8_t follow_u8(uint32_t value) {
    uint8_t out = 0;
    if (value <= UINT8_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

static bool sync_id_nonzero(const uint8_t *value) {
    for (uint32_t index = 0; index < CHANNELS_ID_BYTES; index++) {
        if (value[index] != 0) return true;
    }
    return false;
}

static bool follow_meta_valid(const editorial_pub_follow_op *event) {
    if (event->channel < 1 || event->channel > CHANNELS_CHANNELS_MAX) return false;
    if (event->operation != CHANNELS_OP_EDIT && event->operation != CHANNELS_OP_DELETE) return false;
    return event->revision != 0;
}

static bool follow_tail_valid(const ev_head *head, const editorial_pub_follow_op *event, ev_bytes tail) {
    uint32_t remote_bytes = event->remote_id_bytes;
    if (remote_bytes > EDITORIAL_PUB_FOLLOW_REMOTE_MAX) return false;
    if (head->len != sizeof *event + remote_bytes || tail.len != remote_bytes) return false;
    return remote_bytes == 0 || tail.bytes != NULL;
}

static bool follow_ids_valid(const editorial_pub_follow_op *event) {
    if (!sync_id_nonzero(event->pub_id) || !sync_id_nonzero(event->old_pub_id)) return false;
    return sync_id_nonzero(event->post_id);
}

static bool follow_fields_valid(const ev_head *head, const editorial_pub_follow_op *event, ev_bytes tail) {
    if (head == NULL || event == NULL) return false;
    if (!follow_meta_valid(event)) return false;
    return follow_tail_valid(head, event, tail) && follow_ids_valid(event);
}

static void copy_follow_remote(chan_sync_item *item, const editorial_pub_follow_op *event, ev_bytes tail) {
    uint32_t bytes = event->remote_id_bytes;
    item->container_bytes = 0;
    memset(item->container_id, 0, sizeof item->container_id);
    if (bytes == 0 || bytes > CHANNELS_CALL_REF_MAX || tail.bytes == NULL) return;
    memcpy(item->container_id, tail.bytes, bytes);
    item->container_bytes = follow_u8(bytes);
}

static uint32_t alloc_follow_item(chan_sync_book *book, const editorial_pub_follow_op *event) {
    uint32_t index = chan_sync_find_by_pub(book, event->pub_id);
    if (index < CHAN_SYNC_QUEUE_CAP) return index;
    index = chan_sync_find_place(book, event->channel, CHAN_NO_ROOM_FOLLOW);
    if (index == CHAN_SYNC_QUEUE_CAP) {
        chan_sync_note_no_room(book, event->channel, CHAN_NO_ROOM_FOLLOW);
        return index;
    }
    memset(&book->items[index], 0, sizeof book->items[index]);
    memcpy(book->items[index].pub_id, event->pub_id, CHANNELS_ID_BYTES);
    memcpy(book->items[index].post_id, event->post_id, CHANNELS_ID_BYTES);
    book->next_order += 1u;
    book->items[index].order = book->next_order;
    book->items[index].channel = event->channel;
    book->items[index].revision = event->revision;
    book->items[index].phase = CHAN_PHASE_DUE;
    return index;
}

static bool follow_already_queued(const chan_sync_item *item, const editorial_pub_follow_op *event) {
    return item->operation == event->operation && item->revision == event->revision && item->channel == event->channel;
}

static void apply_follow_item(chan_sync_item *item, const editorial_pub_follow_op *event, ev_bytes tail) {
    item->operation = event->operation;
    item->step = CHANNELS_STEP_SINGLE;
    item->attempt = 0;
    item->call = 0;
    item->wait_s = 0;
    item->fresh = 0;
    item->retry_count = 0;
    item->channel = event->channel;
    item->revision = event->revision;
    memcpy(item->post_id, event->post_id, CHANNELS_ID_BYTES);
    copy_follow_remote(item, event, tail);
}

void chan_sync_book_on_pub_follow(chan_sync_book *book, const ev_head *head, const editorial_pub_follow_op *event,
                                  ev_bytes tail) {
    uint32_t index;
    if (book == NULL || !follow_fields_valid(head, event, tail)) return;
    index = alloc_follow_item(book, event);
    if (index == CHAN_SYNC_QUEUE_CAP || follow_already_queued(&book->items[index], event)) return;
    apply_follow_item(&book->items[index], event, tail);
}

void chan_sync_book_on_follow_alert(chan_sync_book *book, const ev_head *head, const editorial_pub_follow_alert *event) {
    (void)head;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        chan_sync_item *item = &book->items[index];
        if (item->phase != CHAN_PHASE_DUE || item->due_utc != 0 || item->channel != event->channel) continue;
        if (item->revision != event->revision || memcmp(item->post_id, event->post_id, CHANNELS_ID_BYTES) != 0) continue;
        memset(item, 0, sizeof *item);
    }
}

void chan_sync_on_pub_follow(const ev_view *view, const ev_head *head, const editorial_pub_follow_op *event,
                             ev_out *out) {
    chan_sync_after *after = chan_sync_begin(view, head, out);
    uint32_t bytes = 0;
    const unsigned char *tail_ptr;
    ev_bytes tail;
    if (after == NULL) return;
    tail_ptr = ev_view_tail(view, &bytes);
    tail = (ev_bytes){.bytes = tail_ptr, .len = bytes};
    chan_sync_book_on_pub_follow(&after->book, head, event, tail);
    chan_sync_wake_after_step(out);
}
