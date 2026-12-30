#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_BACKFILL_ICASH_BACKFILL_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_BACKFILL_ICASH_BACKFILL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    ICASH_BACKFILL_CAP = 4096,
    ICASH_BACKFILL_PAGE_ROWS = 100,
    ICASH_BACKFILL_PACE_S = 6,
    ICASH_BACKFILL_EVENT_S = 300,
    ICASH_BACKFILL_LIMITED_S = 600,
    ICASH_BACKFILL_BASE_S = 60,
    ICASH_BACKFILL_TOP_S = 900,
    ICASH_BACKFILL_WAIT_MAX_S = 3600,
    ICASH_BACKFILL_STREAK_MAX = 8,
    ICASH_BACKFILL_ATTEMPTS_MAX = 3,
    ICASH_BACKFILL_NIGHTS_MAX = 92,
    ICASH_BACKFILL_UTC_OFFSET_S = 7200
};

typedef struct icash_backfill {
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
    uint32_t queue[ICASH_BACKFILL_CAP];
} icash_backfill;

_Static_assert(offsetof(icash_backfill, offset) == 16, "icash_backfill has no implicit padding");
_Static_assert(offsetof(icash_backfill, queue_head) == 40, "icash_backfill has no implicit padding");
_Static_assert(offsetof(icash_backfill, queue) == 48, "icash_backfill has no implicit padding");
_Static_assert(sizeof(icash_backfill) == 16432, "the backfill is 16,432 bytes");

__attribute__((warn_unused_result)) bool icash_backfill_nights_fit(int32_t from_night, int32_t to_night);
void icash_backfill_open(icash_backfill *backfill, int32_t from_night, int32_t to_night);
void icash_backfill_push(icash_backfill *backfill, uint32_t receipt);
void icash_backfill_pop(icash_backfill *backfill);
__attribute__((warn_unused_result)) uint32_t icash_backfill_head(const icash_backfill *backfill);
__attribute__((warn_unused_result)) bool icash_backfill_page_is(const icash_backfill *backfill, int64_t from_utc, int64_t mark_utc, uint32_t offset);
__attribute__((warn_unused_result)) bool icash_backfill_work(const icash_backfill *backfill);
__attribute__((warn_unused_result)) uint32_t icash_backfill_left(const icash_backfill *backfill, uint32_t step_s);
__attribute__((warn_unused_result)) bool icash_backfill_ready(const icash_backfill *backfill, uint32_t step_s);
void icash_backfill_started(icash_backfill *backfill);
void icash_backfill_tick(icash_backfill *backfill, uint32_t step_s);
void icash_backfill_wait(icash_backfill *backfill, uint32_t seconds);
void icash_backfill_limited(icash_backfill *backfill, uint32_t retry_after_s);
void icash_backfill_failed(icash_backfill *backfill);
void icash_backfill_page_done(icash_backfill *backfill, bool last, uint32_t rows);
void icash_backfill_lines_done(icash_backfill *backfill);
void icash_backfill_unreadable(icash_backfill *backfill, bool page);
void icash_backfill_refused(icash_backfill *backfill, bool counted, bool page);
void icash_backfill_page(const icash_backfill *backfill, int64_t *from_utc, int64_t *mark_utc, uint32_t *offset);

#endif
