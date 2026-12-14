#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_ICASH_SYNC_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_ICASH_SYNC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_absent/icash_absent.h"
#include "systems/outside/icash/icash_running/icash_running.h"
#include "systems/outside/icash/icash_wait/icash_wait.h"
#include "systems/outside/shared/outside_money/outside_money.h"
#include "systems/outside/shared/outside_venue/outside_venue.h"

enum {
    ICASH_SYNC_QUEUE_CAP = 512,
    ICASH_SYNC_FETCHED_CAP = 256,
    ICASH_SYNC_BOOK_CAP = 8,
    ICASH_SYNC_SERVICE = 1,
    ICASH_SYNC_ATTEMPTS = 1,
    ICASH_SYNC_BUDGET_LIST_MS = 15000,
    ICASH_SYNC_BUDGET_MS = 10000,
    ICASH_SYNC_PAGE_ROWS = 100,
    ICASH_SYNC_CATALOG_S = 600,
    ICASH_SYNC_RECEIPTS_RUNNING_S = 120,
    ICASH_SYNC_RECEIPTS_IDLE_S = 900,
    ICASH_SYNC_SIDE_PASS_S = 600,
    ICASH_SYNC_OVERLAP_S = 1800,
    ICASH_SYNC_COMPLETE_LAG_S = 120,
    ICASH_SYNC_ACTIVE_S = 1800,
    ICASH_SYNC_RETRY_BASE_S = 60,
    ICASH_SYNC_RETRY_CAP_S = 900,
    ICASH_SYNC_LIMITED_BASE_S = 10,
    ICASH_SYNC_DETAIL_BUDGET = 900,
    ICASH_SYNC_DETAIL_WINDOW_S = 3600,
    ICASH_SYNC_DETAIL_PAUSE_S = 600,
    ICASH_SYNC_GIVE_UP_S = 60,
    ICASH_SYNC_CONFIG_RETRY_S = 900,
    ICASH_SYNC_DELETED_WINDOW_S = 86400,
    ICASH_SYNC_PULL_PAGES_MAX = 8,
    ICASH_SYNC_GROUP_PAGES_MAX = 2,
    ICASH_SYNC_PASS_PAGES_MAX = 20,
    ICASH_SYNC_SIDE_PAGES_MAX = 10,
    ICASH_SYNC_RELOGINS_MAX = 3,
    ICASH_SYNC_HEAD_ATTEMPTS_MAX = 3,
    ICASH_SYNC_RETRY_AFTER_MAX_S = 3600,
    ICASH_SYNC_OPEN_SCAN = 64,
    ICASH_SYNC_REASON_BYTES = ICASH_REASON_BYTES,
    ICASH_SYNC_SCRATCH_BYTES = 21432
};

enum {
    ICASH_SYNC_BACKFILL_CAP = 4096,
    ICASH_SYNC_BACKFILL_PACE_S = 2,
    ICASH_SYNC_BACKFILL_EVENT_S = 300,
    ICASH_SYNC_BACKFILL_LIMITED_S = 600,
    ICASH_SYNC_BACKFILL_NIGHTS_MAX = 92,
    ICASH_SYNC_UTC_OFFSET_S = 7200
};

enum {
    ICASH_SYNC_COUNT_CALL = 0,
    ICASH_SYNC_COUNT_RETRY = 1,
    ICASH_SYNC_COUNT_CONFIG = 2,
    ICASH_SYNC_COUNT_PAUSE = 3,
    ICASH_SYNC_COUNT_PULL = 4,
    ICASH_SYNC_COUNT_PASS_RUNNING = 5,
    ICASH_SYNC_COUNT_PASS_IDLE = 6,
    ICASH_SYNC_COUNT_DELETED = 7,
    ICASH_SYNC_COUNT_OPEN = 8,
    ICASH_SYNC_COUNTS = 9
};

enum { ICASH_SYNC_OPERATION_NONE = 0, ICASH_SYNC_PHASE_GROUPS = 0, ICASH_SYNC_PHASE_ITEMS = 1 };

enum { ICASH_SYNC_FETCHED_SKIPPED = 0, ICASH_SYNC_NO_SUCH_RECEIPT = ICASH_DONE_NO_SUCH };

typedef struct icash_sync_fetched {
    uint32_t receipt;
    uint8_t status;
    uint8_t reserved[3];
} icash_sync_fetched;

typedef struct icash_sync_sent {
    uint64_t seq;
    uint32_t change;
    uint16_t operation;
    uint8_t open;
    uint8_t reserved;
} icash_sync_sent;

typedef struct icash_sync_backfill {
    int64_t from_utc;
    int64_t until_utc;
    uint32_t offset;
    uint32_t listed;
    uint32_t fetched;
    uint32_t dropped;
    uint32_t pace_s;
    uint32_t asked;
    uint16_t queue_head;
    uint16_t queue_len;
    uint8_t listing;
    uint8_t pace_fresh;
    uint8_t streak;
    uint8_t attempts;
    uint32_t queue[ICASH_SYNC_BACKFILL_CAP];
} icash_sync_backfill;

