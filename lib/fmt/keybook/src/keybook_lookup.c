#include <string.h>

#include "lib/fmt/keybook/src/keybook_internal.h"

size_t keybook_find(const keybook *book, core_str_t name) {
    if (book == NULL || name.ptr == NULL || name.len == 0 || name.len > KEYBOOK_NAME_MAX || book->count > KEYBOOK_KEYS) {
        return KEYBOOK_NOT_FOUND;
    }
    for (size_t index = 0; index < book->count; index++) {
        const keybook_row *row = &book->rows[index];
        if (row->name_len == name.len && memcmp(row->name, name.ptr, name.len) == 0) {
            return index;
        }
    }
    return KEYBOOK_NOT_FOUND;
}

bool keybook_holds(const keybook *book, core_str_t name) { return keybook_find(book, name) != KEYBOOK_NOT_FOUND; }

core_str_t keybook_value(const keybook *book, core_str_t name) {
    size_t index = keybook_find(book, name);
    if (index == KEYBOOK_NOT_FOUND) {
        return (core_str_t){NULL, 0};
    }
    const keybook_slot *slot = &book->rows[index].current;
    if (slot->stamp.len == 0 || slot->stamp.len > KEYBOOK_VALUE_MAX) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){slot->bytes, slot->stamp.len};
}

static keybook_rc keybook_describe(const keybook *book, const keybook_row *row, keybook_fact *fact) {
    const keybook_stamp *stamp = &row->current.stamp;
    if (stamp->len > KEYBOOK_VALUE_MAX || row->name_len > KEYBOOK_NAME_MAX) {
        return KEYBOOK_BAD_BOOK;
    }
    if (stamp->len > 0 && !keybook_fingerprint(book, row, fact->fingerprint)) {
        return KEYBOOK_NO_HASH;
    }
    fact->set = stamp->len > 0;
    fact->has_previous = row->previous.stamp.len > 0;
    fact->source = stamp->source;
    fact->person = stamp->person;
    fact->seconds = stamp->seconds;
    fact->change = stamp->change;
    return KEYBOOK_OK;
}

keybook_rc keybook_facts(const keybook *book, core_str_t name, keybook_fact *fact) {
    if (fact == NULL) {
        return KEYBOOK_BAD_ARG;
    }
    memset(fact, 0, sizeof *fact);
    size_t index = keybook_find(book, name);
    if (index == KEYBOOK_NOT_FOUND) {
        return KEYBOOK_ABSENT;
    }
    return keybook_describe(book, &book->rows[index], fact);
}
