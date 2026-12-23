#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SENDS_TESTS_CHAN_SENDS_KIT_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SENDS_TESTS_CHAN_SENDS_KIT_H

#include <stdint.h>

#include "systems/posting/channels/chan_sends/chan_sends.h"

void chan_sends_kit_from(chan_sends_state *state, const uint8_t pub_id[CHANNELS_ID_BYTES], int64_t from_utc);

#endif
