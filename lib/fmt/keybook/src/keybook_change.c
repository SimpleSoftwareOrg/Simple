#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/keybook/src/keybook_internal.h"

void keybook_wipe_bytes(void *memory, size_t bytes) {
    volatile unsigned char *cursor = memory;
    for (size_t index = 0; index < bytes; index++) {
        cursor[index] = 0;
    }
}

void keybook_wipe(keybook *book) {
    if (book != NULL) {
        keybook_wipe_bytes(book, sizeof *book);
    }
}

keybook_rc keybook_new(keybook *book, const uint8_t salt[KEYBOOK_SALT_BYTES]) {
    if (book == NULL || salt == NULL) {
        return KEYBOOK_BAD_ARG;
    }
    uint8_t kept[KEYBOOK_SALT_BYTES];
    memcpy(kept, salt, sizeof kept);
    keybook_wipe(book);
    memcpy(book->salt, kept, sizeof kept);
    keybook_wipe_bytes(kept, sizeof kept);
    return KEYBOOK_OK;
}

static bool keybook_by_ok(const keybook_by *by) {
    return by != NULL && (by->source == KEYBOOK_SOURCE_PERSON || by->source == KEYBOOK_SOURCE_SERVER);
}

static void keybook_stamp_by(keybook *book, keybook_slot *slot, const keybook_by *by) {
    book->changes++;
    slot->stamp.person = by->person;
    slot->stamp.seconds = by->seconds;
    slot->stamp.change = book->changes;
    slot->stamp.source = (uint32_t)by->source;
}

static bool keybook_same_value(const keybook_slot *slot, core_str_t value) {
    return slot->stamp.len == value.len && memcmp(slot->bytes, value.ptr, value.len) == 0;
}

static keybook_row *keybook_row_to_fill(keybook *book, core_str_t name, size_t index) {
    if (index != KEYBOOK_NOT_FOUND) {
        return &book->rows[index];
    }
    keybook_row *row = &book->rows[book->count];
    keybook_wipe_bytes(row, sizeof *row);
    memcpy(row->name, name.ptr, name.len);
    row->name_len = core_at_most_u32(name.len, KEYBOOK_NAME_MAX);
    book->count++;
    return row;
}

static void keybook_exchange(void *left, void *right, size_t bytes) {
    unsigned char *first = left;
    unsigned char *second = right;
    for (size_t index = 0; index < bytes; index++) {
        unsigned char held = first[index];
        first[index] = second[index];
        second[index] = held;
    }
}

static void keybook_replace(keybook *book, keybook_row *row, core_str_t value, const keybook_by *by) {
    const char *source = value.ptr;
    keybook_exchange(&row->current, &row->previous, sizeof row->current);
    if (source == row->previous.bytes) {
        source = row->current.bytes;
    }
    memmove(row->current.bytes, source, value.len);
    keybook_wipe_bytes(row->current.bytes + value.len, sizeof row->current.bytes - value.len);
    row->current.stamp.len = core_at_most_u32(value.len, KEYBOOK_VALUE_MAX);
    keybook_stamp_by(book, &row->current, by);
}

static keybook_rc keybook_set_refusal(const keybook *book, core_str_t name, core_str_t value, const keybook_by *by) {
    if (book == NULL || !keybook_by_ok(by)) {
        return KEYBOOK_BAD_ARG;
    }
    if (book->count > KEYBOOK_KEYS) {
        return KEYBOOK_BAD_BOOK;
    }
    if (!keybook_name_ok(name)) {
        return KEYBOOK_BAD_NAME;
    }
    if (value.ptr == NULL || value.len == 0 || value.len > KEYBOOK_VALUE_MAX) {
        return KEYBOOK_BAD_VALUE;
    }
    return KEYBOOK_OK;
}

keybook_rc keybook_set(keybook *book, core_str_t name, core_str_t value, const keybook_by *by) {
    keybook_rc refusal = keybook_set_refusal(book, name, value, by);
    if (refusal != KEYBOOK_OK) {
        return refusal;
    }
    size_t index = keybook_find(book, name);
    if (index != KEYBOOK_NOT_FOUND && keybook_same_value(&book->rows[index].current, value)) {
        return KEYBOOK_SAME;
    }
    if (index == KEYBOOK_NOT_FOUND && book->count == KEYBOOK_KEYS) {
        return KEYBOOK_FULL;
    }
    if (book->changes == UINT64_MAX) {
        return KEYBOOK_SPENT;
    }
    keybook_replace(book, keybook_row_to_fill(book, name, index), value, by);
    return KEYBOOK_OK;
}

keybook_rc keybook_back(keybook *book, core_str_t name, const keybook_by *by) {
    if (book == NULL || !keybook_by_ok(by)) {
        return KEYBOOK_BAD_ARG;
    }
    size_t index = keybook_find(book, name);
    if (index == KEYBOOK_NOT_FOUND) {
        return KEYBOOK_ABSENT;
    }
    keybook_row *row = &book->rows[index];
    if (row->previous.stamp.len == 0) {
        return KEYBOOK_NO_PREVIOUS;
    }
    if (book->changes == UINT64_MAX) {
        return KEYBOOK_SPENT;
    }
    keybook_exchange(&row->current, &row->previous, sizeof row->current);
    keybook_stamp_by(book, &row->current, by);
    return KEYBOOK_OK;
}

keybook_rc keybook_remove(keybook *book, core_str_t name, const keybook_by *by) {
    if (book == NULL || !keybook_by_ok(by)) {
        return KEYBOOK_BAD_ARG;
    }
    size_t index = keybook_find(book, name);
    if (index == KEYBOOK_NOT_FOUND) {
        return KEYBOOK_ABSENT;
    }
    keybook_row *row = &book->rows[index];
    if (row->current.stamp.len == 0 && row->previous.stamp.len == 0) {
        return KEYBOOK_SAME;
    }
    if (book->changes == UINT64_MAX) {
        return KEYBOOK_SPENT;
    }
    keybook_wipe_bytes(&row->current, sizeof row->current);
    keybook_wipe_bytes(&row->previous, sizeof row->previous);
    keybook_stamp_by(book, &row->current, by);
    return KEYBOOK_OK;
}
