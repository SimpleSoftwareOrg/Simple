#include <string.h>

#include "lib/fmt/keybook/src/keybook_internal.h"
#include "lib/fmt/keybook/src/keybook_layout.h"
#include "lib/fmt/sha256/sha256.h"

static void keybook_put_number(uint8_t *out, uint64_t number, size_t width) {
    uint64_t rest = number;
    for (size_t index = 0; index < width; index++) {
        out[index] = rest & UINT8_MAX;
        rest >>= 8u;
    }
}

static void keybook_put_slot(uint8_t *out, const keybook_slot *slot) {
    keybook_put_number(out + KEYBOOK_PERSON_OFFSET, slot->stamp.person, sizeof slot->stamp.person);
    keybook_put_number(out + KEYBOOK_SECONDS_OFFSET, slot->stamp.seconds, sizeof slot->stamp.seconds);
    keybook_put_number(out + KEYBOOK_CHANGE_OFFSET, slot->stamp.change, sizeof slot->stamp.change);
    keybook_put_number(out + KEYBOOK_SOURCE_OFFSET, slot->stamp.source, sizeof slot->stamp.source);
    keybook_put_number(out + KEYBOOK_LEN_OFFSET, slot->stamp.len, sizeof slot->stamp.len);
    memcpy(out + KEYBOOK_VALUE_OFFSET, slot->bytes, sizeof slot->bytes);
}

static void keybook_put_row(uint8_t *out, const keybook_row *row) {
    keybook_put_number(out + KEYBOOK_NAME_LEN_OFFSET, row->name_len, sizeof row->name_len);
    memcpy(out + KEYBOOK_NAME_OFFSET, row->name, sizeof row->name);
    keybook_put_slot(out + KEYBOOK_CURRENT_OFFSET, &row->current);
    keybook_put_slot(out + KEYBOOK_PREVIOUS_OFFSET, &row->previous);
}

static void keybook_put_book(uint8_t *out, const keybook *book) {
    memcpy(out, keybook_magic, KEYBOOK_MAGIC_BYTES);
    keybook_put_number(out + KEYBOOK_VERSION_OFFSET, KEYBOOK_VERSION, sizeof(uint32_t));
    keybook_put_number(out + KEYBOOK_COUNT_OFFSET, book->count, sizeof book->count);
    keybook_put_number(out + KEYBOOK_CHANGES_OFFSET, book->changes, sizeof book->changes);
    memcpy(out + KEYBOOK_SALT_OFFSET, book->salt, sizeof book->salt);
    for (size_t index = 0; index < KEYBOOK_KEYS; index++) {
        keybook_put_row(out + KEYBOOK_ROWS_OFFSET + (index * KEYBOOK_ROW_BYTES), &book->rows[index]);
    }
}

keybook_rc keybook_write(const keybook *book, uint8_t *bytes, size_t capacity, size_t *len) {
    if (book == NULL || bytes == NULL || len == NULL) {
        return KEYBOOK_BAD_ARG;
    }
    *len = 0;
    if (capacity < KEYBOOK_FILE_BYTES) {
        return KEYBOOK_SHORT;
    }
    if (keybook_sound(book) != KEYBOOK_OK) {
        return KEYBOOK_BAD_BOOK;
    }
    keybook_put_book(bytes, book);
    if (!sha256_of(bytes, KEYBOOK_SUM_OFFSET, bytes + KEYBOOK_SUM_OFFSET)) {
        keybook_wipe_bytes(bytes, KEYBOOK_FILE_BYTES);
        return KEYBOOK_NO_HASH;
    }
    *len = KEYBOOK_FILE_BYTES;
    return KEYBOOK_OK;
}
