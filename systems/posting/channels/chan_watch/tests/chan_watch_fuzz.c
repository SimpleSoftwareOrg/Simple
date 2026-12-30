#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

enum { CHAN_WATCH_FUZZ_MAX_STEPS = 48, CHAN_WATCH_FUZZ_MAX_TAIL = 520 };
enum { CHAN_WATCH_FUZZ_BUFFER = 640 };

typedef struct chan_watch_fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t pos;
} chan_watch_fuzz_cursor;

static unsigned char chan_watch_audit_fuzz_buffer[CHAN_WATCH_FUZZ_BUFFER];
static chan_watch_book chan_watch_audit_fuzz_cap_book;
static bool chan_watch_audit_fuzz_cap_ready = false;

static const uint16_t chan_watch_audit_fuzz_kinds[15] = {
    CHANNELS_WATCH_CONFIG,
    CHANNELS_WATCH_STARTED,
    CHANNELS_CONFIRMED,
    CHANNELS_GONE,
    CHANNELS_REJECTED_AFTER,
    CHANNELS_WATCH_UNTIL_SET,
    CHANNELS_ALERT,
    CHANNELS_STARTED,
    CHANNELS_ENDED,
    CHAN_WATCH_BENCH_PUB_LIVE_KIND,
    CHAN_WATCH_BENCH_PUB_FAILED_KIND,
    CHAN_WATCH_BENCH_POST_WITHDRAWN_KIND,
    CHAN_WATCH_BENCH_PUB_DUE_KIND,
    CHAN_WATCH_BENCH_CHANNEL_DESC_KIND,
    CHAN_WATCH_BENCH_CHANNEL_SET_KIND,
};

static const uint32_t chan_watch_audit_fuzz_sizes[15] = {
    sizeof(channels_watch_config),
    sizeof(channels_watch_started),
    sizeof(channels_confirmed),
    sizeof(channels_gone),
    sizeof(channels_rejected_after),
    sizeof(channels_watch_until_set),
    sizeof(channels_alert),
    sizeof(channels_started),
    sizeof(channels_ended),
    sizeof(editorial_pub_live),
    sizeof(editorial_pub_failed),
    sizeof(editorial_post_withdrawn),
    sizeof(editorial_pub_due),
    sizeof(editorial_channel_desc),
    sizeof(editorial_channel_set),
};

static const uint8_t chan_watch_audit_fuzz_tail[15] = {0, 0, 1, 0, 1, 0, 0, 0, 1, 1, 1, 1, 0, 1, 1};

static uint8_t take_byte(chan_watch_fuzz_cursor *cursor) {
    if (cursor->pos >= cursor->size) return 0;
    return cursor->data[cursor->pos++];
}

static uint32_t take_u32(chan_watch_fuzz_cursor *cursor) {
    uint32_t value = 0;
    for (uint32_t shift = 0; shift < 32; shift += 8) {
        value |= (uint32_t)take_byte(cursor) << shift;
    }
    return value;
}

static void take_bytes(chan_watch_fuzz_cursor *cursor, void *out, size_t count) {
    size_t avail = cursor->pos < cursor->size ? cursor->size - cursor->pos : 0;
    size_t copy = avail < count ? avail : count;
    memset(out, 0, count);
    if (copy > 0) memcpy(out, cursor->data + cursor->pos, copy);
    cursor->pos += copy;
}

static void chan_watch_audit_fuzz_set_u16_tail(uint8_t slot, unsigned char *buffer, uint32_t extra) {
    uint32_t offset;
    uint16_t value = (uint16_t)extra;
    if (slot == 2) offset = offsetof(channels_confirmed, remote_id_bytes);
    else if (slot == 4) offset = offsetof(channels_rejected_after, remote_id_bytes);
    else if (slot == 8) offset = offsetof(channels_ended, remote_id_bytes);
    else if (slot == 10) offset = offsetof(editorial_pub_failed, error_bytes);
    else if (slot == 11) offset = offsetof(editorial_post_withdrawn, note_bytes);
    else return;
    memcpy(buffer + offset, &value, sizeof value);
}

