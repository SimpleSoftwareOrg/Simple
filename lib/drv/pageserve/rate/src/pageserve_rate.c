#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageserve/rate/pageserve_rate.h"

typedef struct pageserve_share {
    uint16_t start;
    uint16_t most;
} pageserve_share;

static const pageserve_share PAGESERVE_SHARES[PAGESERVE_KINDS] = {
    [PAGESERVE_KIND_LOOK] = {0, PAGESERVE_LOOKS},
    [PAGESERVE_KIND_AHEAD] = {PAGESERVE_LOOKS, PAGESERVE_AHEAD},
    [PAGESERVE_KIND_CHANGE] = {PAGESERVE_LOOKS + PAGESERVE_AHEAD, PAGESERVE_CHANGES},
    [PAGESERVE_KIND_RECEIPT] = {PAGESERVE_LOOKS + PAGESERVE_AHEAD + PAGESERVE_CHANGES, PAGESERVE_RECEIPTS},
    [PAGESERVE_KIND_PICTURE] = {PAGESERVE_LOOKS + PAGESERVE_AHEAD + PAGESERVE_CHANGES + PAGESERVE_RECEIPTS, PAGESERVE_PICTURES}};

static bool pageserve_rate_recent(uint64_t moment, uint64_t now) {
    return now < moment || now - moment < PAGESERVE_WINDOW_MS;
}

static void pageserve_counter_expire(pageserve_counter *counter, uint32_t kind, uint64_t now) {
    pageserve_share share = PAGESERVE_SHARES[kind];
    while (counter->count[kind] > 0) {
        uint64_t oldest = counter->stamps[share.start + counter->first[kind]];
        if (pageserve_rate_recent(oldest, now)) return;
        counter->first[kind] = ((counter->first[kind] + 1u) % share.most) & UINT16_MAX;
        counter->count[kind]--;
    }
}

static bool pageserve_counter_empty(pageserve_counter *counter, uint64_t now) {
    bool empty = true;
    for (uint32_t kind = 0; kind < PAGESERVE_KINDS; kind++) {
        pageserve_counter_expire(counter, kind, now);
        empty = empty && counter->count[kind] == 0;
    }
    return empty;
}

static pageserve_counter *pageserve_counter_of(pageserve_counters *counters, uint32_t number, uint64_t now) {
    pageserve_counter *spare = NULL;
    for (uint32_t index = 0; index < PAGESERVE_PERSONS; index++) {
        pageserve_counter *counter = &counters->persons[index];
        if (counter->used && pageserve_counter_empty(counter, now)) counter->used = false;
        if (counter->used && counter->number == number) return counter;
        if (!counter->used && spare == NULL) spare = counter;
    }
    if (spare == NULL) return NULL;
    memset(spare, 0, sizeof *spare);
    spare->number = number;
    spare->used = true;
    return spare;
}

bool pageserve_rate_take(pageserve_counters *counters, uint32_t number, pageserve_kind kind, uint64_t now) {
    pageserve_share share = PAGESERVE_SHARES[kind];
    pageserve_counter *counter = pageserve_counter_of(counters, number, now);
    if (counter == NULL || counter->count[kind] >= share.most) return false;
    counter->stamps[share.start + (uint32_t)(counter->first[kind] + counter->count[kind]) % share.most] = now;
    counter->count[kind]++;
    return true;
}
