#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SENDS_CHAN_SENDS_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SENDS_CHAN_SENDS_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

enum {
    CHAN_SENDS_CAP = 128,
    CHAN_SENDS_CLOCK_S = 300,
    CHAN_SENDS_STATE_BYTES = 4104
};

typedef struct chan_sends_row {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    int64_t start_utc;
    uint64_t order;
} chan_sends_row;

typedef struct chan_sends_state {
    chan_sends_row rows[CHAN_SENDS_CAP];
    uint64_t last_order;
} chan_sends_state;

_Static_assert(sizeof(chan_sends_state) == CHAN_SENDS_STATE_BYTES, "chan_sends_state is 4104 bytes");

extern const ev_module chan_sends_module;

__attribute__((warn_unused_result)) int64_t chan_sends_from(const chan_sends_state *state, const uint8_t pub_id[CHANNELS_ID_BYTES]);

#endif
