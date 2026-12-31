#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/bookcopy/src/bookcopy_parts.h"
#include "lib/fmt/sha256/sha256.h"

enum { BOOKCOPY_FILE_MODE = 0600, BOOKCOPY_MAGIC_BYTES = 8, BOOKCOPY_RECORD_BYTES = 136 };

typedef struct bookcopy_record {
    char magic[BOOKCOPY_MAGIC_BYTES];
    bookcopy_book now;
    bookcopy_book before;
    uint8_t digest[BOOKCOPY_DIGEST_BYTES];
} bookcopy_record;

_Static_assert(sizeof(bookcopy_record) == BOOKCOPY_RECORD_BYTES, "record is 136 bytes");

static const char bookcopy_magic[BOOKCOPY_MAGIC_BYTES] = {'b', 'o', 'o', 'k', 'c', 'o', 'p', 'y'};

static void set_name(char out[PORTS_KFS_NAME_MAX + 1u], core_str_t base, const char *suffix) {
    size_t suffix_len = strlen(suffix);
    memcpy(out, base.ptr, base.len);
    memcpy(out + base.len, suffix, suffix_len);
    out[base.len + suffix_len] = '\0';
}

static bool bookcopy_put(bookcopy_receiver *receiver, const char *name, const unsigned char *bytes, size_t count) {
    ports_kfs_t files = receiver->config.files;
    return files.ops->replace(files.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, count}, BOOKCOPY_FILE_MODE) == PORTS_KFS_OK;
}

static void bookcopy_drop(bookcopy_receiver *receiver, const char *name) {
    ports_kfs_t files = receiver->config.files;
    (void)files.ops->remove(files.ctx, core_str_from_cstr(name));
}

static bool bookcopy_is(bookcopy_receiver *receiver, const char *name, const bookcopy_book *book) {
    ports_kfs_t files = receiver->config.files;
    size_t count = 0;
    if (files.ops->read_all(files.ctx, core_str_from_cstr(name), (ports_room_t){receiver->spare, sizeof receiver->spare}, &count) !=
        PORTS_KFS_OK) {
        return false;
    }
    return count == book->bytes && bookcopy_digest_matches(receiver->spare, book->bytes, book->digest);
}

static bool bookcopy_beside(bookcopy_receiver *receiver) {
    const char *next = receiver->names[BOOKCOPY_FILE_NEXT];
    if (!bookcopy_put(receiver, next, receiver->bytes, receiver->coming.bytes)) return false;
    return bookcopy_is(receiver, next, &receiver->coming);
}

static bool bookcopy_keep_old(bookcopy_receiver *receiver) {
    size_t count = 0;
    ports_kfs_t files = receiver->config.files;
    if (!receiver->has_file) return true;
    if (files.ops->read_all(files.ctx, receiver->config.name, (ports_room_t){receiver->spare, sizeof receiver->spare}, &count) !=
        PORTS_KFS_OK) {
        return false;
    }
    return bookcopy_put(receiver, receiver->names[BOOKCOPY_FILE_BEFORE], receiver->spare, count);
}

static bool bookcopy_put_record(bookcopy_receiver *receiver) {
    bookcopy_record record = {0};
    memcpy(record.magic, bookcopy_magic, sizeof record.magic);
    record.now = receiver->coming;
    record.before = receiver->held;
    if (!sha256_of(&record, offsetof(bookcopy_record, digest), record.digest)) return false;
    return bookcopy_put(receiver, receiver->names[BOOKCOPY_FILE_NUMBER], (const unsigned char *)&record, sizeof record);
}

static bool store_in_order(bookcopy_receiver *receiver) {
    if (!bookcopy_beside(receiver) || !bookcopy_keep_old(receiver) || !bookcopy_put_record(receiver)) return false;
    if (!bookcopy_put(receiver, receiver->names[BOOKCOPY_FILE_BOOK], receiver->bytes, receiver->coming.bytes)) {
        return false;
    }
    receiver->held = receiver->coming;
    receiver->has_file = true;
    return true;
}

bool bookcopy_store(bookcopy_receiver *receiver) {
    bool stored = store_in_order(receiver);
    bookcopy_drop(receiver, receiver->names[BOOKCOPY_FILE_NEXT]);
    return stored;
}

static bool record_sound(const bookcopy_record *record, size_t count) {
    uint8_t digest[SHA256_BYTES] = {0};
    if (count != sizeof *record || memcmp(record->magic, bookcopy_magic, sizeof record->magic) != 0) return false;
    if (!bookcopy_book_sound(&record->now)) return false;
    if (!bookcopy_book_zero(&record->before) && !bookcopy_book_sound(&record->before)) return false;
    if (!sha256_of(record, offsetof(bookcopy_record, digest), digest)) return false;
    return memcmp(digest, record->digest, BOOKCOPY_DIGEST_BYTES) == 0;
}

static bool load_record(bookcopy_receiver *receiver, bookcopy_record *record) {
    ports_kfs_t files = receiver->config.files;
    size_t count = 0;
    core_str_t name = core_str_from_cstr(receiver->names[BOOKCOPY_FILE_NUMBER]);
    ports_kfs_err_t said = files.ops->read_all(files.ctx, name, (ports_room_t){record, sizeof *record}, &count);
    if (said == PORTS_KFS_E_NOT_FOUND || said == PORTS_KFS_E_TOO_BIG) {
        memset(record, 0, sizeof *record);
        return true;
    }
    if (said != PORTS_KFS_OK) return false;
    if (!record_sound(record, count)) memset(record, 0, sizeof *record);
    return true;
}

static bool book_matches(const unsigned char *bytes, size_t count, const bookcopy_book *book) {
    return bookcopy_book_sound(book) && count == book->bytes && bookcopy_digest_matches(bytes, book->bytes, book->digest);
}

static bool load_book(bookcopy_receiver *receiver, const bookcopy_record *record) {
    ports_kfs_t files = receiver->config.files;
    size_t count = 0;
    ports_kfs_err_t said =
        files.ops->read_all(files.ctx, receiver->config.name, (ports_room_t){receiver->bytes, sizeof receiver->bytes}, &count);
    if (said == PORTS_KFS_E_NOT_FOUND) return true;
    if (said != PORTS_KFS_OK) return false;
    receiver->has_file = true;
    if (book_matches(receiver->bytes, count, &record->now)) {
        receiver->held = record->now;
    } else if (book_matches(receiver->bytes, count, &record->before)) {
        receiver->held = record->before;
    }
    return true;
}

bool bookcopy_receiver_open(bookcopy_receiver *receiver, const bookcopy_config *config) {
    bookcopy_record record = {0};
    if (receiver == NULL) return false;
    memset(receiver, 0, sizeof *receiver);
    if (!bookcopy_config_sound(config)) return false;
    receiver->config = *config;
    set_name(receiver->names[BOOKCOPY_FILE_BOOK], config->name, "");
    set_name(receiver->names[BOOKCOPY_FILE_NEXT], config->name, ".next");
    set_name(receiver->names[BOOKCOPY_FILE_BEFORE], config->name, ".before");
    set_name(receiver->names[BOOKCOPY_FILE_NUMBER], config->name, ".number");
    if (!load_record(receiver, &record) || !load_book(receiver, &record)) return false;
    bookcopy_drop(receiver, receiver->names[BOOKCOPY_FILE_NEXT]);
    receiver->ready = true;
    return true;
}
