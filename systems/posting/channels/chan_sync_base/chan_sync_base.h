#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_BASE_CHAN_SYNC_BASE_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_BASE_CHAN_SYNC_BASE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_keys/posting_keys_store.h"
#include "systems/posting/shared/posting_media/posting_media.h"

enum {
    CHAN_SYNC_QUEUE_CAP = 64,
    CHAN_SYNC_ASKS_PICTURE = 256,
    CHAN_SYNC_FOLLOW_PLACES = 16,
    CHAN_SYNC_FOLLOW_MOST = 15,
    CHAN_SYNC_MODE_API = 1,
    CHAN_SYNC_MODE_MANUAL = 2,
    CHAN_SYNC_MODE_DESK = 3,
    CHAN_SYNC_ROOM_HOLD_S = 60,
    CHAN_SYNC_PICTURE_WAIT_S = 60,
    CHAN_SYNC_PICTURE_TRIES = 5,
    CHAN_SYNC_CHECKS_MAX = 5,
    CHAN_SYNC_PERSON_ROOM_S = 900,
    CHAN_SYNC_CHECK_BASE_S = 60,
    CHAN_SYNC_CHECK_CAP_S = 900,
    CHAN_SYNC_RETRY_BASE_S = 60,
    CHAN_SYNC_RETRY_CAP_S = 900,
    CHAN_SYNC_RATE_MIN_S = 360,
    CHAN_SYNC_RATE_MAX_S = 3600,
    CHAN_SYNC_BUSY_WAIT_S = 5,
    CHAN_SYNC_KEY_NET_S = 900,
    CHAN_SYNC_KEY_BASE_S = 10,
    CHAN_SYNC_ALERT_STREAK = 5,
    CHAN_SYNC_BUDGET_MS = 10000,
    CHAN_SYNC_ATTEMPTS = 1,
    CHAN_SYNC_CONTAINER_CAP = 32,
    CHAN_SYNC_REFRESH_FLOOR_S = 600,
    CHAN_SYNC_TOKEN_ASK_GAP_S = 60,
    CHAN_SYNC_REFRESH_AFTER_STOP = 1,
    CHAN_SYNC_REFRESH_FOR_LOOK = 2,
    CHAN_SYNC_TOKEN_MARGIN_S = 300,
    CHAN_SYNC_TOKEN_USE_MIN_S = 60,
    CHAN_SYNC_TOKEN_AGAIN_S = 1,
    CHAN_SYNC_CAROUSEL_MAX = POSTING_MEDIA_CAROUSEL_MAX,
    CHAN_SYNC_SCRATCH_BYTES = 40960
};

enum {
    CHAN_NO_ROOM_SEND = 1,
    CHAN_NO_ROOM_FOLLOW = 2
};

enum {
    CHAN_PHASE_FREE = 0,
    CHAN_PHASE_DUE = 1,
    CHAN_PHASE_IN_FLIGHT = 2,
    CHAN_PHASE_UNKNOWN_WAIT = 3,
    CHAN_PHASE_CHECK_IN_FLIGHT = 4
};

typedef enum chan_sync_wait_reason {
    CHAN_WAIT_NONE = 0,
    CHAN_WAIT_NO_DESC = 1,
    CHAN_WAIT_DISABLED = 2,
    CHAN_WAIT_HALTED = 3,
    CHAN_WAIT_SWITCH_OFF = 4,
    CHAN_WAIT_BUSY = 5,
    CHAN_WAIT_RATE_LIMITED = 6,
    CHAN_WAIT_CHECKING = 7,
    CHAN_WAIT_READY = 8,
    CHAN_WAIT_QUOTA = 9,
    CHAN_WAIT_KEY_LOCKED = 10,
    CHAN_WAIT_KEY_AWAY = 11
} chan_sync_wait_reason;

typedef enum chan_sync_key_hold {
    CHAN_KEY_FREE = 0,
    CHAN_KEY_LOCKED = 1,
    CHAN_KEY_AWAY = 2
} chan_sync_key_hold;

typedef enum chan_sync_stage {
    CHAN_STAGE_FIRST = 0,
    CHAN_STAGE_CAROUSEL_ITEM = 1,
    CHAN_STAGE_CAROUSEL = 2,
    CHAN_STAGE_PUBLISH = 3
} chan_sync_stage;

