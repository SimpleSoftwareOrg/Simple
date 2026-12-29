#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_NEXT_ICASH_SYNC_NEXT_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_NEXT_ICASH_SYNC_NEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_absent/icash_absent.h"
#include "systems/outside/icash/icash_backfill/icash_backfill.h"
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
    ICASH_SYNC_PAGE_ROWS = ICASH_LIST_PAGE_ROWS,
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
    ICASH_SYNC_UTC_OFFSET_S = 7200,
    ICASH_SYNC_REPEATED_S = 3600,
    ICASH_SYNC_PULL_PAGES_MAX = ICASH_LIST_ITEM_PAGES,
    ICASH_SYNC_GROUP_PAGES_MAX = ICASH_LIST_GROUP_PAGES,
    ICASH_SYNC_PASS_PAGES_MAX = ICASH_LIST_PASS_PAGES,
    ICASH_SYNC_SIDE_PAGES_MAX = ICASH_LIST_SIDE_PAGES,
    ICASH_SYNC_RELOGINS_MAX = 3,
    ICASH_SYNC_HEAD_ATTEMPTS_MAX = 3,
    ICASH_SYNC_RETRY_AFTER_MAX_S = 3600,
    ICASH_SYNC_OPEN_SCAN = 64,
    ICASH_SYNC_REASON_BYTES = ICASH_REASON_BYTES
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

enum {
    ICASH_SYNC_ADD_ITEM = 0,
    ICASH_SYNC_ADD_GROUP = 1,
    ICASH_SYNC_ADDS = 2,
    ICASH_SYNC_ADD_SENDS = 2,
    ICASH_SYNC_ADD_LISTINGS = 2,
    ICASH_SYNC_ADD_CUTS = 3,
    ICASH_SYNC_ADD_APART_S = 300
};

typedef struct icash_sync_doubt {
    int64_t absent_utc;
    uint32_t change;
    uint32_t told_rev;
    uint32_t shown_rev;
    uint8_t sends;
    uint8_t listings;
    uint8_t cuts;
    uint8_t reserved;
} icash_sync_doubt;

typedef struct icash_sync_doubts {
    icash_sync_doubt adds[ICASH_SYNC_ADDS];
} icash_sync_doubts;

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
    uint16_t pass_pages;
    uint8_t pass_untimely;
    uint8_t pass_reserved;
    icash_absent absent;
    icash_backfill backfill;
    icash_sync_doubts doubts;
    uint32_t late;
    uint32_t late_reserved;
} icash_sync_sync;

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
_Static_assert(ICASH_BACKFILL_PAGE_ROWS == ICASH_SYNC_PAGE_ROWS, "a backfill page is a page");
_Static_assert(sizeof(icash_sync_doubt) == 24, "an unsure add is 24 bytes");
_Static_assert(sizeof(icash_sync_doubts) == 48, "icash_sync_doubts has no implicit padding");
_Static_assert(offsetof(icash_sync_sync, doubts) == 21360, "the unsure adds follow the backfill");
_Static_assert(offsetof(icash_sync_sync, late) == 21408, "the count of late reads follows the unsure adds");
_Static_assert(sizeof(icash_sync_sync) == 21416, "the sync selector is 21,416 bytes");
_Static_assert(ICASH_SYNC_COUNTS <= 16, "each count has a bit of fresh");
_Static_assert(ICASH_SYNC_QUEUE_CAP <= UINT16_MAX && ICASH_SYNC_FETCHED_CAP <= UINT16_MAX, "a place in a ring fits 16 bits");
_Static_assert((ICASH_ARG_SORT_OFF | ICASH_ARG_UNSORTED | ICASH_ARG_GO_ON) <= UINT8_MAX, "the page flags fit 8 bits");
_Static_assert(OUTCALL_OUTCOME_UNKNOWN <= UINT8_MAX, "an outcome fits 8 bits");

__attribute__((warn_unused_result)) uint32_t icash_sync_left_after(const icash_sync_sync *sync, uint32_t count, uint32_t step_s);
__attribute__((warn_unused_result)) bool icash_sync_pick(const icash_sync_sync *sync, const icash_sync_world *world, const icash_sync_clock *clock,
                                                         icash_started *chosen);
