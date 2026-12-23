#include <stddef.h>

#include "systems/posting/editorial/drafting_book/drafting_book.h"

core_str_t drafting_channel_name(const drafting_state *drafting, uint8_t channel) {
    for (uint32_t slot = 0; slot < DRAFTING_CHANNELS_CAP; slot++) {
        const drafting_channel *found = &drafting->channels[slot];
        if (found->used != 0 && found->channel == channel && found->name_bytes <= EDITORIAL_CHANNEL_NAME_MAX) {
            return (core_str_t){found->name, found->name_bytes};
        }
    }
    return (core_str_t){NULL, 0};
}

core_str_t drafting_event_title(const drafting_state *drafting, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    const drafting_event *event = drafting_event_find(drafting, event_id);
    if (event == NULL || event->name_len > CALENDAR_TEXT_MAX) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){event->name, event->name_len};
}