typedef struct chan_sync_channel {
    int64_t last_ok_utc;
    int64_t last_fail_utc;
    int64_t last_refresh_utc;
    uint32_t fail_streak;
    uint32_t wait_s;
    uint16_t flags;
    uint16_t last_fail_status;
    uint8_t channel;
    uint8_t has_desc;
    uint8_t mode;
    uint8_t outcome_class;
    uint8_t service;
    uint8_t enabled;
    uint8_t switch_on;
    uint8_t halted;
    uint8_t halt_reason;
    uint8_t last_ok_set;
    uint8_t last_fail_set;
    uint8_t last_fail_result;
    uint8_t last_fail_outcome;
    uint8_t fresh;
    uint8_t refresh_used;
    uint8_t refresh_pending;
    uint8_t refresh_time_set;
    uint8_t last_ok_remote_bytes;
    uint8_t no_room;
    uint8_t room_hold_s;
    char last_ok_remote_id[CHANNELS_REMOTE_ID_MAX];
    posting_media_quota_state quota;
    int64_t last_post_utc;
    uint32_t min_gap_s;
    uint8_t last_post_set;
    uint8_t wait_is_quota;
    uint16_t token_use_s;
    uint8_t mode_said;
    uint8_t key_hold;
    uint16_t key_left_s;
    uint8_t key_misses;
    uint8_t is_test;
    uint8_t reserved[2];
} chan_sync_channel;

typedef struct chan_sync_item {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    uint8_t post_id[CHANNELS_ID_BYTES];
    int64_t due_utc;
    uint64_t order;
    uint32_t call;
    uint32_t revision;
    uint32_t wait_s;
    uint16_t attempt;
    uint16_t operation;
    uint8_t channel;
    uint8_t phase;
    uint8_t step;
    uint8_t checks_done;
    uint8_t unknown_reason;
    uint8_t fresh;
    uint8_t container_bytes;
    uint8_t retry_count;
    char container_id[CHAN_SYNC_CONTAINER_CAP];
    uint8_t stage;
    posting_media_carousel_state carousel;
    uint8_t is_for_a_hand;
    uint8_t has_left;
    uint8_t reserved[5];
} chan_sync_item;

typedef struct chan_sync_picture {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    int64_t asked_us;
    int64_t said_us;
    uint8_t tries;
    uint8_t said;
    uint8_t reserved[6];
} chan_sync_picture;

typedef enum chan_sync_picture_step {
    CHAN_PICTURE_ASK = 1,
    CHAN_PICTURE_HOLD = 2,
    CHAN_PICTURE_GO = 3,
    CHAN_PICTURE_REPLACED = 4,
    CHAN_PICTURE_GONE = 5,
    CHAN_PICTURE_UNCHECKED = 6
} chan_sync_picture_step;

typedef struct chan_sync_book {
    chan_sync_channel channels[CHANNELS_CHANNELS_MAX];
    chan_sync_item items[CHAN_SYNC_QUEUE_CAP];
    chan_sync_picture pictures[CHANNELS_CHANNELS_MAX];
    uint64_t next_order;
    uint32_t next_call;
    uint32_t wake_s;
    uint32_t ignored;
    uint32_t dropped;
    uint32_t missed_limit_s;
    posting_keys_told keys;
    uint8_t store_runs;
    uint8_t reserved[3];
} chan_sync_book;

typedef struct chan_sync_state {
    chan_sync_book book;
} chan_sync_state;

typedef struct chan_sync_failure {
    int64_t time_utc;
    uint32_t streak;
    uint16_t http_status;
    uint8_t result;
    uint8_t outcall_outcome;
} chan_sync_failure;

typedef struct chan_sync_waiting_info {
    uint32_t total;
    uint32_t switch_off;
    uint32_t halted;
    uint32_t disabled;
    uint32_t busy;
    uint32_t rate_limited;
    uint32_t checking;
    uint32_t ready;
    uint32_t quota;
    uint32_t key;
    chan_sync_wait_reason reason;
} chan_sync_waiting_info;

