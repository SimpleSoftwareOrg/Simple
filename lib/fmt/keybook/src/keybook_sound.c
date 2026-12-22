#include <string.h>

#include "lib/fmt/keybook/src/keybook_internal.h"

static bool keybook_zero(const void *memory, size_t bytes) {
    const unsigned char *cursor = memory;
    unsigned char seen = 0;
    for (size_t index = 0; index < bytes; index++) {
        seen |= cursor[index];
    }
    return seen == 0;
}

static bool keybook_slot_sound(const keybook_slot *slot, uint64_t changes) {
    const keybook_stamp *stamp = &slot->stamp;
    if (stamp->len > KEYBOOK_VALUE_MAX || stamp->change > changes || stamp->source > KEYBOOK_SOURCE_SERVER) {
        return false;
    }
    if (stamp->len > 0 && stamp->source == KEYBOOK_SOURCE_NONE) {
        return false;
    }
    return keybook_zero(slot->bytes + stamp->len, KEYBOOK_VALUE_MAX - stamp->len);
}

static bool keybook_row_sound(const keybook_row *row, uint64_t changes) {
    if (row->name_len > KEYBOOK_NAME_MAX || row->reserved != 0) {
        return false;
    }
    if (!keybook_name_ok((core_str_t){row->name, row->name_len})) {
        return false;
    }
    return keybook_zero(row->name + row->name_len, KEYBOOK_NAME_MAX - row->name_len) &&
           keybook_slot_sound(&row->current, changes) && keybook_slot_sound(&row->previous, changes);
}

static keybook_rc keybook_used_row(const keybook *book, size_t index) {
    const keybook_row *row = &book->rows[index];
    if (!keybook_row_sound(row, book->changes)) {
        return KEYBOOK_BAD_ROW;
    }
    if (keybook_find(book, (core_str_t){row->name, row->name_len}) != index) {
        return KEYBOOK_NAME_TWICE;
    }
    return KEYBOOK_OK;
}

keybook_rc keybook_sound(const keybook *book) {
    if (book->count > KEYBOOK_KEYS || book->reserved != 0) {
        return KEYBOOK_BAD_ROW;
    }
    for (size_t index = 0; index < book->count; index++) {
        keybook_rc found = keybook_used_row(book, index);
        if (found != KEYBOOK_OK) {
            return found;
        }
    }
    size_t unused = KEYBOOK_KEYS - book->count;
    if (!keybook_zero(book->rows + book->count, unused * sizeof book->rows[0])) {
        return KEYBOOK_BAD_ROW;
    }
    return KEYBOOK_OK;
}
