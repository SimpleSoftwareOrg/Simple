#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/verstore/src/verstore_parts.h"

static verstore_rc settle_first(verstore *store) {
    const bool has_table = store->book.file_bytes > 0u;
    const verstore_rc said = verstore_settle(store);
    if (!has_table && said != VERSTORE_OK) store->ready = false;
    if (store->ready) return VERSTORE_OK;
    return said == VERSTORE_DAMAGED_JOURNAL ? VERSTORE_DAMAGED_TABLE : said;
}

verstore_rc verstore_open(verstore *store, ports_kfs_t files) {
    verstore_rc said;
    memset(store, 0, sizeof *store);
    store->files = files;
    said = verstore_book_read(store);
    if (said != VERSTORE_OK) return said;
    verstore_book_adopt(store);
    store->ready = true;
    for (size_t index = 0; index < store->book.count; index++) verstore_check(store, &store->book.versions[index]);
    return settle_first(store);
}

core_str_t verstore_text(const verstore *store) {
    const size_t bytes = store->ready ? store->book.text_bytes : 0u;
    return (core_str_t){store->file + store->book.file_bytes - bytes, bytes};
}

bool verstore_line_waits(const verstore *store) {
    return store->ready && (!store->tidy || store->unsettled || store->noted != store->book.number);
}

static verstore_rc check_versions(verstore *store) {
    for (size_t index = 0; index < store->next.count; index++) {
        verstore_version *version = &store->next.versions[index];
        if (version->role != VERSTORE_CURRENT && version->role != VERSTORE_KEPT) return VERSTORE_ARGUMENT;
        verstore_check(store, version);
        if (version->role == VERSTORE_CURRENT && version->state != VERSTORE_WHOLE) return VERSTORE_NOT_WHOLE;
    }
    return VERSTORE_OK;
}

static verstore_rc prepare(verstore *store, const verstore_table *table) {
    memset(&store->next, 0, sizeof store->next);
    if (table->count > VERSTORE_VERSIONS || table->text.len > VERSTORE_TABLE_BYTES) return VERSTORE_TOO_LARGE;
    store->next.number = store->book.number + 1u;
    store->next.count = table->count;
    if (table->count > 0u) memcpy(store->next.versions, table->versions, table->count * sizeof table->versions[0]);
    if (verstore_book_currents(&store->next) > 1u) return VERSTORE_ARGUMENT;
    if (verstore_book_currents(&store->next) < verstore_book_currents(&store->book)) return VERSTORE_NO_CURRENT;
    return check_versions(store);
}

static verstore_rc replace(verstore *store, const verstore_note *note, core_str_t text) {
    verstore_rc said;
    store->next.line_bytes = verstore_line(store->next.line, store->next.number, note, VERSTORE_OK);
    verstore_book_write(store, text);
    said = verstore_book_store(store, store->work, store->next.file_bytes);
    if (said != VERSTORE_OK) {
        verstore_book_look(store);
        return said;
    }
    verstore_book_adopt(store);
    store->synced = true;
    return VERSTORE_OK;
}

static verstore_rc write_down(verstore *store, const verstore_note *note, verstore_rc result) {
    char line[VERSTORE_LINE_BYTES];
    return verstore_append(store, line, verstore_line(line, store->book.number, note, result));
}

static verstore_rc begin(verstore *store, const verstore_note *note) {
    if (!store->ready) return VERSTORE_CLOSED;
    return verstore_knows(note->act) ? verstore_settle(store) : VERSTORE_ARGUMENT;
}

verstore_rc verstore_change(verstore *store, const verstore_note *note, const verstore_table *table) {
    verstore_rc said = begin(store, note);
    verstore_rc noted = VERSTORE_OK;
    if (said != VERSTORE_OK) return said;
    said = prepare(store, table);
    if (said == VERSTORE_OK) said = replace(store, note, table->text);
    if (said == VERSTORE_OK) store->unsettled = verstore_settle(store) != VERSTORE_OK;
    if (said != VERSTORE_OK && store->ready) noted = write_down(store, note, said);
    return noted == VERSTORE_OK ? said : noted;
}

verstore_rc verstore_refuse(verstore *store, const verstore_note *note) {
    const verstore_rc said = begin(store, note);
    return said == VERSTORE_OK ? write_down(store, note, VERSTORE_REFUSED) : said;
}
