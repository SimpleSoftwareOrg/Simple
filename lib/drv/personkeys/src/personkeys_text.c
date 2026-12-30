#include "lib/drv/personkeys/src/personkeys_parts.h"

static personkeys_rc answer_of(personseal_rc result) {
    static const personkeys_rc answers[] = {
        [PERSONSEAL_OK] = PERSONKEYS_OK,
        [PERSONSEAL_E_ARG] = PERSONKEYS_E_ARG,
        [PERSONSEAL_E_LENGTH] = PERSONKEYS_E_LENGTH,
        [PERSONSEAL_E_ROOM] = PERSONKEYS_E_ROOM,
        [PERSONSEAL_DAMAGED] = PERSONKEYS_DAMAGED,
        [PERSONSEAL_E_CIPHER] = PERSONKEYS_E_CIPHER,
    };
    return answers[result];
}

static personkeys_rc row_of(const personkeys *store, const personseal_label *label, const personkeys_row **row) {
    personkeys_owner owner = {.number = label->key_number, .sort = label->key_sort};
    *row = personkeys_find(store, owner);
    if (*row == NULL) return personkeys_passed(store, owner) ? PERSONKEYS_ERASED : PERSONKEYS_WRONG_KEY;
    return (*row)->versions == 0u ? PERSONKEYS_ERASED : PERSONKEYS_OK;
}

static personkeys_rc usable(const personkeys *store, const personseal_label *label, personseal_room *room) {
    if (room != NULL) room->length = 0;
    if (store == NULL || !store->open) return PERSONKEYS_E_SHUT;
    return label == NULL || room == NULL ? PERSONKEYS_E_ARG : PERSONKEYS_OK;
}

personkeys_rc personkeys_seal(personkeys *store, personseal_label *label, core_str_t text, personseal_room *sealed) {
    const personkeys_row *row = NULL;
    uint8_t nonce[PERSONSEAL_NONCE_BYTES];
    personkeys_rc result = usable(store, label, sealed);
    if (result != PERSONKEYS_OK) return result;
    label->key_version = 0;
    result = row_of(store, label, &row);
    if (result != PERSONKEYS_OK) return result;
    if (personkeys_settle(store) != PERSONKEYS_OK) return PERSONKEYS_E_FILE;
    if (!personkeys_draw(store, nonce, sizeof nonce)) return PERSONKEYS_E_RANDOM;
    label->key_version = row->versions;
    return answer_of(personseal_seal((personseal_key){row->keys[row->versions - 1u], nonce}, label, text, sealed));
}

personkeys_rc personkeys_open(const personkeys *store, const personseal_label *label, core_str_t sealed, personseal_room *text) {
    const personkeys_row *row = NULL;
    personkeys_rc result = usable(store, label, text);
    if (result != PERSONKEYS_OK) return result;
    result = row_of(store, label, &row);
    if (result != PERSONKEYS_OK) return result;
    if (label->key_version == 0u || label->key_version > row->versions) return PERSONKEYS_WRONG_KEY;
    return answer_of(personseal_open(row->keys[label->key_version - 1u], label, sealed, text));
}
