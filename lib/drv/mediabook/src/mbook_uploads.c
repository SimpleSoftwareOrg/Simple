#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediabook/mediabook.h"

static bool upload_valid(const mbook_upload *upload) {
    if (upload->upload == 0 || upload->bytes == 0 || upload->email.len == 0) return false;
    if (upload->parts == 0 || upload->parts > UPLOAD_PARTS_MAX) return false;
    return (upload->bytes + UPLOAD_PART_BYTES - 1u) / UPLOAD_PART_BYTES == upload->parts;
}

static uint32_t row_of(const mbook_uploads *uploads, uint32_t upload) {
    for (uint32_t index = 0; index < MBOOK_UPLOADS; index++) {
        if (uploads->rows[index].upload == upload) return index;
    }
    return MBOOK_NONE;
}

uint32_t mbook_upload_open(mbook_uploads *uploads, const mbook_upload *upload) {
    uint32_t index;
    if (!upload_valid(upload) || row_of(uploads, upload->upload) != MBOOK_NONE) return MBOOK_NONE;
    index = row_of(uploads, 0);
    if (index == MBOOK_NONE) return MBOOK_NONE;
    uploads->rows[index] = *upload;
    uploads->rows[index].stored = 0;
    return index;
}

uint32_t mbook_upload_find(const mbook_uploads *uploads, uint32_t upload, const mbook_email *email) {
    uint32_t index = upload == 0 ? MBOOK_NONE : row_of(uploads, upload);
    const mbook_upload *row;
    if (index == MBOOK_NONE) return MBOOK_NONE;
    row = &uploads->rows[index];
    if (row->email.len != email->len || memcmp(row->email.text, email->text, email->len) != 0) return MBOOK_NONE;
    return index;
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

uint32_t mbook_upload_stale(const mbook_uploads *uploads, uint64_t now_ms) {
    for (uint32_t index = 0; index < MBOOK_UPLOADS; index++) {
        const mbook_upload *row = &uploads->rows[index];
        if (row->upload != 0 && now_ms > row->opened_ms && now_ms - row->opened_ms >= MBOOK_UPLOAD_MS) return index;
    }
    return MBOOK_NONE;
}

void mbook_upload_free(mbook_uploads *uploads, uint32_t index) {
    if (index < MBOOK_UPLOADS) memset(&uploads->rows[index], 0, sizeof uploads->rows[index]);
}
