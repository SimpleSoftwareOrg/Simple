#include "systems/posting/channels/chan_keys/chan_keys.h"
#include "systems/posting/channels/chan_setup/chan_setup.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/editorial/notices/notices.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/src/posting_key_look.h"
#include "systems/posting/system/src/posting_key_rows.h"

_Static_assert((uint32_t)POSTING_KEY_STORE_REFUSES == CHANNELS_STORE_REFUSES, "the page counts the states of the store as the event does");
_Static_assert((uint32_t)POSTING_KEY_HELD_REFUSED == CHANNELS_STORE_KEY_REFUSED, "and those of a key as well");

static const void *key_state(const void *context, uint16_t slot, uint16_t instance) {
    const ev_system *system = context;
    return system == NULL ? NULL : system->subsystems[slot - 1].instances[instance].state;
}

static const posting_content_state *key_content(const void *context) {
    const ev_system *system = context;
    return system == NULL ? NULL : system->shared[POSTING_SHARED_CONTENT_AT].state;
}

uint32_t posting_key_owner(const void *context, core_str_t email) {
    const chan_setup_state *setup = key_state(context, POSTING_CHANNELS_SLOT, POSTING_CHANNELS_SETUP_AT);
    return setup == NULL ? 0u : chan_keys_owner_of(setup, email);
}

uint32_t posting_key_change(const void *context, uint32_t number) {
    const chan_keys_state *keys = key_state(context, POSTING_CHANNELS_SLOT, POSTING_CHANNELS_KEYS_AT);
    return keys == NULL ? 0u : chan_keys_change_of(keys, number);
}

core_str_t posting_key_page(const void *context) {
    const chan_keys_state *keys = key_state(context, POSTING_CHANNELS_SLOT, POSTING_CHANNELS_KEYS_AT);
    return keys == NULL ? (core_str_t){.ptr = NULL, .len = 0} : chan_keys_page_of(keys);
}

bool posting_key_look_of(const void *context, uint32_t number, posting_key_look *look) {
    const chan_sync_state *sync = key_state(context, POSTING_CHANNELS_SLOT, POSTING_CHANNELS_SYNC_AT);
    const posting_key_sources sources = {.keys = key_state(context, POSTING_CHANNELS_SLOT, POSTING_CHANNELS_KEYS_AT),
                                         .book = sync == NULL ? NULL : &sync->book,
                                         .content = key_content(context),
                                         .notices = key_state(context, POSTING_EDITORIAL_SLOT, POSTING_EDITORIAL_NOTICES_AT)};
    if (sources.keys == NULL || sources.book == NULL || sources.content == NULL || sources.notices == NULL) return false;
    return posting_key_look_from(&sources, number, look);
}

const keybook_rule *posting_key_rules(size_t *count) {
    if (count == NULL) return NULL;
    *count = POSTING_KEYS_ROWS;
    return posting_keys_rules;
}

bool posting_key_screen(const void *context, const posting_key_ask *ask, core_buf_t *text) {
    const posting_content_state *content = key_content(context);
    if (content == NULL) return false;
    return posting_key_write(ask, content->has_zone != 0u ? &content->zone : NULL, text);
}
