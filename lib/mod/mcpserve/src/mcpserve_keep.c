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

static bool note(mcpserve_work *work, core_str_t answer, const uint8_t *hash, uint8_t how) {
    mcpserve_answer_kept event;
    memset(&event, 0, sizeof event);
    event.conn = work->conn;
    event.bytes = mcpserve_answer_bytes(answer.len);
    event.how = how;
    memcpy(event.hash, hash, sizeof event.hash);
    return mcpserve_emit_answer_kept(work->out, &event);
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
    event.bytes = mcpserve_answer_bytes(answer.len);
    if (!mcpserve_emit_send_blob(work->out, &event)) return false;
    (void)note(work, answer, event.hash, MCPSERVE_KEPT_BY_BLOB);
    return true;
}

static uint32_t stream_parts(mcpserve_work *work, core_str_t answer, uint64_t stream) {
    uint32_t total = mcpserve_answer_bytes(answer.len);
    uint32_t offset = 0;
    uint32_t index = 0;
    while (offset < total) {
        uint32_t bytes = total - offset < IO_BLOB_PART_MAX ? total - offset : IO_BLOB_PART_MAX;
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

static bool stream_whole(mcpserve_work *work, core_str_t answer, const uint8_t *hash) {
    io_blob_close close;
    memset(&close, 0, sizeof close);
    close.stream = mcpserve_stream_of(hash);
    close.parts = stream_parts(work, answer, close.stream);
    if (close.parts == 0u) return false;
    close.starts = work->calls->starts;
    close.bytes = answer.len;
    return mcpserve_emit_close(work->out, &close);
}

void mcpserve_keep(mcpserve_work *work, core_str_t answer) {
    uint8_t hash[MCPSERVE_HASH_BYTES];
    const mcpserve_kept_row *row = NULL;
    if (!keeps(work, answer, hash)) return;
    row = row_of(work, hash);
    if (row == NULL) {
        (void)note(work, answer, hash, MCPSERVE_KEPT_SEEN);
        return;
    }
    if (row->phase != MCPSERVE_KEPT_ONCE || row->bytes != answer.len || memcmp(row->hash, hash, sizeof row->hash) != 0) return;
    if (stream_whole(work, answer, hash)) (void)note(work, answer, hash, MCPSERVE_KEPT_STREAMED);
}
