#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/mediabook/mediabook.h"

static const uint64_t BYTES_MAX = (uint64_t)UPLOAD_PARTS_MAX * UPLOAD_PART_BYTES;

uint32_t mbook_upload_at(const mbook_uploads *uploads, mbook_stage stage) {
    for (uint32_t index = 0; index < MBOOK_UPLOADS; index++) {
        if (uploads->rows[index].stage == stage) return index;
    }
    return MBOOK_NONE;
}

uint32_t mbook_upload_of(const mbook_uploads *uploads, uint64_t conn) {
    for (uint32_t index = 0; index < MBOOK_UPLOADS; index++) {
        if (uploads->rows[index].stage != MBOOK_STAGE_FREE && uploads->rows[index].conn == conn) return index;
    }
    return MBOOK_NONE;
}

static uint32_t numbered(const mbook_uploads *uploads, uint32_t number) {
    for (uint32_t index = 0; index < MBOOK_UPLOADS; index++) {
        if (number != 0 && uploads->rows[index].upload == number) return index;
    }
    return MBOOK_NONE;
}

uint32_t mbook_upload_open(mbook_uploads *uploads, const mbook_upload *upload) {
    uint32_t index = mbook_upload_at(uploads, MBOOK_STAGE_FREE);
    mbook_upload *row;
    if (upload->bytes == 0 || upload->bytes > BYTES_MAX || upload->email.len == 0 || upload->conn == 0) return MBOOK_NONE;
    if (index == MBOOK_NONE || mbook_upload_of(uploads, upload->conn) != MBOOK_NONE) return MBOOK_NONE;
    row = &uploads->rows[index];
    *row = *upload;
    row->upload = 0;
    row->stored = 0;
    row->parts = core_at_most_u32((upload->bytes + UPLOAD_PART_BYTES - 1u) / UPLOAD_PART_BYTES, UPLOAD_PARTS_MAX);
    row->stage = MBOOK_STAGE_ASKED;
    return index;
}

bool mbook_upload_named(mbook_uploads *uploads, uint32_t index, uint32_t number) {
    mbook_upload *row;
    if (index >= MBOOK_UPLOADS || number == 0 || numbered(uploads, number) != MBOOK_NONE) return false;
    row = &uploads->rows[index];
    if (row->stage != MBOOK_STAGE_ASKED) return false;
    row->upload = number;
    row->stage = MBOOK_STAGE_TAKING;
    return true;
}

uint32_t mbook_upload_find(const mbook_uploads *uploads, uint32_t upload, const mbook_email *email) {
    uint32_t index = numbered(uploads, upload);
    const mbook_upload *row;
    if (index == MBOOK_NONE) return MBOOK_NONE;
    row = &uploads->rows[index];
    if (row->email.len != email->len || memcmp(row->email.text, email->text, email->len) != 0) return MBOOK_NONE;
    return index;
}

uint32_t mbook_upload_part_bytes(const mbook_uploads *uploads, uint32_t index, uint32_t part) {
    const mbook_upload *row;
    if (index >= MBOOK_UPLOADS || part >= uploads->rows[index].parts) return 0;
    row = &uploads->rows[index];
    if (part + 1u < row->parts) return UPLOAD_PART_BYTES;
    return core_at_most_u32(row->bytes - (uint64_t)part * UPLOAD_PART_BYTES, UPLOAD_PART_BYTES);
}

bool mbook_upload_mark(mbook_uploads *uploads, uint32_t index, uint32_t part) {
    if (index >= MBOOK_UPLOADS || part >= uploads->rows[index].parts) return false;
    uploads->rows[index].stored |= UINT64_C(1) << part;
    return true;
}

bool mbook_upload_complete(const mbook_uploads *uploads, uint32_t index) {
    const mbook_upload *row;
    if (index >= MBOOK_UPLOADS || uploads->rows[index].upload == 0) return false;
    row = &uploads->rows[index];
    return row->stored == UINT64_MAX >> (UPLOAD_PARTS_MAX - row->parts);
}

static bool waiting_for_others(mbook_stage stage) {
    return (stage >= MBOOK_STAGE_ASKED && stage <= MBOOK_STAGE_ENDING) || stage == MBOOK_STAGE_WAITING;
}

uint32_t mbook_upload_stale(const mbook_uploads *uploads, uint64_t now_ms) {
    for (uint32_t index = 0; index < MBOOK_UPLOADS; index++) {
        const mbook_upload *row = &uploads->rows[index];
        if (waiting_for_others(row->stage) && now_ms > row->since_ms && now_ms - row->since_ms >= MBOOK_UPLOAD_MS) return index;
    }
    return MBOOK_NONE;
}

void mbook_uploads_clamp(mbook_uploads *uploads, uint64_t now_ms) {
    for (uint32_t index = 0; index < MBOOK_UPLOADS; index++) {
        mbook_upload *row = &uploads->rows[index];
        if (row->stage != MBOOK_STAGE_FREE && now_ms < row->since_ms) row->since_ms = now_ms;
    }
}

void mbook_upload_free(mbook_uploads *uploads, uint32_t index) {
    if (index < MBOOK_UPLOADS) memset(&uploads->rows[index], 0, sizeof uploads->rows[index]);
}
