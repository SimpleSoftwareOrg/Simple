#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/verstore/src/verstore_parts.h"

enum { ROLE_BYTES = 8, ROW_BYTES = ROLE_BYTES + VERSTORE_HEX_BYTES, HEAD_BYTES = 128, BOOK_MODE = 0600 };

_Static_assert(HEAD_BYTES + VERSTORE_VERSIONS * ROW_BYTES + VERSTORE_LINE_BYTES + VERSTORE_TABLE_BYTES < VERSTORE_FILE_BYTES,
               "the largest table fits its file");
_Static_assert(VERSTORE_FILE_BYTES <= VERSTORE_WORK_BYTES, "a file is made in the work bytes");

static const char book_head[] = "versions 1 ";
static const char current_word[] = "current ";
static const char kept_word[] = "kept    ";

verstore_rc verstore_said(ports_kfs_err_t said) {
    if (said == PORTS_KFS_OK) return VERSTORE_OK;
    return said == PORTS_KFS_E_NO_SPACE ? VERSTORE_NO_ROOM : VERSTORE_FAILED;
}

core_str_t verstore_book_name(void) {
    return core_str_from_cstr("versions");
}

static void skip(core_str_t *rest, size_t count) {
    rest->ptr += count;
    rest->len -= count;
}

static core_str_t cut(core_str_t *rest, size_t count) {
    const core_str_t head = {rest->ptr, count};
    skip(rest, count);
    return head;
}

static bool take_number(core_str_t *rest, const char *end, uint64_t *value) {
    core_str_t head;
    return core_str_split_once(*rest, core_str_from_cstr(end), &head, rest) && core_parse_u64(head, value);
}

static bool take_digest(core_str_t *rest) {
    uint8_t wanted[SHA256_BYTES];
    uint8_t found[SHA256_BYTES];
    core_str_t head;
    if (!core_str_split_once(*rest, core_str_from_cstr("\n"), &head, rest) || !verstore_unhex(wanted, head)) return false;
    return sha256_of(rest->ptr, rest->len, found) && memcmp(wanted, found, sizeof found) == 0;
}

static bool take_head(core_str_t *rest, verstore_book *book) {
    const core_str_t mark = core_str_from_cstr(book_head);
    if (!core_str_starts_with(*rest, mark)) return false;
    skip(rest, mark.len);
    return take_number(rest, " ", &book->number) && take_number(rest, " ", &book->count) &&
           take_number(rest, " ", &book->line_bytes) && take_number(rest, "\n", &book->text_bytes);
}

static bool sizes_fit(const verstore_book *book, size_t left) {
    if (book->count > VERSTORE_VERSIONS || book->line_bytes > VERSTORE_LINE_BYTES || book->text_bytes > VERSTORE_TABLE_BYTES) return false;
    return left == book->count * ROW_BYTES + book->line_bytes + book->text_bytes;
}

static bool take_version(core_str_t *rest, verstore_version *version) {
    const core_str_t role = cut(rest, ROLE_BYTES);
    const core_str_t digest = cut(rest, VERSTORE_HEX);
    const core_str_t end = cut(rest, 1);
    const bool current = core_str_eq(role, core_str_from_cstr(current_word));
    *version = (verstore_version){.role = current ? VERSTORE_CURRENT : VERSTORE_KEPT};
    return (current || core_str_eq(role, core_str_from_cstr(kept_word))) && verstore_unhex(version->digest, digest) && end.ptr[0] == '\n';
}

size_t verstore_book_currents(const verstore_book *book) {
    size_t currents = 0;
    for (size_t index = 0; index < book->count; index++) {
        if (book->versions[index].role == VERSTORE_CURRENT) currents++;
    }
    return currents;
}

static bool take_book(core_str_t rest, verstore_book *book) {
    book->file_bytes = rest.len;
    if (!take_digest(&rest) || !take_head(&rest, book) || !sizes_fit(book, rest.len)) return false;
    for (size_t index = 0; index < book->count; index++) {
        if (!take_version(&rest, &book->versions[index])) return false;
    }
    memcpy(book->line, rest.ptr, book->line_bytes);
    return verstore_book_currents(book) <= 1u;
}

