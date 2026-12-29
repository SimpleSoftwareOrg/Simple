#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_SRC_ICASH_SYNC_PART_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_SRC_ICASH_SYNC_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_glue.h"

typedef struct icash_sync_failed {
    const icash_ended *ended;
    int64_t seconds;
    uint8_t outcome;
} icash_sync_failed;

void icash_sync_fail_of(icash_sync_sync *sync, const icash_sync_failed *failed, uint32_t change);
void icash_sync_fail(icash_sync_sync *sync, const icash_ended *ended, uint8_t outcome, int64_t seconds);
void icash_sync_succeed(icash_sync_sync *sync, const icash_done *done, int64_t seconds);
void icash_sync_absent_track(icash_sync_sync *sync, const icash_queued *queued);
void icash_sync_absent_seen(icash_sync_sync *sync, const icash_listed *listed);
void icash_sync_absent_answered(icash_sync_sync *sync, const icash_done *done, int64_t seconds);
__attribute__((warn_unused_result)) bool icash_sync_absent_answer(const icash_done *done);
__attribute__((warn_unused_result)) bool icash_sync_gone_now(const icash_sync_sync *sync, const outcall_done *done, int64_t seconds);

void icash_sync_book_forward(icash_sync_sync *sync, const ev_head *head, uint32_t change, uint16_t kind);

void icash_sync_doubt_unanswered(icash_sync_sync *sync, uint16_t operation, uint32_t change);
void icash_sync_doubt_listed(icash_sync_sync *sync, uint32_t which, int64_t seconds);
void icash_sync_doubt_cut(icash_sync_sync *sync, uint32_t which);
void icash_sync_doubt_told(icash_sync_sync *sync, uint32_t which, const pos_failure *event);
__attribute__((warn_unused_result)) bool icash_sync_doubts_decide(const icash_sync_sync *sync, const outside_money_money *money, ev_out *out);

__attribute__((warn_unused_result)) bool icash_sync_unreadable(uint8_t outcome);
__attribute__((warn_unused_result)) bool icash_sync_is_backfill(uint16_t operation);
__attribute__((warn_unused_result)) bool icash_sync_backfill_current(const icash_sync_sync *sync);
void icash_sync_backfill_end(icash_sync_sync *sync, const icash_ended *ended, const icash_done *done);

#endif
