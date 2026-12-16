#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediabook/mediabook.h"

bool mbook_email_set(mbook_email *email, core_str_t text) {
    memset(email, 0, sizeof *email);
    if (text.ptr == NULL || text.len == 0 || text.len > UPLOAD_EMAIL_MAX) return false;
    memcpy(email->text, text.ptr, text.len);
    email->len = text.len;
    return true;
}

bool mbook_email_same(const mbook_email *left, const mbook_email *right) {
    return left->len == right->len && memcmp(left->text, right->text, left->len) == 0;
}

static bool grant_valid(const mbook_grant *grant) {
    const upload_serve *serve = &grant->serve;
    if (grant->email.len == 0 || grant->hashes == NULL || serve->conn == 0 || serve->media == 0 || serve->bytes == 0) return false;
    if (serve->parts == 0 || serve->parts > UPLOAD_PARTS_MAX) return false;
    if ((serve->bytes + UPLOAD_PART_BYTES - 1u) / UPLOAD_PART_BYTES != serve->parts) return false;
    return grant->hash_bytes == (uint32_t)serve->parts * UPLOAD_HASH_BYTES;
}

static uint32_t free_row(const mbook_permits *permits) {
    for (uint32_t index = 0; index < MBOOK_PERMITS; index++) {
        if (permits->rows[index].phase == MBOOK_FREE) return index;
    }
    return MBOOK_NONE;
}

uint32_t mbook_permit_open(mbook_permits *permits, const mbook_grant *grant, uint64_t now_ms) {
    uint32_t index = free_row(permits);
    mbook_permit *permit;
    if (index == MBOOK_NONE || !grant_valid(grant)) return MBOOK_NONE;
    permit = &permits->rows[index];
    memset(permit, 0, sizeof *permit);
    permit->granted_ms = now_ms;
    permit->serve = grant->serve;
    permit->email = grant->email;
    permit->original = grant->original;
    permit->phase = MBOOK_OPEN;
    memcpy(permit->parts, grant->hashes, grant->hash_bytes);
    return index;
}

static bool over(const mbook_permit *permit, uint64_t now_ms) {
    uint64_t age = now_ms > permit->granted_ms ? now_ms - permit->granted_ms : 0;
    return age >= MBOOK_PERMIT_MS || (!permit->used && age >= MBOOK_UNUSED_MS);
}

uint32_t mbook_permit_find(const mbook_permits *permits, const mbook_file *file, uint64_t now_ms) {
    for (uint32_t index = 0; index < MBOOK_PERMITS; index++) {
        const mbook_permit *permit = &permits->rows[index];
        if (permit->phase != MBOOK_OPEN || permit->original || permit->serve.media != file->media || permit->serve.store != file->store) continue;
        if (mbook_email_same(&permit->email, file->email) && !over(permit, now_ms)) return index;
    }
    return MBOOK_NONE;
}

bool mbook_permit_live(const mbook_permits *permits, uint32_t index, uint64_t conn) {
    if (index >= MBOOK_PERMITS) return false;
    return permits->rows[index].phase == MBOOK_OPEN && permits->rows[index].serve.conn == conn;
}

void mbook_permits_age(mbook_permits *permits, uint64_t now_ms) {
    for (uint32_t index = 0; index < MBOOK_PERMITS; index++) {
        mbook_permit *permit = &permits->rows[index];
        if (permit->phase == MBOOK_OPEN && over(permit, now_ms)) permit->phase = MBOOK_ENDED;
    }
}
