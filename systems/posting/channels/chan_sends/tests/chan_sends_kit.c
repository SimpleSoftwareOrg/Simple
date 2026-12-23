#include "systems/posting/channels/chan_sends/tests/chan_sends_kit.h"

#include <string.h>

void chan_sends_kit_from(chan_sends_state *state, const uint8_t pub_id[CHANNELS_ID_BYTES], int64_t from_utc) {
    channels_started event = {.call = 1u, .operation = CHANNELS_OP_SEND, .channel = 3u};
    unsigned char payload[sizeof event];
    ev_head head = {.kind = CHANNELS_STARTED, .len = sizeof event, .seq = 1u,
                    .time_us = (from_utc + CHAN_SENDS_CLOCK_S) * 1000000};
    memcpy(event.pub_id, pub_id, CHANNELS_ID_BYTES);
    memcpy(payload, &event, sizeof event);
    chan_sends_module.selectors[0].folds[0].fold(state, &head, payload);
}
