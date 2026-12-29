#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_WATCH_CHAN_WATCH_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_WATCH_CHAN_WATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    CHAN_WATCH_CAP = 1024,
    CHAN_WATCH_UNWATCHED_CAP = 1024,
    CHAN_WATCH_LINK_CAP = 1024,
    CHAN_WATCH_MAX_PER_TICK = 8,
    CHAN_WATCH_ABSENT_THRESHOLD = 2,
    CHAN_WATCH_DEFAULT_FIRST_DELAY_S = 600,
    CHAN_WATCH_DEFAULT_REPEAT_S = 21600,
    CHAN_WATCH_DEFAULT_DAYS = 14,
    CHAN_WATCH_MIN_FIRST_DELAY_S = CHANNELS_WATCH_FIRST_MIN_S,
    CHAN_WATCH_MAX_FIRST_DELAY_S = CHANNELS_WATCH_FIRST_MAX_S,
    CHAN_WATCH_MIN_REPEAT_S = CHANNELS_WATCH_REPEAT_MIN_S,
    CHAN_WATCH_MAX_REPEAT_S = CHANNELS_WATCH_REPEAT_MAX_S,
    CHAN_WATCH_MIN_DAYS = CHANNELS_WATCH_DAYS_MIN,
    CHAN_WATCH_MAX_DAYS = CHANNELS_WATCH_DAYS_MAX,
    CHAN_WATCH_RETRY_BASE_S = 60,
    CHAN_WATCH_RETRY_CAP_S = 900,
    CHAN_WATCH_BLIND_LOOKS = 96,
    CHAN_WATCH_RATE_MIN_S = 360,
    CHAN_WATCH_KEY_WAIT_S = 900,
    CHAN_WATCH_RATE_MAX_S = 3600,
    CHAN_WATCH_BUSY_WAIT_S = 5,
    CHAN_WATCH_BUDGET_MS = 10000,
    CHAN_WATCH_ATTEMPTS = 1,
    CHAN_WATCH_CALL_BASE = 1073741824,
    CHAN_WATCH_REASON_NO_DESC = 255,
    CHAN_WATCH_SCRATCH_BYTES = 344064
};

enum {
    CHAN_WATCH_STATE_NONE = 0,
    CHAN_WATCH_STATE_UNWATCHED = 1,
    CHAN_WATCH_STATE_WAITING = 2,
    CHAN_WATCH_STATE_CONFIRMED = 3,
    CHAN_WATCH_STATE_GONE = 4,
    CHAN_WATCH_STATE_REJECTED_AFTER = 5
};

typedef struct chan_watch_policy {
    uint32_t first_delay_s;
    uint32_t repeat_s;
    uint16_t watch_days;
    uint16_t reserved;
} chan_watch_policy;

typedef struct chan_watch_channel {
    uint32_t wait_s;
    uint32_t reactor_call;
    uint8_t channel;
    uint8_t has_desc;
    uint8_t mode_said;
    uint8_t outcome_class;
    uint8_t service;
    uint8_t enabled;
    uint8_t reactor_flying;
    uint8_t fresh;
} chan_watch_channel;

typedef struct chan_watch_item {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint8_t post_id[CHANNELS_ID_BYTES];
    int64_t live_utc;
    int64_t confirmed_utc;
    int64_t gone_utc;
    int64_t until_utc;
    uint64_t order;
    uint32_t call;
    uint32_t wait_s;
    uint32_t error_code;
    uint32_t revision;
    uint16_t remote_id_bytes;
    uint8_t channel;
    uint8_t state;
    uint8_t step;
    uint8_t absent_count;
    uint8_t error_count;
    uint8_t flying;
    uint8_t fresh;
    uint8_t has_until;
    uint8_t alert_sent;
    uint8_t blind_looks;
    uint8_t unseen_told;
    uint8_t owes_list;
    uint8_t reserved[2];
    char remote_id[CHANNELS_REMOTE_ID_MAX];
} chan_watch_item;

typedef struct chan_watch_unwatched_slot {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint8_t post_id[CHANNELS_ID_BYTES];
    int64_t live_utc;
    uint32_t revision;
    uint8_t channel;
    uint8_t reason;
    uint8_t used;
    uint8_t reserved;
} chan_watch_unwatched_slot;

