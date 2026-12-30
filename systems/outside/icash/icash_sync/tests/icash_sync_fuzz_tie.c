#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/icash_sync/tests/icash_sync_fuzz.h"

enum { TIE_OPERATIONS = 14, OTHER_SYSTEM = BENCH_SYSTEM + 1 };

static void put32(unsigned char *payload, uint32_t offset, uint32_t value) {
    memcpy(payload + offset, &value, sizeof value);
}

static void put16(unsigned char *payload, uint32_t offset, uint16_t value) {
    memcpy(payload + offset, &value, sizeof value);
}

static uint32_t near_call(const icash_sync_sync *sync, uint8_t tie) {
    return sync->call + ((tie >> 1) & 1u);
}

static uint16_t near_operation(const icash_sync_sync *sync, uint8_t tie) {
    uint16_t next = sync->operation;
    if (((tie >> 2) & 1u) != 0) {
        if (next == UINT16_MAX) return 0u;
        next++;
    }
    return next;
}

static void tie_done(const icash_sync_sync *sync, unsigned char *payload, uint8_t tie) {
    put32(payload, offsetof(outcall_done, call), near_call(sync, tie));
    put16(payload, offsetof(outcall_done, operation), near_operation(sync, tie));
    put16(payload, offsetof(outcall_done, service), (tie & 8u) != 0 ? 0u : ICASH_SYNC_SERVICE);
}

static void tie_refused(const icash_sync_sync *sync, unsigned char *payload, uint8_t tie) {
    uint64_t seq = sync->book[(tie >> 1) % ICASH_SYNC_BOOK_CAP].seq;
    memcpy(payload + offsetof(ev_step_refused, origin_seq), &seq, sizeof seq);
    put16(payload, offsetof(ev_step_refused, origin_system), (tie & 16u) != 0 ? OTHER_SYSTEM : BENCH_SYSTEM);
}

static void tie_book(const icash_sync_sync *sync, unsigned char *payload, uint8_t tie) {
    const icash_sync_sent *sent = &sync->book[(tie >> 1) % ICASH_SYNC_BOOK_CAP];
    put32(payload, offsetof(icash_unsure, change), sent->change);
    put16(payload, offsetof(icash_unsure, operation), sent->operation);
}

static bool tie_call(const icash_sync_sync *sync, const ev_entry *entry, unsigned char *payload, uint8_t tie) {
    if (entry == &icash_started_entry) {
        put32(payload, offsetof(icash_started, call), near_call(sync, tie));
        put16(payload, offsetof(icash_started, operation), (tie >> 2) % TIE_OPERATIONS);
        return true;
    }
    if (entry == &icash_ended_entry || entry == &icash_refusal_text_entry) {
        put32(payload, 0, near_call(sync, tie));
        return true;
    }
    return false;
}

static bool tie_forward(const icash_sync_sync *sync, const ev_entry *entry, unsigned char *payload) {
    if (entry != &pos_change_done_entry && entry != &pos_change_refused_entry && entry != &pos_category_done_entry &&
        entry != &pos_category_refused_entry) {
        return false;
    }
    put32(payload, 0, sync->arg.item_id);
    return true;
}

static void tie_listed(const icash_sync_sync *sync, unsigned char *payload, uint8_t tie) {
    icash_listed listed;
    uint32_t head = sync->backfill.queue[sync->backfill.queue_head % ICASH_BACKFILL_CAP];
    memset(&listed, 0, sizeof listed);
    listed.listing = ICASH_LISTING_COMPLETED;
    if ((tie & 2u) != 0) listed.listing = ICASH_LISTING_BACKFILL;
    listed.count = (tie >> 2) % (ICASH_LISTED_IDS + 1u);
    for (uint32_t index = 0; index < listed.count; index++) {
        listed.ids[index] = (tie & 64u) != 0 && index == 0 && head != 0 ? head : 500u + index * ((tie >> 7) + 1u);
    }
    memcpy(payload, &listed, sizeof listed);
}

static void tie_wanted(unsigned char *payload, uint8_t tie) {
    int32_t first = 20400 + (tie >> 4);
    int32_t span = ((tie >> 1) & 7) * 15;
    mix_backfill_wanted wanted = {.from_night = first, .to_night = first + span};
    memcpy(payload, &wanted, sizeof wanted);
}

void icash_sync_fuzz_tie(const icash_sync_sync *sync, const ev_entry *entry, unsigned char *payload, uint8_t tie) {
    if ((tie & 1u) == 0 || tie_call(sync, entry, payload, tie) || tie_forward(sync, entry, payload)) return;
    if (entry == &icash_listed_entry) tie_listed(sync, payload, tie);
    if (entry == &mix_backfill_wanted_entry) tie_wanted(payload, tie);
    if (entry == &outcall_done_entry) tie_done(sync, payload, tie);
    if (entry == &ev_rt_step_refused_entry) tie_refused(sync, payload, tie);
    if (entry == &icash_unsure_entry) tie_book(sync, payload, tie);
    if (entry == &icash_pull_again_entry) put16(payload, 0, (tie >> 1) % TIE_OPERATIONS);
}
