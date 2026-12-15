#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediabook/mediabook.h"

static mbook_permit *taken(mbook_permits *permits, uint32_t index) {
    if (index >= MBOOK_PERMITS || permits->rows[index].phase == MBOOK_FREE) return NULL;
    return &permits->rows[index];
}

void mbook_permit_begin(mbook_permits *permits, uint32_t index) {
    mbook_permit *permit = taken(permits, index);
    if (permit == NULL) return;
    permit->used = true;
    permit->running++;
}

void mbook_permit_add(mbook_permits *permits, uint32_t index, uint64_t bytes) {
    mbook_permit *permit = taken(permits, index);
    if (permit == NULL) return;
    permit->sent = bytes > UINT64_MAX - permit->sent ? UINT64_MAX : permit->sent + bytes;
}

void mbook_permit_finish(mbook_permits *permits, uint32_t index, mbook_end end) {
    mbook_permit *permit = taken(permits, index);
    if (permit == NULL) return;
    if (permit->running > 0) permit->running--;
    if (end == MBOOK_END_PART) return;
    permit->missing = permit->missing || end == MBOOK_END_MISSING;
    permit->phase = MBOOK_ENDED;
}

void mbook_permit_revoke(mbook_permits *permits, uint64_t conn) {
    for (uint32_t index = 0; index < MBOOK_PERMITS; index++) {
        mbook_permit *permit = &permits->rows[index];
        if (permit->phase == MBOOK_OPEN && permit->serve.conn == conn) permit->phase = MBOOK_ENDED;
    }
}

static uint8_t outcome_of(const mbook_permit *permit) {
    if (permit->missing) return UPLOAD_SENT_MISSING;
    return permit->sent >= permit->serve.bytes ? UPLOAD_SENT_WHOLE : UPLOAD_SENT_CUT;
}

uint32_t mbook_permit_ended(const mbook_permits *permits, upload_sent *record) {
    for (uint32_t index = 0; index < MBOOK_PERMITS; index++) {
        const mbook_permit *permit = &permits->rows[index];
        if (permit->phase != MBOOK_ENDED || permit->running > 0) continue;
        *record = (upload_sent){.starts = permit->serve.starts, .conn = permit->serve.conn, .bytes = permit->sent,
                                .media = permit->serve.media, .outcome = outcome_of(permit)};
        return index;
    }
    return MBOOK_NONE;
}

void mbook_permit_free(mbook_permits *permits, uint32_t index) {
    mbook_permit *permit = taken(permits, index);
    if (permit != NULL) memset(permit, 0, sizeof *permit);
}

uint32_t mbook_permits_taken(const mbook_permits *permits) {
    uint32_t taken_rows = 0;
    for (uint32_t index = 0; index < MBOOK_PERMITS; index++) taken_rows += permits->rows[index].phase == MBOOK_FREE ? 0u : 1u;
    return taken_rows;
}
