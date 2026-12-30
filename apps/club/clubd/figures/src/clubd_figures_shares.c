#include "apps/club/clubd/figures/src/clubd_figures_internal.h"

static uint32_t most_wanting(const uint64_t *rests) {
    uint32_t found = 0;
    for (uint32_t part = 1; part < SYSTEM_CARD_PARTS; part++) found = rests[part] > rests[found] ? part : found;
    return found;
}

void clubd_figures_shares(clubd_figures *held) {
    const uint64_t times[SYSTEM_CARD_PARTS] = {[SYSTEM_CARD_OWN] = held->all.own_us,         [SYSTEM_CARD_DISK] = held->all.sync_us,
                                               [SYSTEM_CARD_SENDING] = held->all.send_us,    [SYSTEM_CARD_QUEUE] = held->all.wait_us,
                                               [SYSTEM_CARD_SERVICE] = held->all.outside_us, [SYSTEM_CARD_ASLEEP] = held->all.still_us};
    uint64_t rests[SYSTEM_CARD_PARTS];
    uint64_t whole = 0;
    int64_t left = FIGURES_HUNDRED;
    for (uint32_t part = 0; part < SYSTEM_CARD_PARTS; part++) whole += times[part];
    if (whole == 0) return;
    for (uint32_t part = 0; part < SYSTEM_CARD_PARTS; part++) {
        held->facts.parts[part] = (int64_t)(times[part] * FIGURES_HUNDRED / whole);
        rests[part] = times[part] * FIGURES_HUNDRED % whole;
        left -= held->facts.parts[part];
    }
    for (; left > 0; left--) {
        const uint32_t part = most_wanting(rests);
        held->facts.parts[part]++;
        rests[part] = 0;
    }
}