static void chan_watch_audit_fuzz_set_live_tail(unsigned char *buffer, uint32_t extra, uint8_t tag) {
    uint16_t remote = 0;
    uint16_t url = 0;
    if ((tag & 3) == 0) {
        remote = (uint16_t)extra;
    } else if ((tag & 3) == 1) {
        remote = extra >= 4 ? 4 : (uint16_t)extra;
        url = (uint16_t)(extra - remote);
    } else if ((tag & 3) == 2) {
        url = (uint16_t)extra;
    } else {
        remote = (uint16_t)(extra / 2);
        url = (uint16_t)(extra - remote);
    }
    memcpy(buffer + offsetof(editorial_pub_live, remote_id_bytes), &remote, sizeof remote);
    memcpy(buffer + offsetof(editorial_pub_live, url_bytes), &url, sizeof url);
}

static void chan_watch_audit_fuzz_set_tail(uint8_t slot, unsigned char *buffer, uint32_t extra, uint8_t tag) {
    uint8_t name = (uint8_t)extra;
    if (slot == 9) {
        chan_watch_audit_fuzz_set_live_tail(buffer, extra, tag);
        return;
    }
    if (slot == 13) {
        memcpy(buffer + offsetof(editorial_channel_desc, name_bytes), &name, sizeof name);
        return;
    }
    if (slot == 14) {
        memcpy(buffer + offsetof(editorial_channel_set, name_bytes), &name, sizeof name);
        return;
    }
    chan_watch_audit_fuzz_set_u16_tail(slot, buffer, extra);
}

static void chan_watch_audit_fuzz_prepare(chan_watch_fuzz_cursor *cursor, uint8_t tag, uint16_t *kind,
                                          uint32_t *length) {
    uint8_t slot = (uint8_t)(tag % 15);
    uint32_t extra = chan_watch_audit_fuzz_tail[slot] != 0 ? (uint32_t)take_byte(cursor) % CHAN_WATCH_FUZZ_MAX_TAIL : 0;
    uint32_t total = chan_watch_audit_fuzz_sizes[slot] + extra;
    take_bytes(cursor, chan_watch_audit_fuzz_buffer, total);
    chan_watch_audit_fuzz_set_tail(slot, chan_watch_audit_fuzz_buffer, extra, take_byte(cursor));
    *kind = chan_watch_audit_fuzz_kinds[slot];
    *length = total;
}

static void fold_stored_one(chan_watch_fuzz_cursor *cursor, uint8_t tag) {
    uint16_t kind = 0;
    uint32_t length = 0;
    chan_watch_audit_fuzz_prepare(cursor, tag, &kind, &length);
    (void)chan_watch_bench_fold(kind, chan_watch_audit_fuzz_buffer, length);
}

static void chan_watch_audit_fuzz_step_stored(chan_watch_fuzz_cursor *cursor, uint8_t tag) {
    uint16_t kind = 0;
    uint32_t length = 0;
    chan_watch_audit_fuzz_prepare(cursor, tag, &kind, &length);
    (void)chan_watch_bench_step(kind, chan_watch_audit_fuzz_buffer, length);
}

static void chan_watch_audit_fuzz_channel_set(chan_watch_fuzz_cursor *cursor) {
    editorial_channel_set event;
    unsigned char buffer[sizeof event + 4];
    memset(&event, 0, sizeof event);
    event.channel = (uint8_t)(take_byte(cursor) % 18);
    event.mode = (uint8_t)(take_byte(cursor) % 5);
    event.enabled = take_byte(cursor);
    event.lang_count = 1;
    event.name_bytes = 4;
    memcpy(buffer, &event, sizeof event);
    memcpy(buffer + sizeof event, "chan", 4);
    (void)chan_watch_bench_step(CHAN_WATCH_BENCH_CHANNEL_SET_KIND, buffer, sizeof buffer);
}

