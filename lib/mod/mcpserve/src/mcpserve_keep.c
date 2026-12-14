#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"

static bool wired(const mcpserve_work *work) {
    return ev_view_kind(work->view, MCPSERVE_SEND_BLOB_SLOT) != EV_NO_KIND &&
           ev_view_kind(work->view, MCPSERVE_BLOB_PART_SLOT) != EV_NO_KIND &&
           ev_view_kind(work->view, MCPSERVE_BLOB_CLOSE_SLOT) != EV_NO_KIND;
}

static bool keeps(const mcpserve_work *work, core_str_t answer) {
    if (work->keep == 0u || answer.len < MCPSERVE_KEPT_LEAST || answer.len > MCPSERVE_ANSWER_BYTES) return false;
    return mcpserve_read_kept(work->view) != NULL && wired(work);
}

static const mcpserve_kept_row *stored_row(const mcpserve_work *work, core_str_t answer) {
    const mcpserve_kept *kept = mcpserve_read_kept(work->view);
    uint32_t index = mcpserve_kept_slot(kept, mcpserve_digest(answer));
    const unsigned char *blob = NULL;
    uint32_t bytes = 0;
    if (index >= MCPSERVE_KEPT_ROWS) return NULL;
    if (kept->rows[index].phase != MCPSERVE_KEPT_STORED || kept->rows[index].bytes != answer.len) return NULL;
    blob = ev_view_blob(work->view, kept->rows[index].hash, &bytes);
    if (blob == NULL || bytes != answer.len || memcmp(blob, answer.ptr, answer.len) != 0) return NULL;
    return &kept->rows[index];
}

bool mcpserve_send_kept(mcpserve_work *work, core_str_t answer) {
    http_send_blob event;
    const mcpserve_kept_row *row = NULL;
    if (!keeps(work, answer)) return false;
    row = stored_row(work, answer);
    if (row == NULL) return false;
    memset(&event, 0, sizeof event);
    event.conn = work->conn;
    event.bytes = (uint32_t)answer.len;
    memcpy(event.hash, row->hash, sizeof event.hash);
    return mcpserve_emit_send_blob(work->out, &event);
}

static uint32_t stream_parts(mcpserve_work *work, core_str_t answer, uint64_t digest) {
    uint32_t offset = 0;
    uint32_t index = 0;
    while (offset < answer.len) {
        uint32_t bytes = answer.len - offset < IO_BLOB_PART_MAX ? (uint32_t)answer.len - offset : IO_BLOB_PART_MAX;
        io_blob_part part = {.starts = work->calls->starts, .stream = digest, .index = index, .bytes = bytes};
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
    io_blob_close close;
    uint64_t digest = 0;
    if (!keeps(work, answer)) return;
    digest = mcpserve_digest(answer);
    if (mcpserve_kept_slot(mcpserve_read_kept(work->view), digest) < MCPSERVE_KEPT_ROWS) return;
    memset(&close, 0, sizeof close);
    close.parts = stream_parts(work, answer, digest);
    if (close.parts == 0u) return;
    close.starts = work->calls->starts;
    close.stream = digest;
    close.bytes = answer.len;
    (void)mcpserve_emit_close(work->out, &close);
}
