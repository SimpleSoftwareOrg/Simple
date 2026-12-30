#include "apps/club/clubd/clubd_keys.h"

#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/clubd/keys_page.h"
#include "apps/club/clubd/keys_script.h"
#include "apps/club/clubd/keys_shell.h"
#include "apps/club/clubd/keys_style.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/channels/catalog/channels_keys.h"
#include "systems/posting/channels/catalog/channels_store.h"
#include "systems/posting/system/posting_key_room.h"
#include "systems/posting/system/posting_system.h"

_Static_assert(sizeof(channels_key_page) + CHANNELS_KEY_PAGE_MAX <= KEYSERVE_EVENT_BYTES, "the longest page event fits the driver");
_Static_assert(KEYBOOK_FINGERPRINT_BYTES == CHANNELS_KEY_FINGERPRINT_BYTES, "a fingerprint fits the event whole");
_Static_assert(sizeof(channels_store_seen) <= KEYSTORE_EVENT_BYTES, "what the store tells fits the driver");
_Static_assert((int)KEYSTORE_KEYS == (int)CHANNELS_KEYS_MAX, "every key of the store has a place in the event");
_Static_assert((int)KEYSTORE_IS_OPEN == (int)CHANNELS_STORE_OPEN && (int)KEYSTORE_IS_LOCKED == (int)CHANNELS_STORE_LOCKED, "open and locked are the same");
_Static_assert((int)KEYSTORE_IS_AWAY == (int)CHANNELS_STORE_AWAY && (int)KEYSTORE_REFUSES_US == (int)CHANNELS_STORE_REFUSES, "away and refused are the same");
_Static_assert((int)KEYSTORE_KEY_THERE == (int)CHANNELS_STORE_KEY_THERE && (int)KEYSTORE_KEY_MISSING == (int)CHANNELS_STORE_KEY_MISSING, "held is held");
_Static_assert((int)KEYSTORE_KEY_UNUSABLE == (int)CHANNELS_STORE_KEY_UNUSABLE && (int)KEYSTORE_KEY_REFUSED == (int)CHANNELS_STORE_KEY_REFUSED,
               "and what is not held has the same reason");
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

typedef struct clubd_key_work {
    posting_key_row rows[POSTING_KEY_ROWS_MAX];
    posting_key_room room;
} clubd_key_work;

_Static_assert(sizeof(clubd_key_work) <= KEYSERVE_ROOM_BYTES && _Alignof(clubd_key_work) <= 16, "the driver's room holds the work on one screen");

static void clubd_key_row(const keyserve_row *served, posting_key_row *row) {
    const keybook_rule *rule = served->rule;
    const keybook_fact *fact = &served->fact;
    *row = (posting_key_row){.service = core_str_from_cstr(rule->service), .title = core_str_from_cstr(rule->title),
                             .hint = core_str_from_cstr(rule->hint), .number = rule->number, .account = rule->account,
                             .form = rule->form, .change = fact->change, .person = fact->person, .seconds = fact->seconds,
                             .source = fact->source, .set = fact->set, .removed = served->found && !fact->set,
                             .has_previous = fact->has_previous};
    memcpy(row->check_code, fact->fingerprint, sizeof row->check_code);
}

static bool clubd_key_screen(const void *context, const keyserve_view *view, core_buf_t *text) {
    clubd_key_work *work = view->room;
    posting_key_ask ask = {.email = view->email, .run = view->run, .row_count = view->row_count, .person = view->person, .again = view->again};
    if (work == NULL || view->room_bytes < sizeof *work || view->row_count > POSTING_KEY_ROWS_MAX) return false;
    ask.rows = work->rows;
    ask.room = &work->room;
    for (size_t index = 0; index < view->row_count; index++) clubd_key_row(&view->rows[index], &work->rows[index]);
    return posting_key_screen(context, &ask, text);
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
    .asks = {.context = &posting_system, .owner = posting_key_owner, .known = posting_key_change, .page = posting_key_page},
    .events = {.system = CLUB_POSTING,
               .changed_kind = CHANNELS_KEY_CHANGED,
               .page_kind = CHANNELS_KEY_PAGE,
               .changed = clubd_key_changed,
               .page = clubd_key_page_event,
               .valid = clubd_key_event_valid},
    .page = {.bytes = clubd_keys_page, .len = CLUBD_KEYS_PAGE_BYTES},
    .script = {.bytes = clubd_keys_script, .len = CLUBD_KEYS_SCRIPT_BYTES},
    .style = {.bytes = clubd_keys_style, .len = CLUBD_KEYS_STYLE_BYTES},
    .screen = {.context = &posting_system, .write = clubd_key_screen},
    .shell = {.bytes = clubd_keys_shell, .len = CLUBD_KEYS_SHELL_BYTES},
};

static uint32_t clubd_store_seen(const keystore_news *news, unsigned char *bytes, uint32_t capacity) {
    channels_store_seen event = {.at_utc = news->at_utc};
    const uint32_t state = (uint32_t)news->state;
    if (capacity < sizeof event || state > CHANNELS_STORE_STATE_MAX) return 0;
    event.state = state & UINT8_MAX;
    for (uint32_t index = 0; index < CHANNELS_KEYS_MAX; index++) {
        const uint32_t held = (uint32_t)news->keys[index].held;
        if (held > CHANNELS_STORE_KEY_MAX) return 0;
        event.held[index] = held & UINT8_MAX;
        event.version[index] = news->keys[index].version;
    }
    if (!channels_store_seen_valid(&event)) return 0;
    memcpy(bytes, &event, sizeof event);
    return sizeof event;
}

const root_key_store clubd_key_store = {
    .rules = posting_key_rules,
    .folder = "posting",
    .events = {.system = CLUB_POSTING, .kind = CHANNELS_STORE_SEEN, .write = clubd_store_seen},
};