static void chan_watch_audit_fuzz_extra(chan_watch_fuzz_cursor *cursor, uint8_t tag) {
    if ((tag & 3) == 0) {
        (void)chan_watch_bench_post_withdrawn(take_u32(cursor), take_u32(cursor));
    } else if ((tag & 3) == 1) {
        (void)chan_watch_bench_pub_due(take_u32(cursor), take_u32(cursor), take_u32(cursor),
                                       (uint8_t)(take_byte(cursor) % 18));
    } else if ((tag & 3) == 2) {
        chan_watch_audit_fuzz_channel_set(cursor);
    } else {
        (void)chan_watch_bench_set_config(take_u32(cursor), take_u32(cursor), (uint16_t)take_u32(cursor));
    }
}

static void drive_step(chan_watch_fuzz_cursor *cursor, uint8_t tag) {
    uint8_t choice = (uint8_t)(tag % 9);
    if (choice == 0) {
        (void)chan_watch_bench_add_channel((uint8_t)(take_byte(cursor) % 18), (uint8_t)(take_byte(cursor) % 10),
                                      (uint8_t)(take_byte(cursor) % 5), (uint8_t)(take_byte(cursor) % 6));
    } else if (choice == 1) {
        (void)chan_watch_bench_pub_live(take_u32(cursor), (uint8_t)(take_byte(cursor) % 18),
                                   (int64_t)take_u32(cursor), "fz");
    } else if (choice == 2) {
        (void)chan_watch_bench_tick(take_byte(cursor));
    } else if (choice == 3) {
        outcall_done done;
        take_bytes(cursor, &done, sizeof done);
        (void)chan_watch_bench_answer(&done);
    } else if (choice == 4) {
        (void)chan_watch_bench_reactor_start(take_u32(cursor), take_u32(cursor),
                                        (uint8_t)(take_byte(cursor) % 18), (uint8_t)(take_byte(cursor) % 10));
    } else if (choice == 5) {
        (void)chan_watch_bench_reactor_end(take_u32(cursor), take_u32(cursor), (uint8_t)(take_byte(cursor) % 18));
    } else if (choice == 6) {
        (void)chan_watch_bench_start(take_u32(cursor));
    } else if (choice == 7) {
        chan_watch_audit_fuzz_step_stored(cursor, take_byte(cursor));
    } else {
        chan_watch_audit_fuzz_extra(cursor, take_byte(cursor));
    }
}

static void chan_watch_audit_fuzz_cap_channels(chan_watch_book *book) {
    chan_watch_channel *listing = &book->channels[2];
    chan_watch_channel *record = &book->channels[0];
    listing->channel = 3;
    listing->has_desc = 1;
    listing->mode_said = posting_channel_mode_by_descriptor(0, EDITORIAL_MODE_API);
    listing->outcome_class = EDITORIAL_CLASS_LISTING;
    listing->service = 3;
    listing->enabled = 1;
    record->channel = 1;
    record->has_desc = 1;
    record->mode_said = posting_channel_mode_by_descriptor(0, EDITORIAL_MODE_API);
    record->outcome_class = EDITORIAL_CLASS_RECORD_ONLY;
    record->service = 1;
    record->enabled = 1;
}

static void chan_watch_audit_fuzz_cap_links(chan_watch_book *book) {
    for (uint32_t index = 0; index < CHAN_WATCH_LINK_CAP; index++) {
        chan_watch_bench_make_id(book->links[index].pub_id, index + 1);
        book->links[index].used = 1;
    }
    for (uint32_t index = 0; index < CHAN_WATCH_UNWATCHED_CAP; index++) {
        chan_watch_bench_make_id(book->unwatched[index].pub_id, index + 100000);
        book->unwatched[index].used = 1;
        book->unwatched[index].channel = 1;
        book->unwatched[index].reason = EDITORIAL_CLASS_RECORD_ONLY;
        book->unwatched[index].live_utc = CHAN_WATCH_BENCH_BASE_TIME_S;
    }
}

static void chan_watch_audit_fuzz_cap_items(chan_watch_book *book) {
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        chan_watch_item *item = &book->items[index];
        chan_watch_bench_make_id(item->pub_id, index + 200000);
        item->state = CHAN_WATCH_STATE_WAITING;
        item->channel = 3;
        item->wait_s = CHAN_WATCH_DEFAULT_FIRST_DELAY_S;
        item->fresh = 1;
        item->live_utc = CHAN_WATCH_BENCH_BASE_TIME_S;
        item->until_utc = (int64_t)CHAN_WATCH_BENCH_BASE_TIME_S + 14 * 86400;
        item->has_until = 1;
        item->order = index + 1;
    }
}