verstore_rc verstore_book_read(verstore *store) {
    const ports_kfs_t files = store->files;
    size_t bytes = 0;
    const ports_kfs_err_t said = files.ops->read_all(files.ctx, verstore_book_name(), (ports_room_t){store->work, VERSTORE_FILE_BYTES}, &bytes);
    memset(&store->next, 0, sizeof store->next);
    if (said == PORTS_KFS_E_NOT_FOUND) return VERSTORE_OK;
    if (said == PORTS_KFS_E_TOO_BIG) return VERSTORE_DAMAGED_TABLE;
    if (said != PORTS_KFS_OK) return VERSTORE_FAILED;
    return take_book((core_str_t){store->work, bytes}, &store->next) ? VERSTORE_OK : VERSTORE_DAMAGED_TABLE;
}

static void put_versions(core_buf_t *into, const verstore_book *book) {
    char digest[VERSTORE_HEX_BYTES];
    for (size_t index = 0; index < book->count; index++) {
        const verstore_version *version = &book->versions[index];
        core_buf_put_str(into, core_str_from_cstr(version->role == VERSTORE_CURRENT ? current_word : kept_word));
        core_buf_put_str(into, verstore_hex(digest, version->digest));
        core_buf_put_char(into, '\n');
    }
}

static void put_head(core_buf_t *into, const verstore_book *book) {
    const uint64_t numbers[] = {book->number, book->count, book->line_bytes};
    core_buf_put_str(into, core_str_from_cstr(book_head));
    for (size_t index = 0; index < sizeof numbers / sizeof numbers[0]; index++) {
        core_buf_put_u64(into, numbers[index]);
        core_buf_put_char(into, ' ');
    }
    core_buf_put_u64(into, book->text_bytes);
    core_buf_put_char(into, '\n');
}

void verstore_book_write(verstore *store, core_str_t text) {
    verstore_book *book = &store->next;
    char *sealed = store->work + VERSTORE_HEX_BYTES;
    uint8_t digest[SHA256_BYTES] = {0};
    char seal[VERSTORE_HEX_BYTES];
    core_buf_t into;
    core_buf_start(&into, sealed, VERSTORE_FILE_BYTES - VERSTORE_HEX_BYTES);
    book->text_bytes = text.len;
    put_head(&into, book);
    put_versions(&into, book);
    core_buf_put(&into, book->line, book->line_bytes);
    core_buf_put_str(&into, text);
    sha256_must(sealed, core_buf_len(&into), digest);
    memcpy(store->work, verstore_hex(seal, digest).ptr, VERSTORE_HEX);
    store->work[VERSTORE_HEX] = '\n';
    book->file_bytes = VERSTORE_HEX_BYTES + core_buf_len(&into);
}

void verstore_book_adopt(verstore *store) {
    memcpy(store->file, store->work, store->next.file_bytes);
    store->book = store->next;
}

void verstore_book_look(verstore *store) {
    if (verstore_book_read(store) != VERSTORE_OK || store->next.number != store->book.number) store->ready = false;
}

bool verstore_book_stands(verstore *store) {
    verstore_book_look(store);
    return store->ready;
}

verstore_rc verstore_book_store(verstore *store, const char *bytes, size_t count) {
    const ports_kfs_t files = store->files;
    return verstore_said(files.ops->replace(files.ctx, verstore_book_name(), (ports_bytes_t){bytes, count}, BOOK_MODE));
}

const verstore_version *verstore_book_find(const verstore_book *book, const uint8_t digest[SHA256_BYTES]) {
    for (size_t index = 0; index < book->count; index++) {
        if (memcmp(book->versions[index].digest, digest, SHA256_BYTES) == 0) return &book->versions[index];
    }
    return NULL;
}
