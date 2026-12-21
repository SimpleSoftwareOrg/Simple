#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_CHAN_SYNC_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_CHAN_SYNC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_media/posting_media.h"

enum {
    CHAN_SYNC_QUEUE_CAP = 64,
    CHAN_SYNC_CHECKS_MAX = 5,
    CHAN_SYNC_CHECK_BASE_S = 60,
    CHAN_SYNC_CHECK_CAP_S = 900,
    CHAN_SYNC_RETRY_BASE_S = 60,
    CHAN_SYNC_RETRY_CAP_S = 900,
    CHAN_SYNC_RATE_MIN_S = 360,
    CHAN_SYNC_RATE_MAX_S = 3600,
    CHAN_SYNC_BUSY_WAIT_S = 5,
    CHAN_SYNC_ALERT_STREAK = 5,
    CHAN_SYNC_BUDGET_MS = 10000,
    CHAN_SYNC_ATTEMPTS = 1,
    CHAN_SYNC_CONTAINER_CAP = 32,
    CHAN_SYNC_REFRESH_FLOOR_S = 600,
    CHAN_SYNC_CAROUSEL_MAX = POSTING_MEDIA_CAROUSEL_MAX,
    CHAN_SYNC_SCRATCH_BYTES = 40960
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
    CHAN_WAIT_QUOTA = 9
} chan_sync_wait_reason;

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
    uint8_t reserved[2];
    char last_ok_remote_id[CHANNELS_REMOTE_ID_MAX];
    posting_media_quota_state quota;
    uint8_t wait_is_quota;
    uint8_t reserved_quota[7];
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
    uint8_t reserved[7];
} chan_sync_item;

typedef struct chan_sync_book {
    chan_sync_channel channels[CHANNELS_CHANNELS_MAX];
    chan_sync_item items[CHAN_SYNC_QUEUE_CAP];
    uint64_t next_order;
    uint32_t next_call;
    uint32_t wake_s;
    uint32_t ignored;
    uint32_t dropped;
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
    chan_sync_wait_reason reason;
} chan_sync_waiting_info;

_Static_assert(sizeof(chan_sync_channel) == 1240, "chan_sync_channel is 1240 bytes");
_Static_assert(sizeof(chan_sync_item) == 248, "chan_sync_item is 248 bytes");
_Static_assert(sizeof(chan_sync_book) == 35736, "chan_sync_book is 35736 bytes");
_Static_assert(sizeof(chan_sync_state) == 35736, "chan_sync_state is 35736 bytes");
_Static_assert(sizeof(chan_sync_failure) == 16, "chan_sync_failure is 16 bytes");
_Static_assert(sizeof(chan_sync_waiting_info) == 40, "chan_sync_waiting_info is 40 bytes");
_Static_assert(sizeof(chan_sync_book) <= EV_MAX_STATE_BYTES, "state fits runtime cap");
_Static_assert(CHANNELS_CALL_REF_MAX < CHAN_SYNC_CONTAINER_CAP, "container buffer fits ref");

extern const ev_module chan_sync_module;
extern const clockwake_probe chan_sync_clock_probe;

const chan_sync_channel *chan_sync_channel_of(const chan_sync_book *book, uint8_t channel);
bool chan_sync_switch_is_on(const chan_sync_book *book, uint8_t channel);
const chan_sync_item *chan_sync_in_flight(const chan_sync_book *book, uint8_t channel);
bool chan_sync_last_success(const chan_sync_book *book, uint8_t channel, int64_t *time_utc);
uint16_t chan_sync_last_success_remote(const chan_sync_book *book, uint8_t channel, const char **out_remote);
bool chan_sync_last_failure(const chan_sync_book *book, uint8_t channel, chan_sync_failure *out);
chan_sync_waiting_info chan_sync_waiting(const chan_sync_book *book, uint8_t channel);
uint32_t chan_sync_backoff_s(uint32_t base_s, uint32_t cap_s, uint8_t count);
clockwake_need chan_sync_need(const chan_sync_book *book, int64_t time_us);
clockwake_need chan_sync_need_view(const ev_view *view, int64_t time_us);

#endif