__attribute__((warn_unused_result)) bool icash_sync_running(const icash_sync_sync *sync, const outside_venue_venue *venue, int64_t now_utc);
__attribute__((warn_unused_result)) bool icash_sync_needs_fetch(const icash_sync_sync *sync, const outside_money_money *money, uint32_t receipt,
                                                                uint8_t status);
__attribute__((warn_unused_result)) uint32_t icash_sync_queue_head(const icash_sync_sync *sync);
__attribute__((warn_unused_result)) uint32_t icash_sync_queue_len(const icash_sync_sync *sync);
__attribute__((warn_unused_result)) uint32_t icash_sync_skipped(const icash_sync_sync *sync);
__attribute__((warn_unused_result)) bool icash_sync_backfill_due(const icash_sync_sync *sync, const outside_venue_venue *venue, int64_t now_utc,
                                                                 uint32_t step_s);
__attribute__((warn_unused_result)) clockwake_need icash_sync_need(const icash_sync_sync *sync, const outside_money_money *money,
                                                                   const outside_venue_venue *venue, int64_t time_us);

__attribute__((warn_unused_result)) int64_t icash_sync_seconds(int64_t time_us);
__attribute__((warn_unused_result)) uint32_t icash_sync_add(uint32_t total, uint32_t more);
__attribute__((warn_unused_result)) uint8_t icash_sync_up(uint8_t count);
void icash_sync_set_count(icash_sync_sync *sync, uint32_t count, uint32_t seconds);
__attribute__((warn_unused_result)) bool icash_sync_count_over(const icash_sync_sync *sync, uint32_t count, uint32_t step_s);
void icash_sync_count_down(icash_sync_sync *sync, uint32_t step_s);
__attribute__((warn_unused_result)) uint32_t icash_sync_step_of(uint32_t missed);
__attribute__((warn_unused_result)) uint8_t icash_sync_outcome_of(uint8_t outcome);
void icash_sync_stamp(int64_t *stamp, int64_t seconds);

__attribute__((warn_unused_result)) bool icash_sync_is_list(uint16_t operation);
__attribute__((warn_unused_result)) bool icash_sync_is_group_write(uint16_t operation);
__attribute__((warn_unused_result)) bool icash_sync_is_change_write(uint16_t operation);
__attribute__((warn_unused_result)) bool icash_sync_is_write(uint16_t operation);
__attribute__((warn_unused_result)) bool icash_sync_operation_known(uint16_t operation);

__attribute__((warn_unused_result)) bool icash_sync_is_queued(const icash_sync_sync *sync, uint32_t receipt);
__attribute__((warn_unused_result)) uint32_t icash_sync_queue_at(const icash_sync_sync *sync, uint32_t index);
void icash_sync_queue_push(icash_sync_sync *sync, uint32_t receipt);
void icash_sync_queue_pop(icash_sync_sync *sync);
void icash_sync_remember(icash_sync_sync *sync, uint32_t receipt, uint8_t status);

__attribute__((warn_unused_result)) bool icash_sync_push_moved_on(const outside_money_money *money, uint16_t operation, const icash_arg *arg);
__attribute__((warn_unused_result)) bool icash_sync_live_open(const icash_sync_sync *sync);

typedef enum { ICASH_SYNC_TELL_NOTHING = 0, ICASH_SYNC_TELL_HELD, ICASH_SYNC_TELL_STOP } icash_sync_tell;

typedef struct icash_sync_doubtful {
    core_str_t name;
    uint32_t change;
    uint32_t rev;
} icash_sync_doubtful;

__attribute__((warn_unused_result)) bool icash_sync_add_held(const icash_sync_sync *sync, const outside_money_money *money, uint32_t which);
__attribute__((warn_unused_result)) icash_sync_tell icash_sync_add_tell(const icash_sync_sync *sync, const outside_money_money *money, uint32_t which,
                                                                        icash_sync_doubtful *found);
__attribute__((warn_unused_result)) bool icash_sync_tells(const icash_sync_sync *sync, const outside_money_money *money);

#endif
