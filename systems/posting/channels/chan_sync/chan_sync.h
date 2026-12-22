#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_CHAN_SYNC_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_CHAN_SYNC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_media/posting_media.h"

_Static_assert(sizeof(chan_sync_channel) == 1248, "chan_sync_channel is 1248 bytes");
_Static_assert(sizeof(chan_sync_item) == 248, "chan_sync_item is 248 bytes");
_Static_assert(sizeof(chan_sync_book) == 35872, "chan_sync_book is 35872 bytes");
_Static_assert(sizeof(chan_sync_state) == 35872, "chan_sync_state is 35872 bytes");
_Static_assert(sizeof(chan_sync_failure) == 16, "chan_sync_failure is 16 bytes");
_Static_assert(sizeof(chan_sync_waiting_info) == 40, "chan_sync_waiting_info is 40 bytes");
_Static_assert(sizeof(chan_sync_book) <= EV_MAX_STATE_BYTES, "state fits runtime cap");
_Static_assert(CHANNELS_CALL_REF_MAX < CHAN_SYNC_CONTAINER_CAP, "container buffer fits ref");

extern const ev_module chan_sync_module;
extern const clockwake_probe chan_sync_clock_probe;

const chan_sync_channel *chan_sync_channel_of(const chan_sync_book *book, uint8_t channel);
bool chan_sync_chan_usable(const chan_sync_channel *chan);
bool chan_sync_refresh_due(const chan_sync_channel *chan);
bool chan_sync_switch_is_on(const chan_sync_book *book, uint8_t channel);
const chan_sync_item *chan_sync_in_flight(const chan_sync_book *book, uint8_t channel);
bool chan_sync_last_success(const chan_sync_book *book, uint8_t channel, int64_t *time_utc);
uint16_t chan_sync_last_success_remote(const chan_sync_book *book, uint8_t channel, const char **out_remote);
bool chan_sync_last_failure(const chan_sync_book *book, uint8_t channel, chan_sync_failure *out);
chan_sync_waiting_info chan_sync_waiting(const chan_sync_book *book, uint8_t channel);
clockwake_need chan_sync_need(const chan_sync_book *book, int64_t time_us);
clockwake_need chan_sync_need_view(const ev_view *view, int64_t time_us);

#endif
