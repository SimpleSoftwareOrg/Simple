#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_SRC_ICASH_SYNC_PART_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_SRC_ICASH_SYNC_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/icash/icash_sync/src/icash_sync_glue.h"

void icash_sync_fail(icash_sync_sync *sync, const icash_ended *ended, uint8_t outcome, int64_t seconds);
void icash_sync_succeed(icash_sync_sync *sync, const icash_done *done, int64_t seconds);
void icash_sync_absent_track(icash_sync_sync *sync, const icash_queued *queued);
void icash_sync_absent_seen(icash_sync_sync *sync, const icash_listed *listed);
void icash_sync_absent_answered(icash_sync_sync *sync, const icash_done *done, int64_t seconds);
bool icash_sync_absent_answer(const icash_done *done);
bool icash_sync_gone_now(const icash_sync_sync *sync, const outcall_done *done, int64_t seconds);

void icash_sync_book_forward(icash_sync_sync *sync, const ev_head *head, uint32_t change, uint16_t kind);

bool icash_sync_unreadable(uint8_t outcome);
bool icash_sync_is_backfill(uint16_t operation);
bool icash_sync_backfill_current(const icash_sync_sync *sync);
void icash_sync_backfill_end(icash_sync_sync *sync, const icash_ended *ended, const icash_done *done);

#endif