typedef struct chan_watch_link {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint8_t post_id[CHANNELS_ID_BYTES];
    int64_t until_utc;
    uint32_t revision;
    uint8_t has_until;
    uint8_t used;
    uint8_t withdrawn;
    uint8_t reserved;
} chan_watch_link;

typedef struct chan_watch_book {
    chan_watch_channel channels[CHANNELS_CHANNELS_MAX];
    chan_watch_item items[CHAN_WATCH_CAP];
    chan_watch_unwatched_slot unwatched[CHAN_WATCH_UNWATCHED_CAP];
    chan_watch_link links[CHAN_WATCH_LINK_CAP];
    chan_watch_policy policy;
    uint32_t policy_set;
    uint64_t next_order;
    uint32_t next_call;
    uint32_t wake_s;
    uint32_t evicted;
    uint32_t dropped;
} chan_watch_book;

typedef struct chan_watch_state {
    chan_watch_book book;
} chan_watch_state;

typedef struct chan_watch_pub_view {
    int64_t confirmed_utc;
    int64_t gone_utc;
    int64_t until_utc;
    uint32_t next_check_s;
    uint32_t error_code;
    uint8_t state;
    uint8_t channel;
    uint8_t unwatched_reason;
    uint8_t absent_count;
    uint8_t flying;
    uint8_t alert_sent;
    uint8_t has_until;
    uint8_t reserved;
} chan_watch_pub_view;

typedef struct chan_watch_channel_info {
    uint32_t waiting;
    uint32_t confirmed;
    uint32_t gone;
    uint32_t rejected_after;
    uint32_t unwatched;
    uint32_t total_watched;
    uint32_t next_check_s;
    uint32_t hold_s;
    uint8_t watchable;
    uint8_t outcome_class;
    uint8_t reactor_flying;
    uint8_t watch_flying;
    uint8_t reserved[4];
} chan_watch_channel_info;

typedef struct chan_watch_unwatched_entry {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    int64_t live_utc;
    uint8_t channel;
    uint8_t reason;
    uint8_t reserved[6];
} chan_watch_unwatched_entry;

_Static_assert(sizeof(chan_watch_policy) == 12, "chan_watch_policy is 12 bytes");
_Static_assert(sizeof(chan_watch_channel) == 16, "chan_watch_channel is 16 bytes");
_Static_assert(sizeof(chan_watch_item) == 232, "chan_watch_item is 232 bytes");
_Static_assert(sizeof(chan_watch_unwatched_slot) == 48, "chan_watch_unwatched_slot is 48 bytes");
_Static_assert(sizeof(chan_watch_link) == 48, "chan_watch_link is 48 bytes");
_Static_assert(sizeof(chan_watch_book) == 336168, "chan_watch_book is 336168 bytes");
_Static_assert(sizeof(chan_watch_book) <= EV_MAX_STATE_BYTES, "chan_watch state fits runtime cap");
_Static_assert(sizeof(chan_watch_pub_view) == 40, "chan_watch_pub_view is 40 bytes");
_Static_assert(sizeof(chan_watch_channel_info) == 40, "chan_watch_channel_info is 40 bytes");
_Static_assert(sizeof(chan_watch_unwatched_entry) == 32, "chan_watch_unwatched_entry is 32 bytes");

extern const ev_module chan_watch_module;
extern const clockwake_probe chan_watch_clock_probe;

__attribute__((warn_unused_result)) chan_watch_policy chan_watch_policy_of(const chan_watch_book *book);
__attribute__((warn_unused_result)) chan_watch_pub_view chan_watch_of_pub(const chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]);
__attribute__((warn_unused_result)) chan_watch_channel_info chan_watch_of_channel(const chan_watch_book *book, uint8_t channel);
__attribute__((warn_unused_result)) uint32_t chan_watch_unwatched_list(const chan_watch_book *book, uint8_t channel, chan_watch_unwatched_entry *out,
                                                                       uint32_t cap);
__attribute__((warn_unused_result)) clockwake_need chan_watch_need(const chan_watch_book *book, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need chan_watch_need_view(const ev_view *view, int64_t time_us);

#endif
