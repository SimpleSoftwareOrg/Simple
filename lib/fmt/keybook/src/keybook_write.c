#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/fmt/keybook/src/keybook_internal.h"
#include "lib/fmt/keybook/src/keybook_layout.h"
#include "lib/fmt/sha256/sha256.h"

static void keybook_put_slot(uint8_t *out, const keybook_slot *slot) {
    core_store_le64(out + KEYBOOK_PERSON_OFFSET, slot->stamp.person);
    core_store_le64(out + KEYBOOK_SECONDS_OFFSET, slot->stamp.seconds);
    core_store_le64(out + KEYBOOK_CHANGE_OFFSET, slot->stamp.change);
    core_store_le32(out + KEYBOOK_SOURCE_OFFSET, slot->stamp.source);
    core_store_le32(out + KEYBOOK_LEN_OFFSET, slot->stamp.len);
    memcpy(out + KEYBOOK_VALUE_OFFSET, slot->bytes, sizeof slot->bytes);
}

static void keybook_put_row(uint8_t *out, const keybook_row *row) {
    core_store_le32(out + KEYBOOK_NAME_LEN_OFFSET, row->name_len);
    memcpy(out + KEYBOOK_NAME_OFFSET, row->name, sizeof row->name);
    keybook_put_slot(out + KEYBOOK_CURRENT_OFFSET, &row->current);
    keybook_put_slot(out + KEYBOOK_PREVIOUS_OFFSET, &row->previous);
}

static void keybook_put_book(uint8_t *out, const keybook *book) {
    memcpy(out, keybook_magic, KEYBOOK_MAGIC_BYTES);
    core_store_le32(out + KEYBOOK_VERSION_OFFSET, KEYBOOK_VERSION);
    core_store_le32(out + KEYBOOK_COUNT_OFFSET, book->count);
    core_store_le64(out + KEYBOOK_CHANGES_OFFSET, book->changes);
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