static void chan_watch_audit_fuzz_build_cap(void) {
    if (chan_watch_audit_fuzz_cap_ready) return;
    memset(&chan_watch_audit_fuzz_cap_book, 0, sizeof chan_watch_audit_fuzz_cap_book);
    chan_watch_audit_fuzz_cap_channels(&chan_watch_audit_fuzz_cap_book);
    chan_watch_audit_fuzz_cap_links(&chan_watch_audit_fuzz_cap_book);
    chan_watch_audit_fuzz_cap_items(&chan_watch_audit_fuzz_cap_book);
    chan_watch_audit_fuzz_cap_ready = true;
}

static void chan_watch_audit_fuzz_capacity(chan_watch_fuzz_cursor *cursor) {
    chan_watch_audit_fuzz_build_cap();
    if (!chan_watch_bench_preset(&chan_watch_audit_fuzz_cap_book)) return;
    (void)chan_watch_bench_pub_due(take_u32(cursor) | 0x20000000u, take_u32(cursor), take_u32(cursor), 3);
    (void)chan_watch_bench_pub_live(take_u32(cursor) | 0x30000000u, 3, (int64_t)take_u32(cursor), "fz");
    (void)chan_watch_bench_pub_live(take_u32(cursor) | 0x40000000u, 1, (int64_t)take_u32(cursor), "fz");
    (void)chan_watch_bench_set_until(take_u32(cursor) | 0x50000000u, 3, (int64_t)take_u32(cursor));
}

static void check_selectors(const chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    chan_watch_unwatched_entry list[8];
    (void)chan_watch_policy_of(book);
    (void)chan_watch_of_pub(book, pub_id);
    (void)chan_watch_need(book, INT64_MIN);
    (void)chan_watch_need(book, (int64_t)CHAN_WATCH_BENCH_BASE_TIME_S * 1000000);
    (void)chan_watch_unwatched_list(book, 0, list, 8);
    for (uint8_t channel = 0; channel <= 17; channel++) {
        (void)chan_watch_of_channel(book, channel);
    }
}

static void chan_watch_audit_fuzz_check_refusals(const chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    chan_watch_unwatched_entry list[2];
    (void)chan_watch_policy_of(NULL);
    (void)chan_watch_of_pub(NULL, pub_id);
    (void)chan_watch_of_pub(book, NULL);
    (void)chan_watch_of_channel(NULL, 3);
    (void)chan_watch_unwatched_list(NULL, 0, list, 2);
    (void)chan_watch_unwatched_list(book, 17, list, 2);
    (void)chan_watch_unwatched_list(book, 0, list, 1);
    (void)chan_watch_need(NULL, INT64_MIN);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    chan_watch_fuzz_cursor cursor = {.data = data, .size = size, .pos = 0};
    uint8_t setup;
    uint8_t stored_count;
    uint8_t step_count;
    uint8_t pub_id[CHANNELS_ID_BYTES];
    if (!chan_watch_bench_open()) return 0;
    setup = take_byte(&cursor);
    if ((setup & 15) == 15) chan_watch_audit_fuzz_capacity(&cursor);
    stored_count = (uint8_t)(take_byte(&cursor) % 15);
    for (uint8_t idx = 0; idx < stored_count && cursor.pos < cursor.size; idx++) {
        fold_stored_one(&cursor, take_byte(&cursor));
    }
    chan_watch_bench_make_id(pub_id, 1);
    check_selectors(chan_watch_bench_book(), pub_id);
    chan_watch_audit_fuzz_check_refusals(chan_watch_bench_book(), pub_id);
    step_count = (uint8_t)(take_byte(&cursor) % CHAN_WATCH_FUZZ_MAX_STEPS);
    for (uint8_t idx = 0; idx < step_count && cursor.pos < cursor.size; idx++) {
        drive_step(&cursor, take_byte(&cursor));
        check_selectors(chan_watch_bench_book(), pub_id);
    }
    return 0;
}
