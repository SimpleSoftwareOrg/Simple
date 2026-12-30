#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

void evhost_shut(evhost *host) {
    const ports_lock_t *lock = &host->config.lock;
    if (!host->open && !host->starting) return;
    rawfile_close(&host->file);
    for (uint16_t system = 0; system < EV_MAX_SYSTEMS; system++) evinbox_clear(&host->inboxes[system]);
    memset(host->waits, 0, sizeof host->waits);
    if (host->area != NULL) memset(host->area, 0, host->area_cap);
    host->open = false;
    host->starting = false;
    host->delivering = false;
    host->hurried = false;
    host->sealed = false;
    host->written_late = false;
    (void)lock->ops->release(lock->ctx);
}

evhost_rc evhost_fail(evhost *host, evhost_rc result) {
    evhost_shut(host);
    return result;
}

void evhost_stop(evhost *host) {
    if (host == NULL || !host->open || host->delivering) return;
    host->open = false;
    host->stopping = true;
}

void evhost_close(evhost *host) {
    if (host == NULL || host->delivering) return;
    if (host->stopping) host->open = true;
    host->stopping = false;
    evhost_flush(host);
    evhost_shut(host);
}

void evhost_set_blobs(evhost *host, evhost_blob_fn window, void *context) {
    if (host == NULL || host->open || host->starting) return;
    host->blobs = window;
    host->blob_context = context;
}

const unsigned char *evhost_blob(const evhost *host, const unsigned char *hash, uint32_t *bytes) {
    if (bytes == NULL) return NULL;
    *bytes = 0;
    if (host == NULL || host->blobs == NULL || hash == NULL) return NULL;
    return host->blobs(host->blob_context, hash, bytes);
}

bool evhost_is_open(const evhost *host) {
    return host != NULL && host->open;
}

bool evhost_has_input(const evhost *host) {
    uint16_t count;
    if (!evhost_is_open(host)) return false;
    count = evplan_system_count(&host->plan);
    for (uint16_t system = 0; system < count; system++) {
        if (evinbox_count(&host->inboxes[system]) > 0 || evhost_wait_ready(host, system, false)) return true;
    }
    return false;
}

bool evhost_searching(const evhost *host) {
    return evhost_is_open(host) && host->searching;
}

uint64_t evhost_search_runs(uint64_t file_bytes) {
    uint32_t dearest_byte = EVHOST_FOLD_RECORD_COST / RAWFILE_COMMIT_BYTES + EVHOST_FOLD_BYTE_COST;
    return file_bytes / (EVHOST_TURN_COST / (EV_MAX_SYSTEMS * dearest_byte)) + 1u;
}

uint64_t evhost_starts(const evhost *host) {
    return evhost_is_open(host) ? evlink_starts(&host->links) : 0;
}

uint64_t evhost_next_seq(const evhost *host, uint16_t system) {
    if (!evhost_is_open(host) || system >= evplan_system_count(&host->plan)) return 0;
    return host->next_seq[system];
}

uint64_t evhost_synced_end(const evhost *host) {
    return evhost_is_open(host) ? rawfile_synced_end(&host->file) : 0;
}

uint16_t evhost_selector(const evhost *host, uint16_t system, const char *name) {
    if (!evhost_is_open(host)) return EVHOST_NONE;
    return evplan_selector_named(&host->plan, system, name);
}

const void *evhost_state(const evhost *host, uint16_t system, uint16_t selector, uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (!evhost_is_open(host)) return NULL;
    return evplan_state(&host->plan, system, selector, bytes);
}

bool evhost_space_read(const evhost *host, evhost_space *space) {
    if (space == NULL) return false;
    memset(space, 0, sizeof *space);
    if (!evhost_is_open(host)) return false;
    space->free_bytes = host->free_bytes;
    space->step_mark = host->step_mark;
    space->push_mark = host->push_mark;
    return true;
}

evhost_rc evhost_scan(evhost *host, rawfile_visit_fn visit, void *context) {
    rawfile_cursor cursor;
    rawfile_record record;
    if (visit == NULL) return EVHOST_ARG;
    if (!evhost_is_open(host)) return EVHOST_NOT_OPEN;
    if (host->delivering) return EVHOST_ARG;
    if (!rawfile_cursor_init(&cursor, host->spare_window, host->config.window_bytes, RAWFILE_HEADER_BYTES)) return EVHOST_IO;
    for (;;) {
        rawfile_rc read = rawfile_next(&host->file, &cursor, &record);
        if (read == RAWFILE_END) return EVHOST_OK;
        if (read != RAWFILE_OK) return read == RAWFILE_CORRUPT ? EVHOST_CORRUPT : EVHOST_IO;
        if (!visit(context, &record)) return EVHOST_OK;
    }
}
