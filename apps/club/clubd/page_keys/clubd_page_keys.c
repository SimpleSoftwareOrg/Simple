#include "apps/club/clubd/page_keys/clubd_page_keys.h"

#include "apps/club/app/club_app.h"
#include "systems/posting/system/posting_system.h"

_Static_assert((int)KEYCARD_REFUSES == (int)POSTING_KEY_STORE_REFUSES, "the card counts the states of the store as posting does");
_Static_assert((int)KEYCARD_HELD_REFUSED == (int)POSTING_KEY_HELD_REFUSED, "and those of a key as well");

static const keycard_state keys_states[] = {KEYCARD_NOT_KNOWN, KEYCARD_OPEN, KEYCARD_LOCKED, KEYCARD_AWAY, KEYCARD_REFUSES};
static const keycard_held keys_helds[] = {KEYCARD_HELD_NOT_KNOWN, KEYCARD_HELD_THERE, KEYCARD_HELD_MISSING, KEYCARD_HELD_UNUSABLE, KEYCARD_HELD_REFUSED};

static bool keys_linked(const root_page_link *links, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (core_str_eq(links[index].name, core_str_from_cstr("store"))) return true;
    }
    return false;
}

static uint8_t keys_off_of(const posting_key_look *look) {
    if (look->stays_off == 0) return KEYCARD_OFF_NONE;
    return look->channel_on != 0 ? KEYCARD_OFF_SOME : KEYCARD_OFF_ALL;
}

static const ev_system *keys_system(const root_page_ports *ports, const keybook_rule *rules) {
    if (ports == NULL || !ports->store_serves(ports->context, core_str_from_cstr(rules[0].name))) return NULL;
    return ports->system(ports->context, CLUB_POSTING);
}

keycard_ask clubd_page_keys_of(const root_page_ports *ports, const root_page_link *links, size_t count) {
    keycard_ask ask = {.linked = keys_linked(links, count)};
    size_t rows = 0;
    const keybook_rule *rules = posting_key_rules(&rows);
    const ev_system *posting = rules == NULL || rows != KEYCARD_KEYS ? NULL : keys_system(ports, rules);
    if (posting == NULL) return ask;
    for (uint32_t key = 0; key < KEYCARD_KEYS; key++) {
        posting_key_look look;
        if (!posting_key_look_of(posting, key + 1U, &look)) continue;
        if (look.store > KEYCARD_REFUSES || look.held > KEYCARD_HELD_REFUSED) continue;
        ask.entries[key] = rules[key].name;
        ask.late_limit_s = look.late_limit_s;
        ask.state = keys_states[look.store];
        ask.held[key] = keys_helds[look.held];
        ask.off[key] = keys_off_of(&look);
        ask.used[key] = look.channel_on != 0 || look.post_waits != 0;
    }
    return ask;
}
