#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_WHOSE_CHAN_WHOSE_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_WHOSE_CHAN_WHOSE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef enum chan_whose_kind {
    CHAN_WHOSE_OPEN = 0,
    CHAN_WHOSE_OWN = 1,
    CHAN_WHOSE_OTHER = 2,
    CHAN_WHOSE_MAYBE = 3
} chan_whose_kind;

typedef struct chan_whose_look {
    const posting_content_state *content;
    const uint8_t *pub_id;
} chan_whose_look;

chan_whose_kind chan_whose_of(const chan_whose_look *look, core_str_t remote_id);
bool chan_whose_is_closed(const chan_whose_look *look);
int64_t chan_whose_event_start(const chan_whose_look *look);

#endif
