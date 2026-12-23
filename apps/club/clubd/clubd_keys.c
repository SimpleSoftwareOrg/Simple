#include "apps/club/clubd/clubd_keys.h"

#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/clubd/keys_page.h"
#include "apps/club/clubd/keys_script.h"
#include "apps/club/clubd/keys_style.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/channels/catalog/channels_keys.h"
#include "systems/posting/system/posting_system.h"

_Static_assert(sizeof(channels_key_page) + CHANNELS_KEY_PAGE_MAX <= KEYSERVE_EVENT_BYTES, "the longest page event fits the driver");
_Static_assert(KEYBOOK_FINGERPRINT_BYTES == CHANNELS_KEY_FINGERPRINT_BYTES, "a fingerprint fits the event whole");
_Static_assert(KEYSERVE_ACTION_SET == CHANNELS_KEY_SET, "set is set");
_Static_assert(KEYSERVE_ACTION_BACK == CHANNELS_KEY_BACK, "back is back");
_Static_assert(KEYSERVE_ACTION_REMOVED == CHANNELS_KEY_REMOVED, "removed is removed");
_Static_assert(KEYSERVE_ACTION_FOUND_AT_START == CHANNELS_KEY_FOUND_AT_START, "found is found");
_Static_assert(KEYSERVE_ACTION_MISSING_AT_START == CHANNELS_KEY_MISSING_AT_START, "missing is missing");

static uint32_t clubd_key_changed(const keyserve_news *news, unsigned char *bytes, uint32_t capacity) {
    channels_key_changed event = {.at_utc = news->at_utc, .change = news->change, .person = news->person,
                                  .is_set = news->is_set ? 1u : 0u, .has_previous = news->has_previous ? 1u : 0u};
    uint32_t action = (uint32_t)news->action;
    if (capacity < sizeof event || news->number > CHANNELS_KEYS_MAX || action > CHANNELS_KEY_ACTION_MAX) return 0;
    event.key = news->number & UINT8_MAX;
    event.action = action & UINT8_MAX;
    memcpy(event.fingerprint, news->fingerprint, sizeof event.fingerprint);
    if (!channels_key_changed_valid(&event)) return 0;
    memcpy(bytes, &event, sizeof event);
    return sizeof event;
}

static uint32_t clubd_key_page_event(core_str_t address, unsigned char *bytes, uint32_t capacity) {
    channels_key_page event = {.address_bytes = 0};
    if (address.len > CHANNELS_KEY_PAGE_MAX || !channels_key_page_valid(address.ptr, address.len)) return 0;
    if (capacity < sizeof event + address.len) return 0;
    event.address_bytes = address.len & UINT16_MAX;
    memcpy(bytes, &event, sizeof event);
    if (address.len > 0) memcpy(bytes + sizeof event, address.ptr, address.len);
    return (sizeof event + address.len) & UINT32_MAX;
}

static const ev_entry *clubd_key_entry(uint16_t kind) {
    if (kind == CHANNELS_KEY_CHANGED) return &channels_key_changed_entry;
    return kind == CHANNELS_KEY_PAGE ? &channels_key_page_entry : NULL;
}

static bool clubd_key_event_valid(uint16_t kind, const unsigned char *bytes, uint32_t len) {
    const ev_entry *entry = clubd_key_entry(kind);
    if (entry == NULL) return false;
    return evcat_layout(entry, bytes, len) == EVCAT_VALID && evcat_values(entry, bytes, len) == EVCAT_VALID;
}

const root_key_page clubd_key_page = {
    .rules = posting_key_rules,
    .asks = {.context = NULL, .owner = posting_key_owner, .known = posting_key_change, .page = posting_key_page},
    .events = {.system = CLUB_POSTING,
               .changed_kind = CHANNELS_KEY_CHANGED,
               .page_kind = CHANNELS_KEY_PAGE,
               .changed = clubd_key_changed,
               .page = clubd_key_page_event,
               .valid = clubd_key_event_valid},
    .page = {.bytes = clubd_keys_page, .len = CLUBD_KEYS_PAGE_BYTES},
    .script = {.bytes = clubd_keys_script, .len = CLUBD_KEYS_SCRIPT_BYTES},
    .style = {.bytes = clubd_keys_style, .len = CLUBD_KEYS_STYLE_BYTES},
};