__attribute__((warn_unused_result)) uint32_t chan_sync_backoff_s(uint32_t base_s, uint32_t cap_s, uint8_t count);
__attribute__((warn_unused_result)) uint32_t chan_sync_next_call_of(const chan_sync_book *book);
__attribute__((warn_unused_result)) bool chan_sync_refresh_floor_ok(const chan_sync_channel *chan, int64_t now_utc);
__attribute__((warn_unused_result)) bool chan_sync_takes_token(uint8_t service);
__attribute__((warn_unused_result)) uint8_t chan_sync_send_step(uint8_t service);
__attribute__((warn_unused_result)) uint16_t chan_sync_token_use(uint32_t life_s);
__attribute__((warn_unused_result)) bool chan_sync_token_held(const chan_sync_channel *chan, int64_t now_utc);
__attribute__((warn_unused_result)) uint32_t chan_sync_token_wait(const chan_sync_channel *chan, int64_t now_utc);
__attribute__((warn_unused_result)) bool chan_sync_refresh_flying(const chan_sync_book *book);
__attribute__((warn_unused_result)) bool chan_sync_look_asks(const chan_sync_channel *chan);
__attribute__((warn_unused_result)) bool chan_sync_chan_flying(const chan_sync_book *book, uint8_t channel);
__attribute__((warn_unused_result)) uint32_t chan_sync_find_by_pub(const chan_sync_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t chan_sync_find_place(const chan_sync_book *book, uint8_t channel, uint8_t kind);
__attribute__((warn_unused_result)) uint8_t chan_sync_room_for(const chan_sync_book *book, uint8_t channel);
__attribute__((warn_unused_result)) bool chan_sync_is_send(const chan_sync_item *item);
__attribute__((warn_unused_result)) int64_t chan_sync_helps_until(const chan_sync_book *book, const chan_sync_item *item, int64_t event_start_utc);
__attribute__((warn_unused_result)) bool chan_sync_look_fits(int64_t until_utc, int64_t now_utc, uint32_t wait_s);
__attribute__((warn_unused_result)) bool chan_sync_too_late(const chan_sync_book *book, const chan_sync_item *item, int64_t now_utc);
__attribute__((warn_unused_result)) uint32_t chan_sync_gap_left(const chan_sync_channel *chan, int64_t now_utc);
__attribute__((warn_unused_result)) uint32_t chan_sync_pick_late(const chan_sync_book *book, uint8_t channel, int64_t now_utc);
__attribute__((warn_unused_result)) uint32_t chan_sync_pick_waiting(const chan_sync_book *book, uint8_t channel);
__attribute__((warn_unused_result)) uint32_t chan_sync_pick_check(const chan_sync_book *book, uint8_t channel);
__attribute__((warn_unused_result)) uint32_t chan_sync_pick_due(const chan_sync_book *book, uint8_t channel, int64_t now_utc);

__attribute__((warn_unused_result)) chan_sync_picture_step chan_sync_picture_gate(const chan_sync_picture *row, const uint8_t pub_id[CHANNELS_ID_BYTES],
                                                                                  int64_t now_us);
void chan_sync_picture_on_wanted(chan_sync_picture *row, const ev_head *head, const channels_picture_wanted *event);
void chan_sync_picture_on_said(chan_sync_picture *row, const ev_head *head, const channels_picture_said *event);
void chan_sync_picture_on_ended(chan_sync_picture *row, const channels_ended *event);
__attribute__((warn_unused_result)) uint32_t chan_sync_picture_hold_s(const chan_sync_book *book, uint8_t channel, int64_t now_us);
__attribute__((warn_unused_result)) uint32_t chan_sync_channel_need(const chan_sync_book *book, uint8_t channel, int64_t now_utc, bool *ready);
__attribute__((warn_unused_result)) bool chan_sync_key_holds(const chan_sync_channel *chan);
__attribute__((warn_unused_result)) bool chan_sync_key_waits(const chan_sync_channel *chan);
__attribute__((warn_unused_result)) bool chan_sync_ended_for_a_key(const channels_ended *event);
void chan_sync_key_on_ended(chan_sync_book *book, const channels_ended *event);
void chan_sync_key_on_store(chan_sync_book *book, const channels_store_seen *event);
__attribute__((warn_unused_result)) bool chan_sync_stop_ends_with_its_key(const chan_sync_book *book, uint8_t channel);
void chan_sync_key_tick(chan_sync_channel *chan, uint64_t step_s);
__attribute__((warn_unused_result)) uint32_t chan_sync_pick_follow(const chan_sync_book *book, uint8_t channel);

__attribute__((warn_unused_result)) const chan_sync_channel *chan_sync_channel_of(const chan_sync_book *book, uint8_t channel);
__attribute__((warn_unused_result)) bool chan_sync_chan_usable(const chan_sync_channel *chan);
__attribute__((warn_unused_result)) bool chan_sync_is_shut(const chan_sync_channel *chan);
__attribute__((warn_unused_result)) bool chan_sync_setting_shuts(const chan_sync_channel *before, uint8_t mode, uint8_t enabled, uint8_t service);
__attribute__((warn_unused_result)) bool chan_sync_is_by_hand(const chan_sync_channel *chan);
__attribute__((warn_unused_result)) bool chan_sync_is_for_a_hand(const chan_sync_book *book, const chan_sync_item *item);
__attribute__((warn_unused_result)) bool chan_sync_refresh_due(const chan_sync_channel *chan);
__attribute__((warn_unused_result)) bool chan_sync_switch_is_on(const chan_sync_book *book, uint8_t channel);
__attribute__((warn_unused_result)) const chan_sync_item *chan_sync_in_flight(const chan_sync_book *book, uint8_t channel);
__attribute__((warn_unused_result)) bool chan_sync_last_success(const chan_sync_book *book, uint8_t channel, int64_t *time_utc);
__attribute__((warn_unused_result)) uint16_t chan_sync_last_success_remote(const chan_sync_book *book, uint8_t channel, const char **out_remote);
__attribute__((warn_unused_result)) bool chan_sync_last_failure(const chan_sync_book *book, uint8_t channel, chan_sync_failure *out);
__attribute__((warn_unused_result)) chan_sync_waiting_info chan_sync_waiting(const chan_sync_book *book, uint8_t channel);

#endif
