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

_Static_assert(sizeof(chan_sync_channel) == 1256, "chan_sync_channel is 1256 bytes");
_Static_assert(sizeof(chan_sync_picture) == 40, "chan_sync_picture is 40 bytes");
_Static_assert(sizeof(chan_sync_item) == 248, "chan_sync_item is 248 bytes");
_Static_assert(sizeof(chan_sync_book) == 36656, "chan_sync_book is 36656 bytes");
_Static_assert(sizeof(chan_sync_state) == 36656, "chan_sync_state is 36656 bytes");
_Static_assert(sizeof(chan_sync_failure) == 16, "chan_sync_failure is 16 bytes");
_Static_assert(sizeof(chan_sync_waiting_info) == 44, "chan_sync_waiting_info is 44 bytes");
_Static_assert(sizeof(chan_sync_book) <= EV_MAX_STATE_BYTES, "state fits runtime cap");
_Static_assert(CHANNELS_CALL_REF_MAX < CHAN_SYNC_CONTAINER_CAP, "container buffer fits ref");

extern const ev_module chan_sync_module;
extern const clockwake_probe chan_sync_clock_probe;

__attribute__((warn_unused_result)) clockwake_need chan_sync_need(const chan_sync_book *book, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need chan_sync_need_view(const ev_view *view, int64_t time_us);

#endif
