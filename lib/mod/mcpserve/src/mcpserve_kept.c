#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"

uint32_t mcpserve_answer_bytes(uint64_t bytes) {
    if (bytes > MCPSERVE_ANSWER_BYTES) return 0;
    return bytes & UINT32_MAX;
}

uint64_t mcpserve_stream_of(const uint8_t *hash) {
    uint64_t stream = 0;
    memcpy(&stream, hash, MCPSERVE_STREAM_BYTES);
    return stream;
}

uint32_t mcpserve_kept_slot(const mcpserve_kept *kept, uint64_t stream) {
    for (uint32_t index = 0; index < MCPSERVE_KEPT_ROWS; index++) {
        const mcpserve_kept_row *row = &kept->rows[index];
        if (row->phase != MCPSERVE_KEPT_FREE && row->stream == stream) return index;
    }
    return MCPSERVE_KEPT_ROWS;
}

static bool stored_whole(const io_blob_stored *event) {
    if (event->outcome != IO_STORED_OK || event->bytes > MCPSERVE_ANSWER_BYTES) return false;
    return mcpserve_stream_of(event->hash) == event->stream;
}

static void count_failed(mcpserve_kept *kept) {
    if (kept->failed < UINT32_MAX) kept->failed++;
}

void mcpserve_kept_on_stored(mcpserve_kept *state, const ev_head *head, const io_blob_stored *event) {
    uint32_t index = mcpserve_kept_slot(state, event->stream);
    mcpserve_kept_row *row = NULL;
    (void)head;
    if (event->source != IO_SOURCE_PARTS || index == MCPSERVE_KEPT_ROWS) return;
    row = &state->rows[index];
    if (row->phase != MCPSERVE_KEPT_STREAMING) return;
    row->conn = 0;
    if (!stored_whole(event) || event->bytes != row->bytes || memcmp(row->hash, event->hash, sizeof row->hash) != 0) {
        row->phase = MCPSERVE_KEPT_FAILED;
        count_failed(state);
        return;
    }
    row->phase = MCPSERVE_KEPT_STORED;
}

static uint32_t first_seen(mcpserve_kept *kept, const mcpserve_answer_kept *event) {
    uint32_t index = kept->next % MCPSERVE_KEPT_ROWS;
    mcpserve_kept_row *row = &kept->rows[index];
    memset(row, 0, sizeof *row);
    row->stream = mcpserve_stream_of(event->hash);
    row->bytes = event->bytes;
    row->phase = MCPSERVE_KEPT_ONCE;
    memcpy(row->hash, event->hash, sizeof row->hash);
    kept->next = (index + 1u) % MCPSERVE_KEPT_ROWS;
    return index;
}

void mcpserve_kept_on_note(mcpserve_kept *state, const ev_head *head, const mcpserve_answer_kept *event) {
    uint32_t index = mcpserve_kept_slot(state, mcpserve_stream_of(event->hash));
    (void)head;
    if (event->how == MCPSERVE_KEPT_BY_BLOB) {
        if (index < MCPSERVE_KEPT_ROWS) state->rows[index].conn = event->conn;
        return;
    }
    if (index == MCPSERVE_KEPT_ROWS) index = first_seen(state, event);
    if (event->how == MCPSERVE_KEPT_STREAMED) state->rows[index].phase = MCPSERVE_KEPT_STREAMING;
}

void mcpserve_kept_on_closed(mcpserve_kept *state, const ev_head *head, const http_closed *event) {
    (void)head;
    if (event->reason != HTTP_CLOSED_SEND_FAILED || event->conn == 0) return;
    for (uint32_t index = 0; index < MCPSERVE_KEPT_ROWS; index++) {
        mcpserve_kept_row *row = &state->rows[index];
        if (row->phase != MCPSERVE_KEPT_STORED || row->conn != event->conn) continue;
        row->phase = MCPSERVE_KEPT_ONCE;
        row->conn = 0;
        count_failed(state);
    }
}

void mcpserve_kept_on_started(mcpserve_kept *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->failed = 0;
    for (uint32_t index = 0; index < MCPSERVE_KEPT_ROWS; index++) {
        mcpserve_kept_row *row = &state->rows[index];
        if (row->phase == MCPSERVE_KEPT_STORED) {
            row->conn = 0;
        } else {
            memset(row, 0, sizeof *row);
        }
    }
}