typedef struct icash_sync_sync {
    icash_arg arg;
    int64_t last_ok_utc;
    int64_t last_failure_utc;
    int64_t pass_listed_utc;
    int64_t pass_from_utc;
    int64_t mark_utc;
    int64_t newest_utc;
    int64_t deleted_from_utc;
    int64_t detail_window_utc;
    uint32_t left_s[ICASH_SYNC_COUNTS];
    uint16_t fresh;
    uint16_t operation;
    uint32_t call;
    uint32_t pull_offset;
    uint32_t pull_prev;
    uint32_t pull_count;
    uint32_t pass_offset;
    uint32_t deleted_offset;
    uint32_t open_offset;
    uint32_t open_prev;
    uint32_t detail_calls;
    uint32_t skipped;
    uint32_t book_next;
    uint32_t reason_call;
    uint16_t queue_head;
    uint16_t queue_len;
    uint16_t fetched_next;
    uint8_t last_outcome;
    uint8_t fail_streak;
    uint8_t limited_streak;
    uint8_t not_configured;
    uint8_t retry_set;
    uint8_t config_set;
    uint8_t pull_active;
    uint8_t pull_wanted;
    uint8_t pull_before_push;
    uint8_t pulled;
    uint8_t sort_off;
    uint8_t pull_unsorted;
    uint8_t pull_phase;
    uint8_t groups_listed;
    uint8_t groups_before_push;
    uint8_t pass_active;
    uint8_t pass_wanted;
    uint8_t pass_overflow;
    uint8_t deleted_active;
    uint8_t deleted_wanted;
    uint8_t open_active;
    uint8_t open_wanted;
    uint8_t open_unsorted;
    uint8_t relogins;
    uint8_t head_attempts;
    uint8_t reason_set;
    char reason[ICASH_SYNC_REASON_BYTES];
    icash_sync_sent book[ICASH_SYNC_BOOK_CAP];
    uint32_t queue[ICASH_SYNC_QUEUE_CAP];
    icash_sync_fetched fetched[ICASH_SYNC_FETCHED_CAP];
    uint32_t wake_s;
    uint32_t wake_reserved;
    icash_absent absent;
    icash_sync_backfill backfill;
} icash_sync_sync;

typedef struct icash_sync_state {
    icash_sync_sync sync;
} icash_sync_state;

typedef struct icash_sync_clock {
    int64_t now_utc;
    uint32_t step_s;
    uint32_t reserved;
} icash_sync_clock;

typedef struct icash_sync_world {
    const outside_money_money *money;
    const outside_venue_venue *venue;
} icash_sync_world;

_Static_assert(sizeof(icash_sync_fetched) == 8, "a fetched entry is 8 bytes");
_Static_assert(sizeof(icash_sync_sent) == 16, "a book entry is 16 bytes");
_Static_assert(offsetof(icash_sync_sync, last_ok_utc) == 56, "icash_sync_sync has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, left_s) == 120, "icash_sync_sync has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, call) == 160, "icash_sync_sync has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, queue_head) == 208, "icash_sync_sync has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, last_outcome) == 214, "icash_sync_sync has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, reason) == 240, "icash_sync_sync has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, book) == 304, "icash_sync_sync has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, queue) == 432, "icash_sync_sync has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, fetched) == 2480, "icash_sync_sync has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, wake_s) == 4528, "icash_sync_sync has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, absent) == 4536, "icash_sync_sync has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, backfill) == 4928, "the backfill follows the absent receipts");
_Static_assert(offsetof(icash_sync_backfill, until_utc) == 8, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, offset) == 16, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, listed) == 20, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, fetched) == 24, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, dropped) == 28, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, pace_s) == 32, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, asked) == 36, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, queue_head) == 40, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, queue_len) == 42, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, listing) == 44, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, pace_fresh) == 45, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, streak) == 46, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, attempts) == 47, "icash_sync_backfill has no implicit padding");
_Static_assert(offsetof(icash_sync_backfill, queue) == 48, "icash_sync_backfill has no implicit padding");
_Static_assert(sizeof(icash_sync_backfill) == 16432, "the backfill is 16,432 bytes");
_Static_assert(sizeof(icash_sync_sync) == 21360, "the sync selector is 21,360 bytes");
_Static_assert(sizeof(icash_sync_state) == 21360, "the module state is the selector");

extern const ev_module icash_sync_module;

uint32_t icash_sync_left_after(const icash_sync_sync *sync, uint32_t count, uint32_t step_s);
bool icash_sync_pick(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock,
                     icash_started *chosen);
bool icash_sync_running(const icash_sync_sync *sync, const outside_venue_venue *venue, int64_t now_utc);
bool icash_sync_needs_fetch(const icash_sync_sync *sync, const outside_money_money *money, uint32_t receipt,
                            uint8_t status);
uint32_t icash_sync_queue_head(const icash_sync_sync *sync);
uint32_t icash_sync_queue_len(const icash_sync_sync *sync);
uint32_t icash_sync_skipped(const icash_sync_sync *sync);
uint32_t icash_sync_backfill_head(const icash_sync_sync *sync);
bool icash_sync_backfill_due(const icash_sync_sync *sync, const outside_venue_venue *venue, int64_t now_utc,
                             uint32_t step_s);
clockwake_need icash_sync_need(const icash_sync_sync *sync, const outside_money_money *money,
                               const outside_venue_venue *venue, int64_t time_us);
clockwake_need icash_sync_need_view(const ev_view *view, int64_t time_us);

extern const clockwake_probe icash_sync_clock_probe;

#endif
