#include <string.h>

#include "lib/fmt/keybook/src/keybook_internal.h"
#include "lib/fmt/keybook/src/keybook_layout.h"
#include "lib/fmt/sha256/sha256.h"

static uint64_t keybook_take_wide(const uint8_t *bytes) {
    uint64_t number = 0;
    for (size_t index = sizeof number; index > 0; index--) {
        number = (number << 8u) | bytes[index - 1u];
    }
    return number;
}

static uint32_t keybook_take_narrow(const uint8_t *bytes) {
    uint32_t number = 0;
    for (size_t index = sizeof number; index > 0; index--) {
        number = (number << 8u) | bytes[index - 1u];
    }
    return number;
}

static void keybook_take_slot(keybook_slot *slot, const uint8_t *bytes) {
    slot->stamp.person = keybook_take_wide(bytes + KEYBOOK_PERSON_OFFSET);
    slot->stamp.seconds = keybook_take_wide(bytes + KEYBOOK_SECONDS_OFFSET);
    slot->stamp.change = keybook_take_wide(bytes + KEYBOOK_CHANGE_OFFSET);
    slot->stamp.source = keybook_take_narrow(bytes + KEYBOOK_SOURCE_OFFSET);
    slot->stamp.len = keybook_take_narrow(bytes + KEYBOOK_LEN_OFFSET);
    memcpy(slot->bytes, bytes + KEYBOOK_VALUE_OFFSET, sizeof slot->bytes);
}

static void keybook_take_row(keybook_row *row, const uint8_t *bytes) {
    row->name_len = keybook_take_narrow(bytes + KEYBOOK_NAME_LEN_OFFSET);
    memcpy(row->name, bytes + KEYBOOK_NAME_OFFSET, sizeof row->name);
    keybook_take_slot(&row->current, bytes + KEYBOOK_CURRENT_OFFSET);
    keybook_take_slot(&row->previous, bytes + KEYBOOK_PREVIOUS_OFFSET);
}

static void keybook_take_book(keybook *book, const uint8_t *bytes) {
    book->count = keybook_take_narrow(bytes + KEYBOOK_COUNT_OFFSET);
    book->changes = keybook_take_wide(bytes + KEYBOOK_CHANGES_OFFSET);
    memcpy(book->salt, bytes + KEYBOOK_SALT_OFFSET, sizeof book->salt);
    for (size_t index = 0; index < KEYBOOK_KEYS; index++) {
        keybook_take_row(&book->rows[index], bytes + KEYBOOK_ROWS_OFFSET + (index * KEYBOOK_ROW_BYTES));
    }
}

static keybook_rc keybook_envelope(const uint8_t *bytes, size_t len) {
    uint8_t sum[KEYBOOK_SUM_BYTES];
    if (len != KEYBOOK_FILE_BYTES) {
        return KEYBOOK_BAD_SIZE;
    }
    if (memcmp(bytes, keybook_magic, KEYBOOK_MAGIC_BYTES) != 0) {
        return KEYBOOK_BAD_MAGIC;
    }
    if (keybook_take_narrow(bytes + KEYBOOK_VERSION_OFFSET) != KEYBOOK_VERSION) {
        return KEYBOOK_BAD_VERSION;
    }
    if (!sha256_of(bytes, KEYBOOK_SUM_OFFSET, sum)) {
        return KEYBOOK_NO_HASH;
    }
    return memcmp(sum, bytes + KEYBOOK_SUM_OFFSET, sizeof sum) == 0 ? KEYBOOK_OK : KEYBOOK_BAD_SUM;
}

keybook_rc keybook_read(keybook *book, const uint8_t *bytes, size_t len) {
    if (book == NULL) {
        return KEYBOOK_BAD_ARG;
    }
    keybook_wipe(book);
    if (bytes == NULL) {
        return KEYBOOK_BAD_ARG;
    }
    keybook_rc found = keybook_envelope(bytes, len);
    if (found != KEYBOOK_OK) {
        return found;
    }
    keybook_take_book(book, bytes);
    found = keybook_sound(book);
    if (found != KEYBOOK_OK) {
        keybook_wipe(book);
    }
    return found;
}
