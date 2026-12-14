#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/mcpserve/src/mcpserve_internal.h"

static bool wired(const mcpserve_work *work) {
    return ev_view_kind(work->view, MCPSERVE_SEND_BLOB_SLOT) != EV_NO_KIND &&
           ev_view_kind(work->view, MCPSERVE_BLOB_PART_SLOT) != EV_NO_KIND &&
           ev_view_kind(work->view, MCPSERVE_BLOB_CLOSE_SLOT) != EV_NO_KIND;
}

static bool keeps(const mcpserve_work *work, core_str_t answer, uint8_t *hash) {
    if (work->keep == 0u || answer.len < MCPSERVE_KEPT_LEAST || answer.len > MCPSERVE_ANSWER_BYTES) return false;
    if (mcpserve_read_kept(work->view) == NULL || !wired(work)) return false;
    return sha256_of(answer.ptr, answer.len, hash);
}

static const mcpserve_kept_row *row_of(const mcpserve_work *work, const uint8_t *hash) {
    const mcpserve_kept *kept = mcpserve_read_kept(work->view);
    uint32_t index = mcpserve_kept_slot(kept, mcpserve_stream_of(hash));
    return index < MCPSERVE_KEPT_ROWS ? &kept->rows[index] : NULL;
}

bool mcpserve_send_kept(mcpserve_work *work, core_str_t answer) {
    http_send_blob event;
    const mcpserve_kept_row *row = NULL;
    memset(&event, 0, sizeof event);
    if (!keeps(work, answer, event.hash)) return false;
    row = row_of(work, event.hash);
    if (row == NULL || row->phase != MCPSERVE_KEPT_STORED || row->bytes != answer.len) return false;
    if (memcmp(row->hash, event.hash, sizeof event.hash) != 0) return false;
    event.conn = work->conn;
    event.bytes = (uint32_t)answer.len;
    return mcpserve_emit_send_blob(work->out, &event);
}

static uint32_t stream_parts(mcpserve_work *work, core_str_t answer, uint64_t stream) {
    uint32_t offset = 0;
    uint32_t index = 0;
    while (offset < answer.len) {
        uint32_t bytes = answer.len - offset < IO_BLOB_PART_MAX ? (uint32_t)answer.len - offset : IO_BLOB_PART_MAX;
        io_blob_part part = {.starts = work->calls->starts, .stream = stream, .index = index, .bytes = bytes};
        unsigned char *tail = mcpserve_emit_part(work->out, &part, bytes);
        if (tail == NULL) return 0;
        memcpy(tail, answer.ptr + offset, bytes);
        ev_commit(work->out);
        offset += bytes;
        index++;
    }
    return index;
}

void mcpserve_keep(mcpserve_work *work, core_str_t answer) {
    uint8_t hash[MCPSERVE_HASH_BYTES];
    io_blob_close close;
    if (!keeps(work, answer, hash) || row_of(work, hash) != NULL) return;
    memset(&close, 0, sizeof close);
    close.stream = mcpserve_stream_of(hash);
    close.parts = stream_parts(work, answer, close.stream);
    if (close.parts == 0u) return;
    close.starts = work->calls->starts;
    close.bytes = answer.len;
    (void)mcpserve_emit_close(work->out, &close);
}
