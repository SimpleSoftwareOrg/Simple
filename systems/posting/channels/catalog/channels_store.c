#include <string.h>

#include "systems/posting/channels/catalog/channels_catalog.h"

static const ev_field channels_store_seen_fields[] = {
    {.name = "at_utc", .scalar = EV_I64, .offset = offsetof(channels_store_seen, at_utc), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(channels_store_seen, state), .count = 1,
     .bounded = true, .low = CHANNELS_STORE_OPEN, .high = CHANNELS_STORE_STATE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(channels_store_seen, reserved), .count = 7},
    {.name = "held", .scalar = EV_U8, .offset = offsetof(channels_store_seen, held), .count = CHANNELS_KEYS_MAX,
     .bounded = true, .low = 0, .high = CHANNELS_STORE_KEY_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(channels_store_seen, version), .count = CHANNELS_KEYS_MAX},
};

const ev_entry channels_store_seen_entry = {
    .name = "channels.store_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_store_seen),
    .fields = channels_store_seen_fields,
    .field_count = sizeof channels_store_seen_fields / sizeof channels_store_seen_fields[0]};

static bool channels_store_key_fits(const channels_store_seen *event, uint32_t index) {
    if (event->held[index] > CHANNELS_STORE_KEY_MAX) return false;
    return event->held[index] == CHANNELS_STORE_KEY_NOT_KNOWN || event->state == CHANNELS_STORE_OPEN;
}

bool channels_store_seen_valid(const channels_store_seen *event) {
    static const uint8_t none[sizeof event->reserved] = {0};
    if (event == NULL || event->at_utc < 1 || event->state < CHANNELS_STORE_OPEN || event->state > CHANNELS_STORE_STATE_MAX) return false;
    if (memcmp(event->reserved, none, sizeof none) != 0) return false;
    for (uint32_t index = 0; index < CHANNELS_KEYS_MAX; index++) {
        if (!channels_store_key_fits(event, index)) return false;
    }
    return true;
}

uint32_t channels_store_lacking(uint32_t lacking, const channels_store_seen *event) {
    if (event->state == CHANNELS_STORE_REFUSES) return UINT32_MAX;
    for (uint32_t index = 0; index < CHANNELS_KEYS_MAX; index++) {
        if (event->held[index] == CHANNELS_STORE_KEY_THERE) lacking &= ~(UINT32_C(1) << index);
        else if (event->held[index] != CHANNELS_STORE_KEY_NOT_KNOWN) lacking |= UINT32_C(1) << index;
    }
    return lacking;
}

bool channels_store_key_came(uint32_t lacking, const channels_store_seen *event) {
    for (uint32_t index = 0; index < CHANNELS_KEYS_MAX; index++) {
        if (event->held[index] == CHANNELS_STORE_KEY_THERE && (lacking >> index & 1u) != 0) return true;
    }
    return false;
}
