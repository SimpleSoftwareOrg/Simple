#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/verstore/src/verstore_parts.h"

enum { WINDOW_BYTES = 2 * VERSTORE_LINE_BYTES };

static core_str_t journal_name(void) {
    return core_str_from_cstr("journal");
}

static size_t line_start(core_str_t text) {
    size_t start = text.len;
    while (start > 0u && text.ptr[start - 1u] != '\n') start--;
    return start;
}

static verstore_rc read_window(verstore *store, uint64_t *from, core_str_t *window) {
    const ports_kfs_t files = store->files;
    size_t size = 0;
    size_t count = 0;
    const ports_kfs_err_t said = files.ops->read_all(files.ctx, journal_name(), (ports_room_t){NULL, 0}, &size);
    if (said == PORTS_KFS_E_NOT_FOUND) return VERSTORE_OK;
    if (said != PORTS_KFS_OK && said != PORTS_KFS_E_TOO_BIG) return VERSTORE_FAILED;
    *from = size > WINDOW_BYTES ? size - WINDOW_BYTES : 0u;
    if (files.ops->read_at(files.ctx, journal_name(), (ports_kfs_window_t){*from, store->work, WINDOW_BYTES}, &count) != PORTS_KFS_OK) return VERSTORE_FAILED;
    *window = (core_str_t){store->work, count};
    return VERSTORE_OK;
}

static bool read_noted(verstore *store, core_str_t lines, bool all) {
    const size_t start = line_start((core_str_t){lines.ptr, lines.len - 1u});
    const core_str_t line = {lines.ptr + start, lines.len - start};
    core_str_t number;
    if (start == 0u && !all) return false;
    return core_str_split_once(line, core_str_from_cstr(" "), &number, NULL) && core_parse_u64(number, &store->noted);
}

static uint64_t begun(core_str_t torn) {
    uint64_t number = 0;
    size_t digits = 0;
    while (digits < torn.len && core_parse_u64((core_str_t){torn.ptr, digits + 1u}, &number)) digits++;
    return number;
}

static verstore_rc compare(verstore *store, core_str_t torn) {
    const uint64_t number = store->book.number;
    if (store->noted > number || begun(torn) > number) {
        store->ready = false;
        return VERSTORE_DAMAGED_TABLE;
    }
    return number - store->noted > 1u ? VERSTORE_DAMAGED_JOURNAL : VERSTORE_OK;
}

static verstore_rc tidy(verstore *store) {
    const ports_kfs_t files = store->files;
    core_str_t window = {store->work, 0};
    uint64_t from = 0;
    verstore_rc said = read_window(store, &from, &window);
    const size_t end = line_start(window);
    store->noted = 0;
    if (said != VERSTORE_OK) return said;
    if (end == 0u && from > 0u) return VERSTORE_DAMAGED_JOURNAL;
    if (end > 0u && !read_noted(store, (core_str_t){window.ptr, end}, from == 0u)) return VERSTORE_DAMAGED_JOURNAL;
    said = compare(store, (core_str_t){window.ptr + end, window.len - end});
    if (said != VERSTORE_OK) return said;
    if (end < window.len && files.ops->truncate(files.ctx, journal_name(), from + end) != PORTS_KFS_OK) return VERSTORE_FAILED;
    store->tidy = true;
    return VERSTORE_OK;
}

verstore_rc verstore_append(verstore *store, const char *line, size_t count) {
    const ports_kfs_t files = store->files;
    const verstore_rc said = verstore_said(files.ops->append_sync(files.ctx, journal_name(), line, count));
    if (said != VERSTORE_OK) store->tidy = false;
    return said;
}

static verstore_rc make_sure(verstore *store) {
    const verstore_rc said = store->synced ? VERSTORE_OK : verstore_book_store(store, store->file, store->book.file_bytes);
    if (said == VERSTORE_OK) store->synced = true;
    return said;
}

verstore_rc verstore_settle(verstore *store) {
    verstore_rc said = store->tidy ? VERSTORE_OK : tidy(store);
    if (said != VERSTORE_OK || store->noted == store->book.number) return said;
    said = make_sure(store);
    if (said == VERSTORE_OK) said = verstore_append(store, store->book.line, store->book.line_bytes);
    if (said == VERSTORE_OK) {
        store->noted = store->book.number;
        store->unsettled = false;
    }
    return said;
}
