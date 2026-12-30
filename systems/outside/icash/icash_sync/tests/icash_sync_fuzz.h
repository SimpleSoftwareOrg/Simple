#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_TESTS_ICASH_SYNC_FUZZ_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_TESTS_ICASH_SYNC_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { FUZZ_PAYLOAD_BYTES = 80 };

typedef struct fuzz_record {
    const unsigned char *payload;
    uint32_t length;
    int64_t time_us;
    uint64_t seq;
} fuzz_record;

__attribute__((warn_unused_result)) bool icash_sync_fuzz_known(uint16_t operation);
__attribute__((warn_unused_result)) uint32_t icash_sync_fuzz_left_after(const icash_sync_sync *sync, uint32_t count, uint32_t step_s);
__attribute__((warn_unused_result)) bool icash_sync_fuzz_fold_holds(const icash_sync_sync *before, const icash_sync_sync *after, const ev_entry *entry,
                     const fuzz_record *record);
__attribute__((warn_unused_result)) bool icash_sync_fuzz_outputs_hold(const icash_sync_sync *sync, uint16_t kind, const fuzz_record *record);
void icash_sync_fuzz_tie(const icash_sync_sync *sync, const ev_entry *entry, unsigned char *payload, uint8_t tie);
void icash_sync_fuzz_host_world(uint8_t choice);
__attribute__((warn_unused_result)) bool icash_sync_fuzz_host_deliver(const icash_sync_sync *sync, uint16_t kind, const fuzz_record *record, bool stored);
__attribute__((warn_unused_result)) uint32_t icash_sync_fuzz_outputs(void);
__attribute__((warn_unused_result)) uint16_t icash_sync_fuzz_output_kind(uint32_t index);
__attribute__((warn_unused_result)) bool icash_sync_fuzz_output_at(uint32_t index, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool icash_sync_fuzz_output(uint16_t kind, void *into, uint32_t length);
__attribute__((warn_unused_result)) bool icash_sync_fuzz_kinds(const uint16_t *kinds, uint32_t count);
__attribute__((warn_unused_result)) uint32_t icash_sync_fuzz_wakes(clock_wake *first);
__attribute__((warn_unused_result)) const outside_money_money *fuzz_host_money(void);
__attribute__((warn_unused_result)) const outside_venue_venue *icash_sync_fuzz_host_venue(void);
__attribute__((warn_unused_result)) bool fuzz_doubt_held(const ev_entry *entry);
void fuzz_doubt_told(icash_sync_sync *expected, const icash_sync_sync *before, const ev_entry *entry, const unsigned char *payload);
__attribute__((warn_unused_result)) uint32_t fuzz_doubt_owed(const icash_sync_sync *sync);
__attribute__((warn_unused_result)) bool fuzz_doubt_tells(const icash_sync_sync *sync, uint32_t which);
__attribute__((warn_unused_result)) bool fuzz_queue_holds(const icash_sync_sync *before, const icash_sync_sync *after, const uint32_t *ids, uint32_t count);
__attribute__((warn_unused_result)) bool fuzz_backfill_current(const icash_sync_sync *sync);
void fuzz_backfill_end(icash_backfill *backfill, const icash_sync_sync *before, const icash_ended *ended);
void fuzz_backfill_started(icash_backfill *backfill);
void fuzz_backfill_tick(icash_backfill *backfill, uint32_t step_s);
void fuzz_backfill_listed(icash_backfill *backfill, const icash_sync_sync *before, const icash_listed *listed);
void fuzz_backfill_wanted(icash_backfill *backfill, const mix_backfill_wanted *wanted);
__attribute__((warn_unused_result)) bool fuzz_backfill_due(const icash_sync_sync *sync, uint32_t step_s, int64_t now_utc);
__attribute__((warn_unused_result)) bool fuzz_backfill_picked(const icash_sync_sync *sync, const icash_started *started);

#endif
