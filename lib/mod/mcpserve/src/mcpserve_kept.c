#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"

static const uint64_t digest_start = 14695981039346656037u;
static const uint64_t digest_prime = 1099511628211u;

uint64_t mcpserve_digest(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    uint64_t digest = digest_start;
    for (size_t index = 0; index < text.len; index++) {
        digest ^= bytes[index];
        digest *= digest_prime;
    }
    return digest;
}

uint32_t mcpserve_kept_slot(const mcpserve_kept *kept, uint64_t stream) {
    for (uint32_t index = 0; index < MCPSERVE_KEPT_ROWS; index++) {
        const mcpserve_kept_row *row = &kept->rows[index];
        if (row->phase != MCPSERVE_KEPT_FREE && row->stream == stream) return index;
    }
    return MCPSERVE_KEPT_ROWS;
}

void mcpserve_kept_on_stored(mcpserve_kept *state, const ev_head *head, const io_blob_stored *event) {
    mcpserve_kept_row *row = &state->rows[state->next % MCPSERVE_KEPT_ROWS];
    bool stored = event->outcome == IO_STORED_OK && event->bytes <= MCPSERVE_ANSWER_BYTES;
    (void)head;
    if (event->source != IO_SOURCE_PARTS || mcpserve_kept_slot(state, event->stream) < MCPSERVE_KEPT_ROWS) return;
    state->next = (state->next + 1u) % MCPSERVE_KEPT_ROWS;
    memset(row, 0, sizeof *row);
    row->stream = event->stream;
    row->bytes = stored ? (uint32_t)event->bytes : 0u;
    row->phase = stored ? MCPSERVE_KEPT_STORED : MCPSERVE_KEPT_FAILED;
    if (stored) memcpy(row->hash, event->hash, sizeof row->hash);
    if (!stored && state->failed < UINT32_MAX) state->failed++;
}

void mcpserve_kept_on_started(mcpserve_kept *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(state, 0, sizeof *state);
}
