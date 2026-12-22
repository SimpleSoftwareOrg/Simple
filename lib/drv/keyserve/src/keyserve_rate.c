#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

static void keyserve_ring_prune(keyserve_ring *ring, uint64_t now) {
    while (ring->count > 0) {
        uint64_t stamp = ring->stamps[ring->first];
        if (now >= stamp && now - stamp < KEYSERVE_WINDOW_MS) break;
        ring->first = (ring->first + 1u) % KEYSERVE_REFUSALS;
        ring->count--;
    }
}

static void keyserve_ring_note(keyserve_ring *ring, uint64_t now) {
    if (ring->count >= KEYSERVE_REFUSALS) return;
    ring->stamps[(ring->first + ring->count) % KEYSERVE_REFUSALS] = now;
    ring->count++;
}

static keyserve_rate *keyserve_rate_of(keyserve *driver, uint32_t person) {
    keyserve_rate *unused = NULL;
    uint64_t now = keyserve_now(driver);
    for (uint32_t index = 0; index < KEYSERVE_PERSONS; index++) {
        keyserve_rate *rate = &driver->rates[index];
        keyserve_ring_prune(&rate->changes, now);
        keyserve_ring_prune(&rate->refusals, now);
        if (rate->person == person) return rate;
        if (unused == NULL && rate->changes.count == 0 && rate->refusals.count == 0) unused = rate;
    }
    if (unused == NULL) return NULL;
    memset(unused, 0, sizeof *unused);
    unused->person = person;
    return unused;
}

bool keyserve_rate_allows(keyserve *driver, uint32_t person) {
    const keyserve_rate *rate = keyserve_rate_of(driver, person);
    if (rate == NULL) return false;
    return rate->changes.count < KEYSERVE_CHANGES && rate->refusals.count < KEYSERVE_REFUSALS;
}

void keyserve_rate_changed(keyserve *driver, uint32_t person) {
    keyserve_rate *rate = keyserve_rate_of(driver, person);
    if (rate != NULL) keyserve_ring_note(&rate->changes, keyserve_now(driver));
}

void keyserve_rate_refused(keyserve *driver, uint32_t person) {
    keyserve_rate *rate = keyserve_rate_of(driver, person);
    if (rate != NULL) keyserve_ring_note(&rate->refusals, keyserve_now(driver));
}
