#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SENDS_SRC_CHAN_SENDS_INTERNAL_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SENDS_SRC_CHAN_SENDS_INTERNAL_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/chan_sends/chan_sends.h"

void chan_sends_starts_on_started(void *raw, const ev_head *head, const channels_started *event);

#endif
