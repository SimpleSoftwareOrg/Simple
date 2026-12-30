#include <string.h>

#include "lib/base/core/parse.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

static const ev_field channels_key_changed_fields[] = {
    {.name = "at_utc", .scalar = EV_I64, .offset = offsetof(channels_key_changed, at_utc), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "change", .scalar = EV_U32, .offset = offsetof(channels_key_changed, change), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(channels_key_changed, person), .count = 1},
    {.name = "fingerprint", .scalar = EV_U8, .offset = offsetof(channels_key_changed, fingerprint),
     .count = CHANNELS_KEY_FINGERPRINT_BYTES},
    {.name = "key", .scalar = EV_U8, .offset = offsetof(channels_key_changed, key), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_KEYS_MAX},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(channels_key_changed, action), .count = 1,
     .bounded = true, .low = CHANNELS_KEY_SET, .high = CHANNELS_KEY_ACTION_MAX},
    {.name = "is_set", .scalar = EV_U8, .offset = offsetof(channels_key_changed, is_set), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "has_previous", .scalar = EV_U8, .offset = offsetof(channels_key_changed, has_previous), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_key_changed, reserved), .count = 4},
};

const ev_entry channels_key_changed_entry = {
    .name = "channels.key_changed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_key_changed),
    .fields = channels_key_changed_fields,
    .field_count = sizeof channels_key_changed_fields / sizeof channels_key_changed_fields[0]};

static const ev_field channels_key_page_fields[] = {
    {.name = "address_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(channels_key_page, address_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_KEY_PAGE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_key_page, reserved), .count = 6},
};

const ev_entry channels_key_page_entry = {
    .name = "channels.key_page", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_key_page),
    .fields = channels_key_page_fields,
    .field_count = sizeof channels_key_page_fields / sizeof channels_key_page_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CHANNELS_KEY_PAGE_MAX};

enum { CHANNELS_KEY_NEED_ZERO = 0, CHANNELS_KEY_NEED_SOME = 1, CHANNELS_KEY_NEED_ANY = 2 };

typedef struct channels_key_needs {
    uint8_t person;
    uint8_t change;
    uint8_t is_set;
    uint8_t has_previous;
} channels_key_needs;

static const channels_key_needs channels_key_action_needs[CHANNELS_KEY_ACTION_MAX + 1] = {
    [CHANNELS_KEY_SET] = {CHANNELS_KEY_NEED_SOME, CHANNELS_KEY_NEED_SOME, CHANNELS_KEY_NEED_SOME, CHANNELS_KEY_NEED_ANY},
    [CHANNELS_KEY_BACK] = {CHANNELS_KEY_NEED_SOME, CHANNELS_KEY_NEED_SOME, CHANNELS_KEY_NEED_SOME, CHANNELS_KEY_NEED_SOME},
    [CHANNELS_KEY_REMOVED] = {CHANNELS_KEY_NEED_SOME, CHANNELS_KEY_NEED_SOME, CHANNELS_KEY_NEED_ZERO, CHANNELS_KEY_NEED_ZERO},
    [CHANNELS_KEY_RENEWED] = {CHANNELS_KEY_NEED_ZERO, CHANNELS_KEY_NEED_SOME, CHANNELS_KEY_NEED_SOME, CHANNELS_KEY_NEED_ANY},
    [CHANNELS_KEY_FOUND_AT_START] = {CHANNELS_KEY_NEED_ANY, CHANNELS_KEY_NEED_SOME, CHANNELS_KEY_NEED_ANY, CHANNELS_KEY_NEED_ANY},
    [CHANNELS_KEY_MISSING_AT_START] = {CHANNELS_KEY_NEED_ZERO, CHANNELS_KEY_NEED_ZERO, CHANNELS_KEY_NEED_ZERO,
                                       CHANNELS_KEY_NEED_ZERO},
};

static bool channels_key_has_fingerprint(const channels_key_changed *event) {
    for (size_t index = 0; index < CHANNELS_KEY_FINGERPRINT_BYTES; index++) {
        if (event->fingerprint[index] != 0u) return true;
    }
    return false;
}

static bool channels_key_fields_in_range(const channels_key_changed *event) {
    static const uint8_t none[sizeof event->reserved] = {0};
    if (event->at_utc < 1 || event->key < 1u || event->key > CHANNELS_KEYS_MAX) return false;
    if (event->is_set > 1u || event->has_previous > 1u) return false;
    return memcmp(event->reserved, none, sizeof none) == 0;
}

static bool channels_key_need_met(uint8_t need, uint32_t value) {
    if (need == CHANNELS_KEY_NEED_ANY) return true;
    return (value != 0u) == (need == CHANNELS_KEY_NEED_SOME);
}

static bool channels_key_action_fits(const channels_key_changed *event) {
    const channels_key_needs *needs;
    if (event->action == 0u || event->action > CHANNELS_KEY_ACTION_MAX) return false;
    needs = &channels_key_action_needs[event->action];
    return channels_key_need_met(needs->person, event->person) && channels_key_need_met(needs->change, event->change) &&
           channels_key_need_met(needs->is_set, event->is_set) &&
           channels_key_need_met(needs->has_previous, event->has_previous);
}

bool channels_key_changed_valid(const channels_key_changed *event) {
    if (event == NULL || !channels_key_fields_in_range(event)) return false;
    if (channels_key_has_fingerprint(event) != (event->is_set == 1u)) return false;
    if (event->is_set == 0u && event->has_previous != 0u) return false;
    return channels_key_action_fits(event);
}

bool channels_key_page_valid(const void *address, size_t len) {
    const unsigned char *bytes = address;
    if (len > CHANNELS_KEY_PAGE_MAX || (address == NULL && len != 0u)) return false;
    for (size_t index = 0; index < len; index++) {
        if (!core_ascii_visible(bytes[index])) return false;
    }
    return true;
}
