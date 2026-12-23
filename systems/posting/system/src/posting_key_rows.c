#include "systems/posting/system/src/posting_key_rows.h"

#include <string.h>

#include "systems/posting/shared/keys_look/keys_look.h"

_Static_assert(sizeof(posting_zone_setting) == sizeof(editorial_rule_zone_set), "the zone is copied as it is stored");
_Static_assert((int)POSTING_KEY_ROWS_MAX == (int)KEYS_LOOK_KEYS, "the look has room for every row");

static keys_look_room posting_key_room;
static keys_look_key posting_key_looks[KEYS_LOOK_KEYS];

static void posting_key_look(const posting_key_row *row, keys_look_key *key) {
    *key = (keys_look_key){.service = row->service, .title = row->title, .hint = row->hint, .change = row->change,
                           .person = row->person, .seconds = row->seconds, .number = row->number, .account = row->account,
                           .form = row->form, .source = row->source, .set = row->set, .removed = row->removed,
                           .has_previous = row->has_previous};
    memcpy(key->fingerprint, row->check_code, sizeof row->check_code);
}

bool posting_key_write(const posting_key_ask *ask, const editorial_rule_zone_set *zone, core_buf_t *text) {
    keys_look_ask full;
    if (ask == NULL || ask->row_count > KEYS_LOOK_KEYS || (ask->row_count > 0u && ask->rows == NULL)) return false;
    full = (keys_look_ask){.email = ask->email, .run = ask->run, .keys = posting_key_looks, .key_count = ask->row_count,
                           .person = ask->person, .has_zone = zone != NULL, .again = ask->again};
    if (zone != NULL) memcpy(&full.zone, zone, sizeof full.zone);
    for (size_t index = 0; index < ask->row_count; index++) posting_key_look(&ask->rows[index], &posting_key_looks[index]);
    return keys_look_write(&full, &posting_key_room, text);
}
